package com.bigbluebubble.ioracle;

import android.app.Activity;
import android.os.Bundle;
import android.opengl.GLSurfaceView;
import android.widget.TextView;
import java.io.*;
import java.nio.charset.StandardCharsets;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

public final class OracleActivity extends Activity {
    static { System.loadLibrary("ioracle"); }
    private GLSurfaceView surface;
    private static native String nativeStart(String root);
    private static native void nativeDraw(int width, int height);

    @Override public void onCreate(Bundle saved) {
        super.onCreate(saved);
        try {
            File root = new File(getFilesDir(), "data");
            extractAssets(root);
            new File(getFilesDir(), "save").mkdirs();
            surface = new GLSurfaceView(this);
            surface.setEGLContextClientVersion(1);
            surface.setPreserveEGLContextOnPause(true);
            surface.setRenderer(new GLSurfaceView.Renderer() {
                private int width, height;
                @Override public void onSurfaceCreated(GL10 gl, EGLConfig config) {
                    String error = nativeStart(root.getAbsolutePath());
                    if (error != null) runOnUiThread(() -> showError(error));
                }
                @Override public void onSurfaceChanged(GL10 gl, int w, int h) {
                    width = w; height = h;
                }
                @Override public void onDrawFrame(GL10 gl) { nativeDraw(width, height); }
            });
            surface.setRenderMode(GLSurfaceView.RENDERMODE_CONTINUOUSLY);
            setContentView(surface);
        } catch (IOException ex) { showError(ex.toString()); }
    }

    private void showError(String message) {
        TextView text = new TextView(this);
        text.setPadding(24,24,24,24);
        text.setText("I, Oracle startup failed:\n" + message);
        setContentView(text);
    }

    private void extractAssets(File root) throws IOException {
        root.mkdirs();
        try (BufferedReader manifest = new BufferedReader(new InputStreamReader(
                getAssets().open("ioracle-assets.txt"), StandardCharsets.UTF_8))) {
            String fingerprint = manifest.readLine();
            if (fingerprint == null) throw new IOException("Empty asset manifest");
            File stamp = new File(root, ".version");
            if (stamp.isFile()) {
                try (BufferedReader old = new BufferedReader(new FileReader(stamp))) {
                    if (fingerprint.equals(old.readLine())) return;
                }
                if (!stamp.delete()) throw new IOException("Could not invalidate asset cache");
            }
            String name;
            while ((name = manifest.readLine()) != null) {
                File out = new File(root, name);
                if (!out.getCanonicalPath().startsWith(root.getCanonicalPath()+File.separator))
                    throw new IOException("Invalid asset name");
                out.getParentFile().mkdirs();
                try (InputStream in = getAssets().open("data/" + name);
                     OutputStream target = new FileOutputStream(out)) {
                    byte[] buffer = new byte[32768];
                    int size;
                    while ((size = in.read(buffer)) != -1) target.write(buffer, 0, size);
                }
            }
            try (Writer writer = new FileWriter(stamp)) { writer.write(fingerprint); }
        }
    }

    @Override protected void onPause() {
        super.onPause(); if (surface != null) surface.onPause();
    }
    @Override protected void onResume() {
        super.onResume(); if (surface != null) surface.onResume();
    }
}
