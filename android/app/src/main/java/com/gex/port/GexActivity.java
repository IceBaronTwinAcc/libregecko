package com.gex.port;

import android.content.Context;
import android.content.pm.ActivityInfo;
import android.content.pm.PackageManager;
import android.content.res.Configuration;
import android.graphics.Color;
import android.hardware.input.InputManager;
import android.os.Build;
import android.os.Bundle;
import android.view.DisplayCutout;
import android.view.Display;
import android.view.HapticFeedbackConstants;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.View;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.widget.RelativeLayout;
import java.io.File;
import org.libsdl.app.SDLActivity;

public class GexActivity extends SDLActivity {

    private boolean avoidNotch = true;
    private int cutoutLeft = 0;
    private int cutoutTop = 0;
    private int cutoutRight = 0;
    private int cutoutBottom = 0;
    private InputManager inputManager = null;
    private int requestedFrameRate = 60;

    private final InputManager.InputDeviceListener inputDeviceListener =
        new InputManager.InputDeviceListener() {
            @Override
            public void onInputDeviceAdded(int deviceId) {
                pushDeviceCapabilities();
            }

            @Override
            public void onInputDeviceRemoved(int deviceId) {
                pushDeviceCapabilities();
            }

            @Override
            public void onInputDeviceChanged(int deviceId) {
                pushDeviceCapabilities();
            }
        };

    private native void nativeSetSafeAreaInsets(int left, int top, int right, int bottom);
    private native void nativeSetDeviceCapabilities(boolean hasTouchscreen, boolean hasHardwareKeyboard);
    private native void nativeTriggerBack();

    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "main" };
    }

    @Override
    protected String[] getArguments() {
        File directory = getExternalFilesDir(null);
        if (directory != null) {
            File request = new File(directory, "record-demo.request");
            if (request.isFile() && request.delete()) {
                File demo = new File(directory, "demo-" + System.currentTimeMillis() + ".gxdemo");
                return new String[] { "--skip-intro", "--record-demo", demo.getAbsolutePath() };
            }
        }
        return super.getArguments();
    }

    @Override
    public void setOrientationBis(int w, int h, boolean resizable, String hint) {
        super.setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE);
    }

    @Override
    public void setRequestedOrientation(int requestedOrientation) {
        // Prevent SDL2 or the system from unlocking portrait orientation.
        super.setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE);
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE);
        super.onCreate(savedInstanceState);
        configureDisplayCutout();
        hideSystemBars();
        setupSafeAreaInsets();
        if (mSurface != null) {
            mSurface.getHolder().addCallback(new SurfaceHolder.Callback() {
                @Override
                public void surfaceCreated(SurfaceHolder holder) {
                    updateFrameRate();
                }

                @Override
                public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
                    updateFrameRate();
                }

                @Override
                public void surfaceDestroyed(SurfaceHolder holder) {}
            });
        }
        inputManager = (InputManager) getSystemService(Context.INPUT_SERVICE);
        if (inputManager != null) {
            inputManager.registerInputDeviceListener(inputDeviceListener, null);
        }
        pushDeviceCapabilities();
    }

    @Override
    protected void onResume() {
        super.onResume();
        super.setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE);
        configureDisplayCutout();
        updateCutoutInsetsFromRoot();
        applyDisplayCutoutInsets();
        pushDeviceCapabilities();
        updateFrameRate();
    }

    @Override
    protected void onDestroy() {
        if (inputManager != null) {
            inputManager.unregisterInputDeviceListener(inputDeviceListener);
            inputManager = null;
        }
        super.onDestroy();
        if (isFinishing()) {
            // Native game globals have process lifetime; SDL teardown must complete before a fresh session.
            android.os.Process.killProcess(android.os.Process.myPid());
        }
    }

    private boolean hasTouchscreenDevice() {
        return getPackageManager().hasSystemFeature(PackageManager.FEATURE_TOUCHSCREEN);
    }

    private boolean hasHardwareKeyboardDevice() {
        for (int id : InputDevice.getDeviceIds()) {
            InputDevice dev = InputDevice.getDevice(id);
            if (dev == null) continue;
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q && !dev.isEnabled()) continue;
            if (dev.isVirtual()) continue;
            int sources = dev.getSources();
            if ((sources & InputDevice.SOURCE_KEYBOARD) == InputDevice.SOURCE_KEYBOARD
                && dev.getKeyboardType() == InputDevice.KEYBOARD_TYPE_ALPHABETIC) {
                return true;
            }
        }
        return false;
    }

    private void pushDeviceCapabilities() {
        try {
            nativeSetDeviceCapabilities(hasTouchscreenDevice(), hasHardwareKeyboardDevice());
        } catch (UnsatisfiedLinkError ignored) {
            // Native library may not be loaded yet during early onCreate.
        }
    }

    @Override
    public void onConfigurationChanged(Configuration newConfig) {
        super.onConfigurationChanged(newConfig);
        if (newConfig.orientation != Configuration.ORIENTATION_LANDSCAPE) {
            super.setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE);
        }
        configureDisplayCutout();
        getWindow().getDecorView().requestApplyInsets();
        updateCutoutInsetsFromRoot();
        applyDisplayCutoutInsets();
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) {
            super.setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE);
            configureDisplayCutout();
            hideSystemBars();
            updateCutoutInsetsFromRoot();
            applyDisplayCutoutInsets();
            pushDeviceCapabilities();
        }
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        if (event.getKeyCode() == KeyEvent.KEYCODE_BACK) {
            if (event.getAction() == KeyEvent.ACTION_DOWN && event.getRepeatCount() == 0) {
                nativeTriggerBack();
            }
            return true;
        }
        return super.dispatchKeyEvent(event);
    }

    @SuppressWarnings("unused")
    public void applyFrameRate(final int framesPerSecond) {
        runOnUiThread(() -> {
            requestedFrameRate = framesPerSecond == 30 ? 30 : 60;
            updateFrameRate();
        });
    }

    private void updateFrameRate() {
        if (mSurface == null) return;
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            Surface surface = mSurface.getHolder().getSurface();
            if (surface == null || !surface.isValid()) return;
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
                surface.setFrameRate(requestedFrameRate, Surface.FRAME_RATE_COMPATIBILITY_FIXED_SOURCE,
                    Surface.CHANGE_FRAME_RATE_ONLY_IF_SEAMLESS);
            } else {
                surface.setFrameRate(requestedFrameRate, Surface.FRAME_RATE_COMPATIBILITY_FIXED_SOURCE);
            }
        } else {
            Display display = mSurface.getDisplay();
            if (display == null) return;
            Display.Mode current = display.getMode();
            Display.Mode[] modes = display.getSupportedModes();
            float[] rates = new float[modes.length];
            for (int i = 0; i < modes.length; ++i) {
                if (modes[i].getPhysicalWidth() == current.getPhysicalWidth()
                    && modes[i].getPhysicalHeight() == current.getPhysicalHeight()) {
                    rates[i] = modes[i].getRefreshRate();
                }
            }
            float selected = RefreshRatePolicy.select(rates, requestedFrameRate);
            if (selected == 0) return;
            for (int i = 0; i < modes.length; ++i) {
                if (rates[i] == selected) {
                    WindowManager.LayoutParams params = getWindow().getAttributes();
                    if (params.preferredDisplayModeId != modes[i].getModeId()) {
                        params.preferredDisplayModeId = modes[i].getModeId();
                        getWindow().setAttributes(params);
                    }
                    break;
                }
            }
        }
    }

    @SuppressWarnings("unused")
    public void applyAvoidNotch(final boolean enabled) {
        runOnUiThread(() -> {
            avoidNotch = enabled;
            configureDisplayCutout();
            getWindow().getDecorView().requestApplyInsets();
            updateCutoutInsetsFromRoot();
            applyDisplayCutoutInsets();
        });
    }

    @SuppressWarnings("unused")
    public void vibrateTouch(final boolean press) {
        runOnUiThread(() -> {
            View v = (mSurface != null) ? mSurface : getWindow().getDecorView();
            if (v == null) return;
            int feedback;
            if (press) {
                feedback = HapticFeedbackConstants.VIRTUAL_KEY;
            } else if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O_MR1) {
                feedback = HapticFeedbackConstants.VIRTUAL_KEY_RELEASE;
            } else {
                feedback = HapticFeedbackConstants.KEYBOARD_TAP;
            }
            v.performHapticFeedback(feedback);
        });
    }

    private void configureDisplayCutout() {
        getWindow().getDecorView().setBackgroundColor(Color.BLACK);
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.P) return;
        WindowManager.LayoutParams params = getWindow().getAttributes();
        int targetMode;
        if (Build.VERSION.SDK_INT >= 35) {
            // Android 15+ enforces edge-to-edge (ALWAYS); safe-area margins handle avoidNotch.
            targetMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS;
        } else if (avoidNotch) {
            targetMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_NEVER;
        } else if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            targetMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS;
        } else {
            targetMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
        }
        if (params.layoutInDisplayCutoutMode != targetMode) {
            params.layoutInDisplayCutoutMode = targetMode;
            getWindow().setAttributes(params);
        }
    }

    private void setupSafeAreaInsets() {
        if (mLayout == null) return;
        mLayout.setBackgroundColor(Color.BLACK);
        if (mSurface != null) {
            mSurface.setLayoutParams(new RelativeLayout.LayoutParams(
                RelativeLayout.LayoutParams.MATCH_PARENT,
                RelativeLayout.LayoutParams.MATCH_PARENT
            ));
        }
        View decor = getWindow().getDecorView();
        @SuppressWarnings("deprecation")
        View.OnSystemUiVisibilityChangeListener visListener = visibility -> decor.post(() -> {
            configureDisplayCutout();
            updateCutoutInsetsFromRoot();
            applyDisplayCutoutInsets();
        });
        decor.setOnSystemUiVisibilityChangeListener(visListener);
        decor.setOnApplyWindowInsetsListener((view, insets) -> {
            extractCutoutFromInsets(insets);
            applyDisplayCutoutInsets();
            return view.onApplyWindowInsets(insets);
        });
        decor.requestApplyInsets();
        updateCutoutInsetsFromRoot();
        applyDisplayCutoutInsets();
    }

    private void extractCutoutFromInsets(WindowInsets insets) {
        if (insets == null || Build.VERSION.SDK_INT < Build.VERSION_CODES.P) return;
        DisplayCutout dc = insets.getDisplayCutout();
        if (dc != null) {
            cutoutLeft = dc.getSafeInsetLeft();
            cutoutTop = dc.getSafeInsetTop();
            cutoutRight = dc.getSafeInsetRight();
            cutoutBottom = dc.getSafeInsetBottom();
        } else {
            cutoutLeft = 0;
            cutoutTop = 0;
            cutoutRight = 0;
            cutoutBottom = 0;
        }
    }

    private void updateCutoutInsetsFromRoot() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.P) return;
        WindowInsets rootInsets = getWindow().getDecorView().getRootWindowInsets();
        if (rootInsets != null) {
            extractCutoutFromInsets(rootInsets);
        }
    }

    private void applyDisplayCutoutInsets() {
        if (mSurface != null && mSurface.getLayoutParams() instanceof RelativeLayout.LayoutParams) {
            RelativeLayout.LayoutParams lp = (RelativeLayout.LayoutParams) mSurface.getLayoutParams();
            int l = avoidNotch ? cutoutLeft : 0;
            int t = avoidNotch ? cutoutTop : 0;
            int r = avoidNotch ? cutoutRight : 0;
            int b = avoidNotch ? cutoutBottom : 0;
            if (lp.leftMargin != l || lp.topMargin != t || lp.rightMargin != r || lp.bottomMargin != b) {
                lp.setMargins(l, t, r, b);
                mSurface.setLayoutParams(lp);
            }
        }
        try {
            if (avoidNotch) {
                nativeSetSafeAreaInsets(0, 0, 0, 0);
            } else {
                nativeSetSafeAreaInsets(cutoutLeft, cutoutTop, cutoutRight, cutoutBottom);
            }
        } catch (UnsatisfiedLinkError ignored) {
            // Native library may not be loaded yet during early onCreate.
        }
    }

    private void hideSystemBars() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            getWindow().setDecorFitsSystemWindows(false);
            WindowInsetsController controller = getWindow().getInsetsController();
            if (controller != null) {
                controller.hide(WindowInsets.Type.statusBars() | WindowInsets.Type.navigationBars());
                controller.setSystemBarsBehavior(
                    WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
                );
            }
        } else {
            @SuppressWarnings("deprecation")
            int flags = View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                | View.SYSTEM_UI_FLAG_FULLSCREEN;
            getWindow().getDecorView().setSystemUiVisibility(flags);
        }
    }
}
