package com.fulldivegames.majorasmaskvr;

import android.content.Context;
import java.io.File;
import java.io.FileOutputStream;
import java.nio.charset.StandardCharsets;

/** Starts before SDL loads any native libraries, including failures before XR. */
final class FrameDiagnostics {
    static void install(Context context) {
        final Context app = context.getApplicationContext();
        final Thread.UncaughtExceptionHandler previous = Thread.getDefaultUncaughtExceptionHandler();
        Thread.setDefaultUncaughtExceptionHandler((thread, error) -> {
            log(app, "Uncaught on " + thread.getName() + ": " + android.util.Log.getStackTraceString(error));
            if (previous != null) previous.uncaughtException(thread, error);
        });
        log(app, "Activity startup; Android SDK " + android.os.Build.VERSION.SDK_INT);
    }
    static synchronized void log(Context context, String text) {
        android.util.Log.i("MMVR-Frame", text);
        try {
            File root = context.getExternalFilesDir(null);
            if (root == null) root = context.getFilesDir();
            File file = new File(root, "frame-java-startup.log");
            // Keep the previous launch, but bound repeated failure reports.
            if (file.length() > 256 * 1024) {
                File old = new File(root, "frame-java-startup.previous.log");
                java.nio.file.Files.move(file.toPath(), old.toPath(), java.nio.file.StandardCopyOption.REPLACE_EXISTING);
            }
            try (FileOutputStream out = new FileOutputStream(file, true)) {
                out.write((System.currentTimeMillis() + " " + text + "\n").getBytes(StandardCharsets.UTF_8));
            }
        } catch (Exception error) {
            android.util.Log.w("MMVR-Frame", "Could not persist Java startup diagnostic", error);
        }
    }
}
