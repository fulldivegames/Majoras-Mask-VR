# Majora's Mask VR - Steam Frame (untested)

This standalone APK is **untested on Steam Frame and not confirmed working**. It contains the same game library, gameplay options and assets as Quest 0.37, with a separate startup path for Frame. It needs your own legally dumped supported Majora's Mask ROM; no ROM is included.

## Install and launch

Use the **Steam Frame APK**, not the Quest APK or Windows ZIP.

With the SteamOS Devkit Client, pair your Frame in Developer Mode. Put the APK in its own folder, choose that folder as **Local Folder**, set **Start Command** to the APK's filename, and choose **Android** as the runtime. Upload, then Start. Valve's [deployment instructions](https://partner.steamgames.com/doc/steamhardware/steamframe/loadgames) explain these fields.

For manual ADB installation, first launch **Lepton Development** and connect to its Android environment using [Valve's Lepton ADB instructions](https://partner.steamgames.com/doc/steamhardware/steamframe/adb_lepton). Then run:

```text
adb install -r -g MMVR-Steam-Frame-0.37-build282.apk
adb shell am start -W -n com.fulldivegames.majorasmaskvr.steamframe/com.fulldivegames.majorasmaskvr.GameActivity
```

Copy your supported ROM into Downloads. In the headset setup panel, browse to the ROM and select it; a compatible `mm.o2r` can also be imported. Use a thumbstick to move and trigger or A/X to select. Setup requires Touch-compatible controller mapping, which [Valve documents as Frame's default](https://partner.steamgames.com/doc/steamhardware/steamframe/engines/custom).

## If it fails to open

Please say whether installation failed, the app immediately closed, a black screen appeared, or the ROM setup panel appeared. Capture the existing launch log after the attempt:

```text
adb logcat -d -v threadtime -s MMVR-Frame:V SDL:V AndroidRuntime:E OpenXR-Loader:V "*:S" > mmvr-frame-launch.txt
adb pull /sdcard/Android/data/com.fulldivegames.majorasmaskvr.steamframe/files/frame-java-startup.log
adb pull /sdcard/Android/data/com.fulldivegames.majorasmaskvr.steamframe/files/frame-startup.log
```

One or both startup files may be absent if failure occurred earlier. Share whichever files were captured. Installing a newer APK over the app preserves its own data; avoid uninstalling to update. Frame updates are manual for now.
