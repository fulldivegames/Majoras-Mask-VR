#ifdef MMVR_FRAME_SETUP_HOST_TEST
#include "frame_mocks.h"
#else
#include <jni.h>
#include <SDL.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#include <android/log.h>
#include <dlfcn.h>
#endif
#include <sys/stat.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {
constexpr int Width=1024,Height=768;
std::atomic<bool> stopped{false},resumed{false},ready{false};
std::mutex pixelsMutex;
std::array<uint32_t,Width*Height> pixels{};
int generation=0;
void xr(XrResult result,const char* stage){if(XR_FAILED(result))throw std::runtime_error(std::string(stage)+": OpenXR "+std::to_string(result));}
void log(const std::string& text){
 __android_log_print(ANDROID_LOG_INFO,"MMVR-Frame","%s",text.c_str());
 const char* root=SDL_AndroidGetExternalStoragePath();
 if(root){std::string path=std::string(root)+"/frame-startup.log";if(FILE* f=std::fopen(path.c_str(),"a")){std::fprintf(f,"%s\n",text.c_str());std::fclose(f);}}
}
void prepareGameVideo(){
 // The ImageReader consumer is RGBA8888. Initialize SDL before the game's
 // window creation so its default alpha=0 cannot choose an incompatible
 // RGB565/RGBX producer format. The core reuses this video subsystem.
 SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE,"0");
 if(SDL_Init(SDL_INIT_VIDEO)!=0)throw std::runtime_error(std::string("Initialize Frame SDL video: ")+SDL_GetError());
 for(auto attribute:{SDL_GL_RED_SIZE,SDL_GL_GREEN_SIZE,SDL_GL_BLUE_SIZE,SDL_GL_ALPHA_SIZE})
  if(SDL_GL_SetAttribute(attribute,8)!=0)throw std::runtime_error("Cannot request Frame RGBA8 surface");
 if(SDL_GL_SetAttribute(SDL_GL_BUFFER_SIZE,32)!=0)throw std::runtime_error("Cannot request Frame 32-bit surface");
}
struct Setup {
 JNIEnv* env; jobject activity;
 EGLDisplay display=EGL_NO_DISPLAY; EGLContext context=EGL_NO_CONTEXT; EGLSurface surface=EGL_NO_SURFACE;
 XrInstance instance=XR_NULL_HANDLE; XrSession session=XR_NULL_HANDLE; XrSystemId system=0;
 XrSpace view=XR_NULL_HANDLE; XrSwapchain chain=XR_NULL_HANDLE; XrActionSet actionSet=XR_NULL_HANDLE;
 XrAction stick=XR_NULL_HANDLE,trigger=XR_NULL_HANDLE,select=XR_NULL_HANDLE;
 std::array<XrPath,2> hands{};
 std::vector<XrSwapchainImageOpenGLESKHR> images;std::vector<int> uploaded;
 XrSessionState state=XR_SESSION_STATE_UNKNOWN;
 bool running=false,begun=false,acquired=false,waited=false,exitRequested=false;
 bool selectArmed=false,navigationArmed=false;
 int shownGeneration=0;
 explicit Setup(JNIEnv* e,jobject a):env(e),activity(a){}
 ~Setup(){
  if(acquired&&chain){if(!waited){XrSwapchainImageWaitInfo w{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};w.timeout=XR_INFINITE_DURATION;waited=XR_SUCCEEDED(xrWaitSwapchainImage(chain,&w));}if(waited){XrSwapchainImageReleaseInfo r{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};xrReleaseSwapchainImage(chain,&r);}}
  if(begun&&session){XrFrameEndInfo e{XR_TYPE_FRAME_END_INFO};e.displayTime=lastDisplayTime;e.environmentBlendMode=XR_ENVIRONMENT_BLEND_MODE_OPAQUE;xrEndFrame(session,&e);}
  if(chain)xrDestroySwapchain(chain);if(view)xrDestroySpace(view);
  if(session)xrDestroySession(session);if(actionSet)xrDestroyActionSet(actionSet);if(instance)xrDestroyInstance(instance);
  if(display!=EGL_NO_DISPLAY){eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);if(context!=EGL_NO_CONTEXT)eglDestroyContext(display,context);if(surface!=EGL_NO_SURFACE)eglDestroySurface(display,surface);eglTerminate(display);}
 }
 XrTime lastDisplayTime=0;
 XrPath path(const char* text){XrPath p;xr(xrStringToPath(instance,text,&p),text);return p;}
 void callbackInput(int direction,bool pressed){
  jclass cls=env->GetObjectClass(activity);jmethodID method=env->GetMethodID(cls,"onFrameInput","(IZI)V");
  if(method)env->CallVoidMethod(activity,method,direction,jboolean(pressed),shownGeneration);
  env->DeleteLocalRef(cls);if(env->ExceptionCheck()){env->ExceptionDescribe();env->ExceptionClear();throw std::runtime_error("Setup input callback failed");}
 }
 void init(){
  log("Frame startup: creating ROM-independent EGL/OpenXR session");
  display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
  if(display==EGL_NO_DISPLAY||!eglInitialize(display,nullptr,nullptr)||!eglBindAPI(EGL_OPENGL_ES_API))throw std::runtime_error("Setup EGL display initialization failed");
  EGLConfig config{};EGLint count=0;
  const EGLint attributes[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,0x40,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};
  if(!eglChooseConfig(display,attributes,&config,1,&count)||count!=1)throw std::runtime_error("Setup EGL ES3 pbuffer config unavailable");
  const EGLint ctx[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};context=eglCreateContext(display,config,EGL_NO_CONTEXT,ctx);
  const EGLint dims[]={EGL_WIDTH,16,EGL_HEIGHT,16,EGL_NONE};surface=eglCreatePbufferSurface(display,config,dims);
  if(context==EGL_NO_CONTEXT||surface==EGL_NO_SURFACE||!eglMakeCurrent(display,surface,surface,context))throw std::runtime_error("Setup EGL context/pbuffer creation failed");
  JavaVM* vm=nullptr;if(env->GetJavaVM(&vm)!=JNI_OK)throw std::runtime_error("Android VM unavailable");
  PFN_xrInitializeLoaderKHR initialize=nullptr;
  xr(xrGetInstanceProcAddr(XR_NULL_HANDLE,"xrInitializeLoaderKHR",reinterpret_cast<PFN_xrVoidFunction*>(&initialize)),"Find Android XR loader");
  if(!initialize)throw std::runtime_error("Android XR loader initialization unavailable");
  XrLoaderInitInfoAndroidKHR loader{XR_TYPE_LOADER_INIT_INFO_ANDROID_KHR};loader.applicationVM=vm;loader.applicationContext=activity;
  xr(initialize(reinterpret_cast<XrLoaderInitInfoBaseHeaderKHR*>(&loader)),"Initialize Android XR loader");
  uint32_t n=0;xr(xrEnumerateInstanceExtensionProperties(nullptr,0,&n,nullptr),"Count XR extensions");
  std::vector<XrExtensionProperties> available(n,{XR_TYPE_EXTENSION_PROPERTIES});xr(xrEnumerateInstanceExtensionProperties(nullptr,n,&n,available.data()),"Read XR extensions");
  const char* required[]={XR_KHR_ANDROID_CREATE_INSTANCE_EXTENSION_NAME,XR_KHR_OPENGL_ES_ENABLE_EXTENSION_NAME};
  for(const char* name:required)if(std::none_of(available.begin(),available.end(),[&](auto& e){return std::strcmp(e.extensionName,name)==0;}))throw std::runtime_error(std::string("Missing XR extension: ")+name);
  XrInstanceCreateInfoAndroidKHR android{XR_TYPE_INSTANCE_CREATE_INFO_ANDROID_KHR};android.applicationVM=vm;android.applicationActivity=activity;
  XrInstanceCreateInfo info{XR_TYPE_INSTANCE_CREATE_INFO};info.next=&android;
  std::strcpy(info.applicationInfo.applicationName,"Majoras Mask VR");std::strcpy(info.applicationInfo.engineName,"FullDiveGames MMVR");info.applicationInfo.apiVersion=XR_MAKE_VERSION(1,0,0);info.enabledExtensionCount=2;info.enabledExtensionNames=required;
  xr(xrCreateInstance(&info,&instance),"Create setup XR instance");
  XrSystemGetInfo sys{XR_TYPE_SYSTEM_GET_INFO};sys.formFactor=XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;xr(xrGetSystem(instance,&sys,&system),"Get Frame headset");
  PFN_xrGetOpenGLESGraphicsRequirementsKHR getRequirements=nullptr;xr(xrGetInstanceProcAddr(instance,"xrGetOpenGLESGraphicsRequirementsKHR",reinterpret_cast<PFN_xrVoidFunction*>(&getRequirements)),"Find GLES requirements");
  XrGraphicsRequirementsOpenGLESKHR requirements{XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_ES_KHR};xr(getRequirements(instance,system,&requirements),"Read GLES requirements");
  GLint major=0,minor=0;glGetIntegerv(GL_MAJOR_VERSION,&major);glGetIntegerv(GL_MINOR_VERSION,&minor);auto version=XR_MAKE_VERSION(major,minor,0);
  if(version<requirements.minApiVersionSupported||version>requirements.maxApiVersionSupported)throw std::runtime_error("Setup GLES context outside runtime supported range");
  XrGraphicsBindingOpenGLESAndroidKHR binding{XR_TYPE_GRAPHICS_BINDING_OPENGL_ES_ANDROID_KHR};binding.display=display;binding.config=config;binding.context=context;
  XrSessionCreateInfo sessionInfo{XR_TYPE_SESSION_CREATE_INFO};sessionInfo.next=&binding;sessionInfo.systemId=system;xr(xrCreateSession(instance,&sessionInfo,&session),"Create setup XR session");
  xr(xrEnumerateEnvironmentBlendModes(instance,system,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,0,&n,nullptr),"Count blend modes");
  std::vector<XrEnvironmentBlendMode> modes(n);xr(xrEnumerateEnvironmentBlendModes(instance,system,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,n,&n,modes.data()),"Read blend modes");
  if(std::find(modes.begin(),modes.end(),XR_ENVIRONMENT_BLEND_MODE_OPAQUE)==modes.end())throw std::runtime_error("Opaque XR composition unavailable");
  XrReferenceSpaceCreateInfo space{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};space.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_VIEW;space.poseInReferenceSpace.orientation.w=1;xr(xrCreateReferenceSpace(session,&space,&view),"Create setup view space");
  xr(xrEnumerateSwapchainFormats(session,0,&n,nullptr),"Count setup formats");std::vector<int64_t> formats(n);xr(xrEnumerateSwapchainFormats(session,n,&n,formats.data()),"Read setup formats");
  int64_t format=0;for(int64_t candidate:{int64_t(GL_SRGB8_ALPHA8),int64_t(GL_RGBA8)})if(!format&&std::find(formats.begin(),formats.end(),candidate)!=formats.end())format=candidate;
  if(!format)throw std::runtime_error("No supported setup RGBA swapchain format");
  XrSwapchainCreateInfo swap{XR_TYPE_SWAPCHAIN_CREATE_INFO};swap.usageFlags=XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT|XR_SWAPCHAIN_USAGE_SAMPLED_BIT|XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT;swap.format=format;swap.sampleCount=1;swap.width=Width;swap.height=Height;swap.faceCount=1;swap.arraySize=1;swap.mipCount=1;
  xr(xrCreateSwapchain(session,&swap,&chain),"Create setup quad swapchain");xr(xrEnumerateSwapchainImages(chain,0,&n,nullptr),"Count setup images");
  if(!n)throw std::runtime_error("Empty setup swapchain");images.resize(n,{XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_ES_KHR});uploaded.resize(n,-1);xr(xrEnumerateSwapchainImages(chain,n,&n,reinterpret_cast<XrSwapchainImageBaseHeader*>(images.data())),"Read setup images");
  inputs();
 }
 XrAction action(const char* name,XrActionType type){XrAction result{};XrActionCreateInfo i{XR_TYPE_ACTION_CREATE_INFO};std::strcpy(i.actionName,name);std::strcpy(i.localizedActionName,name);i.actionType=type;i.countSubactionPaths=2;i.subactionPaths=hands.data();xr(xrCreateAction(actionSet,&i,&result),name);return result;}
 void inputs(){
  hands={path("/user/hand/left"),path("/user/hand/right")};XrActionSetCreateInfo set{XR_TYPE_ACTION_SET_CREATE_INFO};std::strcpy(set.actionSetName,"frame_setup");std::strcpy(set.localizedActionSetName,"Frame setup");xr(xrCreateActionSet(instance,&set,&actionSet),"Create setup actions");
  stick=action("navigate",XR_ACTION_TYPE_VECTOR2F_INPUT);trigger=action("trigger",XR_ACTION_TYPE_FLOAT_INPUT);select=action("select",XR_ACTION_TYPE_BOOLEAN_INPUT);
  std::array<XrActionSuggestedBinding,6> bindings{{{stick,path("/user/hand/left/input/thumbstick")},{stick,path("/user/hand/right/input/thumbstick")},{trigger,path("/user/hand/left/input/trigger/value")},{trigger,path("/user/hand/right/input/trigger/value")},{select,path("/user/hand/left/input/x/click")},{select,path("/user/hand/right/input/a/click")}}};
  XrInteractionProfileSuggestedBinding suggested{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};suggested.interactionProfile=path("/interaction_profiles/oculus/touch_controller");suggested.countSuggestedBindings=bindings.size();suggested.suggestedBindings=bindings.data();
  // Frame and the SM64 reference use Touch emulation. A select-only simple
  // controller is not a usable browser: it cannot move off the first row.
  xr(xrSuggestInteractionProfileBindings(instance,&suggested),"Setup requires Touch-compatible thumbstick controls");
  XrSessionActionSetsAttachInfo attach{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};attach.countActionSets=1;attach.actionSets=&actionSet;xr(xrAttachSessionActionSets(session,&attach),"Attach setup controls");
 }
 void input(){
  if(state!=XR_SESSION_STATE_FOCUSED){selectArmed=navigationArmed=false;return;}
  XrActiveActionSet active{actionSet,XR_NULL_PATH};XrActionsSyncInfo sync{XR_TYPE_ACTIONS_SYNC_INFO};sync.countActiveActionSets=1;sync.activeActionSets=&active;xr(xrSyncActions(session,&sync),"Sync setup controls");
  float vertical=0;bool pressed=false;
  for(auto hand:hands){XrActionStateGetInfo get{XR_TYPE_ACTION_STATE_GET_INFO};get.subactionPath=hand;get.action=stick;XrActionStateVector2f v{XR_TYPE_ACTION_STATE_VECTOR2F};xr(xrGetActionStateVector2f(session,&get,&v),"Read setup stick");if(v.isActive&&std::abs(v.currentState.y)>std::abs(vertical))vertical=v.currentState.y;
   get.action=trigger;XrActionStateFloat t{XR_TYPE_ACTION_STATE_FLOAT};xr(xrGetActionStateFloat(session,&get,&t),"Read setup trigger");pressed|=t.isActive&&t.currentState>.7f;
   get.action=select;XrActionStateBoolean b{XR_TYPE_ACTION_STATE_BOOLEAN};xr(xrGetActionStateBoolean(session,&get,&b),"Read setup select");pressed|=b.isActive&&b.currentState;
  }
  if(std::abs(vertical)<.3f)navigationArmed=true;
  if(!pressed)selectArmed=true;
  if(std::abs(vertical)>.6f&&navigationArmed){navigationArmed=false;callbackInput(vertical>0?-1:1,false);}
  else if(pressed&&selectArmed){selectArmed=false;callbackInput(0,true);}
 }
 void events(){
  for(;;){XrEventDataBuffer buffer{XR_TYPE_EVENT_DATA_BUFFER};auto r=xrPollEvent(instance,&buffer);if(r==XR_EVENT_UNAVAILABLE)break;xr(r,"Poll setup XR events");
   if(buffer.type==XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING)throw std::runtime_error("OpenXR runtime lost during setup");
   if(buffer.type!=XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED)continue;
   auto& e=*reinterpret_cast<XrEventDataSessionStateChanged*>(&buffer);if(e.session!=session)continue;state=e.state;
   if(state==XR_SESSION_STATE_READY&&!running&&!exitRequested){XrSessionBeginInfo begin{XR_TYPE_SESSION_BEGIN_INFO};begin.primaryViewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;xr(xrBeginSession(session,&begin),"Begin setup session");running=true;log("Frame setup XR session running");}
   if(state==XR_SESSION_STATE_STOPPING&&running){xr(xrEndSession(session),"End setup session");running=false;}
   if(state==XR_SESSION_STATE_LOSS_PENDING||state==XR_SESSION_STATE_EXITING){if(exitRequested){running=false;return;}throw std::runtime_error("OpenXR session ended during setup");}
  }
 }
 void frame(){
  XrFrameWaitInfo wait{XR_TYPE_FRAME_WAIT_INFO};XrFrameState frameState{XR_TYPE_FRAME_STATE};xr(xrWaitFrame(session,&wait,&frameState),"Wait setup frame");lastDisplayTime=frameState.predictedDisplayTime;
  XrFrameBeginInfo begin{XR_TYPE_FRAME_BEGIN_INFO};xr(xrBeginFrame(session,&begin),"Begin setup frame");begun=true;
  if(frameState.shouldRender){uint32_t index=0;XrSwapchainImageAcquireInfo a{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};xr(xrAcquireSwapchainImage(chain,&a,&index),"Acquire setup image");acquired=true;
   XrSwapchainImageWaitInfo w{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};w.timeout=XR_INFINITE_DURATION;xr(xrWaitSwapchainImage(chain,&w),"Wait setup image");waited=true;
   if(index>=images.size())throw std::runtime_error("Invalid setup swapchain image index");
   {std::lock_guard<std::mutex> lock(pixelsMutex);if(uploaded[index]!=generation){glBindTexture(GL_TEXTURE_2D,images[index].image);glPixelStorei(GL_UNPACK_ALIGNMENT,4);glTexSubImage2D(GL_TEXTURE_2D,0,0,0,Width,Height,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("Setup panel texture upload failed");uploaded[index]=generation;}shownGeneration=generation;}
   glFlush();XrSwapchainImageReleaseInfo release{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};xr(xrReleaseSwapchainImage(chain,&release),"Release setup image");acquired=waited=false;
  }
  XrCompositionLayerQuad quad{XR_TYPE_COMPOSITION_LAYER_QUAD};quad.space=view;quad.eyeVisibility=XR_EYE_VISIBILITY_BOTH;quad.subImage.swapchain=chain;quad.subImage.imageRect.extent={Width,Height};quad.pose.orientation.w=1;quad.pose.position.z=-1.6f;quad.size={1.4f,1.05f};
  auto layer=reinterpret_cast<const XrCompositionLayerBaseHeader*>(&quad);XrFrameEndInfo end{XR_TYPE_FRAME_END_INFO};end.displayTime=lastDisplayTime;end.environmentBlendMode=XR_ENVIRONMENT_BLEND_MODE_OPAQUE;end.layerCount=frameState.shouldRender?1:0;end.layers=frameState.shouldRender?&layer:nullptr;
  auto result=xrEndFrame(session,&end);begun=false;xr(result,"End setup frame");input();
 }
 bool run(){
  init();auto last=std::chrono::steady_clock::now();double activeWait=0,exitWait=0;bool everRunning=false;
  while(!stopped){auto now=std::chrono::steady_clock::now();double dt=std::chrono::duration<double>(now-last).count();last=now;events();
   everRunning|=running;if(resumed&&!everRunning)activeWait+=dt;
   if(activeWait>30)throw std::runtime_error("OpenXR did not start within 30 foreground seconds");
   if(exitRequested){exitWait+=dt;if(!running) return true;if(exitWait>5)throw std::runtime_error("OpenXR did not finish the setup session");}
   if(running&&resumed){frame();if(ready&&!exitRequested){xr(xrRequestExitSession(session),"Finish setup session");exitRequested=true;}}
   else std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  return false;
 }
};
}

extern "C" JNIEXPORT void JNICALL Java_com_fulldivegames_majorasmaskvr_GameActivity_nativeFramePixels(JNIEnv* env,jclass,jintArray source,jint next){
 if(!source||env->GetArrayLength(source)!=Width*Height)return;jint* in=env->GetIntArrayElements(source,nullptr);if(!in)return;
 {std::lock_guard<std::mutex> lock(pixelsMutex);for(int y=0;y<Height;++y)for(int x=0;x<Width;++x){uint32_t c=in[y*Width+x];pixels[(Height-1-y)*Width+x]=(c&0xff00ff00U)|((c&255U)<<16)|((c>>16)&255U);}generation=next;}
 env->ReleaseIntArrayElements(source,in,JNI_ABORT);
}
extern "C" JNIEXPORT void JNICALL Java_com_fulldivegames_majorasmaskvr_GameActivity_nativeFrameResumed(JNIEnv*,jclass,jboolean value){resumed=value;}
extern "C" JNIEXPORT void JNICALL Java_com_fulldivegames_majorasmaskvr_GameActivity_nativeFrameStop(JNIEnv*,jclass){stopped=true;}
extern "C" JNIEXPORT void JNICALL Java_com_fulldivegames_majorasmaskvr_GameActivity_nativeFrameReady(JNIEnv* env,jclass,jstring root){
 if(!root)return;const char* value=env->GetStringUTFChars(root,nullptr);if(!value)return;
 const char* expected=SDL_AndroidGetExternalStoragePath();char* canonical=expected?realpath(expected,nullptr):nullptr;std::string file=std::string(value)+"/mm.o2r";struct stat info{};
 bool valid=canonical&&std::string(canonical)==value&&stat(file.c_str(),&info)==0&&S_ISREG(info.st_mode)&&info.st_size>0;
 std::free(canonical);
 env->ReleaseStringUTFChars(root,value);if(valid)ready=true;else{jclass error=env->FindClass("java/io/IOException");if(error)env->ThrowNew(error,"Native game and ROM importer storage paths do not match");}
}
#ifdef _WIN32
#define MMVR_FRAME_EXPORT __declspec(dllexport)
#else
#define MMVR_FRAME_EXPORT __attribute__((visibility("default")))
#endif
extern "C" MMVR_FRAME_EXPORT int MMVR_FrameMain(int argc,char** argv){
 auto* env=static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());jobject activity=static_cast<jobject>(SDL_AndroidGetActivity());
 if(!env||!activity)return 1;
 try{
  bool launch=false;{Setup setup(env,activity);launch=setup.run();}
  if(!launch||stopped){env->DeleteLocalRef(activity);return 0;}
  log("Frame setup complete; entering unchanged MMVR game library");
  jclass cls=env->GetObjectClass(activity);jmethodID starting=env->GetMethodID(cls,"onFrameStarting","()V");if(starting)env->CallVoidMethod(activity,starting);env->DeleteLocalRef(cls);
  if(env->ExceptionCheck()){env->ExceptionDescribe();env->ExceptionClear();throw std::runtime_error("Game startup callback failed");}
  void* library=dlopen("lib2ship.so",RTLD_NOW|RTLD_LOCAL);if(!library)throw std::runtime_error(std::string("Load game: ")+dlerror());
  auto mainFunction=reinterpret_cast<int(*)(int,char**)>(dlsym(library,"SDL_main"));if(!mainFunction)throw std::runtime_error("Game SDL_main export unavailable");
  prepareGameVideo();
  int result=mainFunction(argc,argv);env->DeleteLocalRef(activity);return result;
 }catch(const std::exception& e){
  log(std::string("Frame launch failed: ")+e.what());jclass cls=env->GetObjectClass(activity);jmethodID error=env->GetMethodID(cls,"onFrameError","(Ljava/lang/String;)V");jstring text=env->NewStringUTF(e.what());if(error)env->CallVoidMethod(activity,error,text);env->DeleteLocalRef(text);env->DeleteLocalRef(cls);if(env->ExceptionCheck()){env->ExceptionDescribe();env->ExceptionClear();}
  while(!stopped)std::this_thread::sleep_for(std::chrono::milliseconds(20));env->DeleteLocalRef(activity);return 1;
 }
}
