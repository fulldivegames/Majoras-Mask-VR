package com.fulldivegames.majorasmaskvr;

import android.content.Context;
import android.graphics.PixelFormat;
import android.hardware.HardwareBuffer;
import android.media.Image;
import android.media.ImageReader;
import android.os.Handler;
import android.os.HandlerThread;
import android.view.Surface;
import android.view.SurfaceHolder;
import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLSurface;

/** An app-owned GPU surface; OpenXR presents the headset, not this mirror. */
final class FrameSurface extends SDLSurface {
    private final HandlerThread drain = new HandlerThread("MMVR-Frame-surface");
    private ImageReader reader;
    private final Context context;
    private boolean closed;
    FrameSurface(Context context) {
        super(context);
        this.context = context.getApplicationContext();
    }
    private void createMirror() {
        if (closed) throw new IllegalStateException("Frame mirror is closed");
        if (reader != null) return;
        FrameDiagnostics.log(context, "Creating SDL mirror after ROM-independent XR setup");
        reader = ImageReader.newInstance(1024, 768, PixelFormat.RGBA_8888, 3,
                HardwareBuffer.USAGE_GPU_COLOR_OUTPUT | HardwareBuffer.USAGE_GPU_SAMPLED_IMAGE);
        drain.start();
        reader.setOnImageAvailableListener(source -> {
            try (Image image = source.acquireLatestImage()) { }
            catch (IllegalStateException ignored) { }
        }, new Handler(drain.getLooper()));
    }
    @Override public synchronized Surface getNativeSurface() { createMirror(); return reader.getSurface(); }
    // Controller and headset tracking come from OpenXR, not Android sensors.
    @Override public void enableSensor(int sensorType, boolean enabled) { }
    @Override public void surfaceCreated(SurfaceHolder holder) { }
    @Override public void surfaceChanged(SurfaceHolder holder, int format, int w, int h) { }
    @Override public void surfaceDestroyed(SurfaceHolder holder) { }
    void ready() {
        if (closed) return;
        mWidth = 1024; mHeight = 768;
        SDLActivity.onNativeSurfaceCreated();
        SDLActivity.nativeSetScreenResolution(1024, 768, 1024, 768, mDisplay == null ? 60 : mDisplay.getRefreshRate());
        SDLActivity.onNativeResize();
        SDLActivity.onNativeSurfaceChanged();
        mIsSurfaceReady = true;
        SDLActivity.handleNativeState();
    }
    synchronized void close() {
        if (closed) return;
        closed = true; mIsSurfaceReady = false;
        if (reader != null) {
            reader.setOnImageAvailableListener(null, null);
            reader.close(); drain.quitSafely();
        }
    }
}
