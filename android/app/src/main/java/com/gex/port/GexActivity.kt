package com.gex.port

import android.content.Context
import android.content.pm.ActivityInfo
import android.content.pm.PackageManager
import android.content.res.Configuration
import android.graphics.Color
import android.hardware.input.InputManager
import android.os.Build
import android.os.Bundle
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.view.WindowManager
import android.widget.RelativeLayout
import androidx.core.view.ViewCompat
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import org.libsdl.app.SDLActivity

class GexActivity : SDLActivity() {

    private var touchOverlay: TouchControlsOverlayView? = null
    private var editorBar: TouchEditorBar? = null
    private var savedLayoutBeforeEdit: List<TouchControlItem>? = null
    private var layoutItems: MutableList<TouchControlItem> = mutableListOf()

    private var dpadStyle: Int = 0
    private var touchOpacity: Int = 70
    private var touchScale: Int = 100
    private var touchHaptics: Int = 1
    private var touchSettingsInitialized: Boolean = false
    private var physicalControllerConnected: Boolean = false
    private var externalInputConnected: Boolean = false
    private var externalInputObserved: Boolean = false
    private var inputManager: InputManager? = null
    private var avoidNotch: Boolean = true
    private var cutoutLeft: Int = 0
    private var cutoutTop: Int = 0
    private var cutoutRight: Int = 0
    private var cutoutBottom: Int = 0

    private val inputDeviceListener = object : InputManager.InputDeviceListener {
        override fun onInputDeviceAdded(deviceId: Int) = refreshExternalInputState()
        override fun onInputDeviceRemoved(deviceId: Int) = refreshExternalInputState()
        override fun onInputDeviceChanged(deviceId: Int) = refreshExternalInputState()
    }

    private external fun nativeSetTouchButton(buttonId: Int, pressed: Boolean)
    private external fun nativeSetTouchDirection(xAxis: Float, yAxis: Float)
    private external fun nativeTriggerBack()

    override fun getLibraries(): Array<String> = arrayOf("SDL2", "main")

    override fun setOrientationBis(w: Int, h: Int, resizable: Boolean, hint: String?) {
        super.setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE)
    }

    override fun setRequestedOrientation(requestedOrientation: Int) {
        // Prevent SDL2 or the system from unlocking portrait orientation.
        super.setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE)
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE)
        super.onCreate(savedInstanceState)
        configureDisplayCutout()
        hideSystemBars()
        setupSafeAreaInsets()
        inputManager = getSystemService(Context.INPUT_SERVICE) as? InputManager
        inputManager?.registerInputDeviceListener(inputDeviceListener, null)
        externalInputConnected = hasHardwareKeyboardOrJoystick()
        layoutItems = TouchLayoutStore.load(this, dpadStyle)
        setupTouchOverlay()
    }

    override fun onPause() {
        touchOverlay?.releaseAllInputs()
        super.onPause()
    }

    override fun onResume() {
        super.onResume()
        super.setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE)
        refreshExternalInputState()
        configureDisplayCutout()
        updateCutoutInsetsFromRoot()
        applyDisplayCutoutInsets()
    }

    override fun onConfigurationChanged(newConfig: Configuration) {
        super.onConfigurationChanged(newConfig)
        if (newConfig.orientation != Configuration.ORIENTATION_LANDSCAPE) {
            super.setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE)
        }
        refreshExternalInputState()
        configureDisplayCutout()
        ViewCompat.requestApplyInsets(window.decorView)
        updateCutoutInsetsFromRoot()
        applyDisplayCutoutInsets()
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) {
            super.setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE)
            configureDisplayCutout()
            hideSystemBars()
            updateCutoutInsetsFromRoot()
            applyDisplayCutoutInsets()
        } else {
            touchOverlay?.releaseAllInputs()
        }
    }

    override fun onDestroy() {
        inputManager?.unregisterInputDeviceListener(inputDeviceListener)
        inputManager = null
        super.onDestroy()
    }

    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        if (event.keyCode == KeyEvent.KEYCODE_BACK) {
            if (event.action == KeyEvent.ACTION_DOWN && event.repeatCount == 0) {
                if (touchOverlay?.isEditMode() == true) {
                    exitTouchEditor(save = false)
                } else {
                    nativeTriggerBack()
                }
            }
            return true
        }
        if (touchOverlay?.isEditMode() == true) {
            return true
        }
        if (event.action == KeyEvent.ACTION_DOWN && isExternalInputKeyEvent(event)) {
            if (!externalInputObserved) {
                externalInputObserved = true
                applyOverlayAppearance()
            }
        }
        return super.dispatchKeyEvent(event)
    }

    override fun dispatchGenericMotionEvent(ev: MotionEvent): Boolean {
        val src = ev.source
        if ((src and InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK ||
            (src and InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD
        ) {
            if (!externalInputObserved) {
                externalInputObserved = true
                applyOverlayAppearance()
            }
        }
        return super.dispatchGenericMotionEvent(ev)
    }

    private fun isExternalInputKeyEvent(event: KeyEvent): Boolean {
        return when (event.keyCode) {
            KeyEvent.KEYCODE_BACK,
            KeyEvent.KEYCODE_VOLUME_UP,
            KeyEvent.KEYCODE_VOLUME_DOWN,
            KeyEvent.KEYCODE_VOLUME_MUTE,
            KeyEvent.KEYCODE_POWER,
            KeyEvent.KEYCODE_HOME,
            KeyEvent.KEYCODE_APP_SWITCH,
            KeyEvent.KEYCODE_HEADSETHOOK,
            KeyEvent.KEYCODE_MEDIA_PLAY_PAUSE,
            KeyEvent.KEYCODE_CAMERA -> false
            else -> true
        }
    }

    @Suppress("unused")
    fun applyTouchSettings(style: Int, opacity: Int, scale: Int, haptics: Int) {
        runOnUiThread {
            val isInitial = !touchSettingsInitialized
            touchSettingsInitialized = true
            val styleChanged = (style != dpadStyle)
            dpadStyle = style
            touchOpacity = opacity.coerceIn(10, 100)
            touchScale = scale.coerceIn(70, 130)
            touchHaptics = haptics

            if (isInitial) {
                if (!TouchLayoutStore.hasSavedLayout(this)) {
                    layoutItems = TouchLayoutStore.defaultLayout(dpadStyle)
                    touchOverlay?.setLayoutItems(layoutItems)
                }
            } else if (styleChanged && TouchLayoutStore.applyDpadStyle(layoutItems, dpadStyle)) {
                touchOverlay?.setLayoutItems(layoutItems)
                if (TouchLayoutStore.hasSavedLayout(this)) {
                    TouchLayoutStore.save(this, layoutItems)
                }
            }
            applyOverlayAppearance()
        }
    }

    @Suppress("unused")
    fun openTouchEditor() {
        runOnUiThread {
            enterTouchEditor()
        }
    }

    @Suppress("unused")
    fun onPhysicalControllerChanged(connected: Boolean) {
        runOnUiThread {
            physicalControllerConnected = connected
            applyOverlayAppearance()
        }
    }

    @Suppress("unused")
    fun applyAvoidNotch(enabled: Boolean) {
        runOnUiThread {
            avoidNotch = enabled
            configureDisplayCutout()
            ViewCompat.requestApplyInsets(window.decorView)
            updateCutoutInsetsFromRoot()
            applyDisplayCutoutInsets()
        }
    }

    private fun configureDisplayCutout() {
        window.decorView.setBackgroundColor(Color.BLACK)
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.P) return
        val params = window.attributes
        val targetMode = if (Build.VERSION.SDK_INT >= 35) {
            // Android 15+ enforces edge-to-edge (ALWAYS); safe-area margins handle avoidNotch.
            WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS
        } else if (avoidNotch) {
            WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_NEVER
        } else if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS
        } else {
            WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES
        }
        if (params.layoutInDisplayCutoutMode != targetMode) {
            params.layoutInDisplayCutoutMode = targetMode
            window.attributes = params
        }
    }

    private fun setupSafeAreaInsets() {
        val root = mLayout ?: return
        root.setBackgroundColor(Color.BLACK)
        mSurface?.layoutParams = RelativeLayout.LayoutParams(
            RelativeLayout.LayoutParams.MATCH_PARENT,
            RelativeLayout.LayoutParams.MATCH_PARENT,
        )
        @Suppress("DEPRECATION")
        window.decorView.setOnSystemUiVisibilityChangeListener {
            // SDLActivity.COMMAND_SET_WINDOW_STYLE resets layoutInDisplayCutoutMode to SHORT_EDGES;
            // re-apply our configured cutout mode and safe-area margins right after.
            window.decorView.post {
                configureDisplayCutout()
                updateCutoutInsetsFromRoot()
                applyDisplayCutoutInsets()
            }
        }
        ViewCompat.setOnApplyWindowInsetsListener(window.decorView) { view, insets ->
            val cutout = insets.getInsets(WindowInsetsCompat.Type.displayCutout())
            var l = cutout.left
            var t = cutout.top
            var r = cutout.right
            var b = cutout.bottom
            if (l == 0 && t == 0 && r == 0 && b == 0) {
                insets.displayCutout?.let { dc ->
                    l = dc.safeInsetLeft
                    t = dc.safeInsetTop
                    r = dc.safeInsetRight
                    b = dc.safeInsetBottom
                }
            }
            if (l != cutoutLeft || t != cutoutTop || r != cutoutRight || b != cutoutBottom) {
                cutoutLeft = l
                cutoutTop = t
                cutoutRight = r
                cutoutBottom = b
                applyDisplayCutoutInsets()
            }
            ViewCompat.onApplyWindowInsets(view, insets)
        }
        ViewCompat.requestApplyInsets(window.decorView)
        updateCutoutInsetsFromRoot()
        applyDisplayCutoutInsets()
    }

    private fun updateCutoutInsetsFromRoot() {
        var l = 0
        var t = 0
        var r = 0
        var b = 0
        val rootInsets = ViewCompat.getRootWindowInsets(window.decorView)
        if (rootInsets != null) {
            val cutout = rootInsets.getInsets(WindowInsetsCompat.Type.displayCutout())
            l = cutout.left
            t = cutout.top
            r = cutout.right
            b = cutout.bottom
            if (l == 0 && t == 0 && r == 0 && b == 0) {
                rootInsets.displayCutout?.let { dc ->
                    l = dc.safeInsetLeft
                    t = dc.safeInsetTop
                    r = dc.safeInsetRight
                    b = dc.safeInsetBottom
                }
            }
        }
        if (l == 0 && t == 0 && r == 0 && b == 0 && Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            val wmCutout = windowManager.currentWindowMetrics.windowInsets.displayCutout
            if (wmCutout != null) {
                l = wmCutout.safeInsetLeft
                t = wmCutout.safeInsetTop
                r = wmCutout.safeInsetRight
                b = wmCutout.safeInsetBottom
            }
        }
        cutoutLeft = l
        cutoutTop = t
        cutoutRight = r
        cutoutBottom = b
    }

    private fun applyDisplayCutoutInsets() {
        val root = mLayout ?: return
        // On API 28-34 with avoidNotch enabled, LAYOUT_IN_DISPLAY_CUTOUT_MODE_NEVER already
        // restricts the entire window to the safe area; applying margins on top would double-inset.
        val useViewMargins = avoidNotch && (Build.VERSION.SDK_INT >= 35 || Build.VERSION.SDK_INT < Build.VERSION_CODES.P)
        val left = if (useViewMargins) cutoutLeft else 0
        val top = if (useViewMargins) cutoutTop else 0
        val right = if (useViewMargins) cutoutRight else 0
        val bottom = if (useViewMargins) cutoutBottom else 0

        val lp = root.layoutParams as? ViewGroup.MarginLayoutParams
        if (lp != null) {
            if (lp.leftMargin != left || lp.topMargin != top ||
                lp.rightMargin != right || lp.bottomMargin != bottom
            ) {
                lp.setMargins(left, top, right, bottom)
                root.layoutParams = lp
                root.requestLayout()
                mSurface?.requestLayout()
            }
        } else {
            root.setPadding(left, top, right, bottom)
            root.requestLayout()
            mSurface?.requestLayout()
        }
    }

    private fun hideSystemBars() {
        WindowCompat.setDecorFitsSystemWindows(window, false)
        val controller = WindowInsetsControllerCompat(window, window.decorView)
        controller.hide(WindowInsetsCompat.Type.systemBars())
        controller.systemBarsBehavior =
            WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
    }

    private fun setupTouchOverlay() {
        val root = mLayout ?: return
        touchOverlay?.let { root.removeView(it) }

        val overlay = TouchControlsOverlayView(this).apply {
            setLayoutItems(layoutItems)
            inputListener = object : TouchControlsOverlayView.InputListener {
                override fun onDirectionChanged(xAxis: Float, yAxis: Float) {
                    nativeSetTouchDirection(xAxis, yAxis)
                }

                override fun onButtonChanged(buttonId: Int, pressed: Boolean) {
                    nativeSetTouchButton(buttonId, pressed)
                }
            }
            editListener = object : TouchControlsOverlayView.EditListener {
                override fun onSelectionChanged(selected: TouchControlItem?) {
                    editorBar?.updateSelection(selected)
                }

                override fun onDragNearTopChanged(nearTop: Boolean) {
                    editorBar?.setDockedAtBottom(nearTop)
                }
            }
        }
        val params = RelativeLayout.LayoutParams(
            RelativeLayout.LayoutParams.MATCH_PARENT,
            RelativeLayout.LayoutParams.MATCH_PARENT,
        )
        root.addView(overlay, params)
        touchOverlay = overlay
        applyOverlayAppearance()
    }

    private fun enterTouchEditor() {
        val root = mLayout ?: return
        val overlay = touchOverlay ?: return
        if (overlay.isEditMode()) return

        savedLayoutBeforeEdit = layoutItems.map { it.copyItem() }
        overlay.setLayoutItems(layoutItems)
        overlay.setEditMode(true, touchOpacity)

        val bar = TouchEditorBar(
            this,
            object : TouchEditorBar.Callbacks {
                override fun onAddRequested(type: TouchControlType) {
                    overlay.addControl(type)
                }

                override fun onRemoveSelected() {
                    overlay.removeSelectedControl()
                }

                override fun onScaleDelta(delta: Float) {
                    overlay.adjustSelectedScale(delta)
                }

                override fun onResetDefaults() {
                    val defaults = TouchLayoutStore.defaultLayout(dpadStyle)
                    overlay.setLayoutItems(defaults)
                    editorBar?.updateSelection(overlay.getSelectedItem())
                }

                override fun onSave() {
                    exitTouchEditor(save = true)
                }

                override fun onCancel() {
                    exitTouchEditor(save = false)
                }

                override fun currentItems(): List<TouchControlItem> = overlay.getLayoutItems()
            },
        )
        root.addView(bar.view, bar.layoutParams(atBottom = false))
        bar.updateSelection(overlay.getSelectedItem())
        editorBar = bar
        applyOverlayAppearance()
    }

    private fun exitTouchEditor(save: Boolean) {
        val root = mLayout ?: return
        val overlay = touchOverlay ?: return
        if (!overlay.isEditMode()) return

        if (save) {
            layoutItems = overlay.getLayoutItems().toMutableList()
            TouchLayoutStore.save(this, layoutItems)
        } else {
            val previous = savedLayoutBeforeEdit ?: TouchLayoutStore.load(this, dpadStyle)
            layoutItems = previous.map { it.copyItem() }.toMutableList()
            overlay.setLayoutItems(layoutItems)
        }
        savedLayoutBeforeEdit = null

        editorBar?.let { root.removeView(it.view) }
        editorBar = null
        overlay.setEditMode(false, touchOpacity)
        applyOverlayAppearance()
    }

    private fun hasTouchscreen(): Boolean {
        if (!packageManager.hasSystemFeature(PackageManager.FEATURE_TOUCHSCREEN)) return false
        if (resources.configuration.touchscreen == Configuration.TOUCHSCREEN_NOTOUCH) return false
        val im = inputManager ?: (getSystemService(Context.INPUT_SERVICE) as? InputManager) ?: return true
        return im.inputDeviceIds.any { id ->
            val dev = im.getInputDevice(id) ?: return@any false
            !dev.isVirtual &&
                (Build.VERSION.SDK_INT < Build.VERSION_CODES.O_MR1 || dev.isEnabled) &&
                (dev.sources and InputDevice.SOURCE_TOUCHSCREEN) == InputDevice.SOURCE_TOUCHSCREEN
        }
    }

    private fun hasHardwareKeyboardOrJoystick(): Boolean {
        val cfg = resources.configuration
        if (cfg.keyboard != Configuration.KEYBOARD_NOKEYS &&
            cfg.hardKeyboardHidden == Configuration.HARDKEYBOARDHIDDEN_NO
        ) {
            return true
        }

        val im = inputManager ?: (getSystemService(Context.INPUT_SERVICE) as? InputManager) ?: return false
        for (id in im.inputDeviceIds) {
            val dev = im.getInputDevice(id) ?: continue
            if (dev.isVirtual) continue
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O_MR1 && !dev.isEnabled) continue
            val sources = dev.sources
            val isGamepadOrJoystick =
                (sources and InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD ||
                    (sources and InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK ||
                    (sources and InputDevice.SOURCE_DPAD) == InputDevice.SOURCE_DPAD
            if (isGamepadOrJoystick) return true

            val isHardwareKeyboard =
                (sources and InputDevice.SOURCE_KEYBOARD) == InputDevice.SOURCE_KEYBOARD &&
                    dev.keyboardType == InputDevice.KEYBOARD_TYPE_ALPHABETIC
            if (isHardwareKeyboard) return true
        }
        return false
    }

    private fun refreshExternalInputState() {
        runOnUiThread {
            externalInputConnected = hasHardwareKeyboardOrJoystick()
            if (!externalInputConnected) {
                externalInputObserved = false
            }
            applyOverlayAppearance()
        }
    }

    private fun applyOverlayAppearance() {
        val overlay = touchOverlay ?: return
        val editing = overlay.isEditMode()
        val visible = editing || (
            hasTouchscreen() &&
                !physicalControllerConnected &&
                !externalInputConnected &&
                !externalInputObserved
            )
        val visibility = if (visible) View.VISIBLE else View.GONE
        if (visibility != View.VISIBLE) {
            overlay.releaseAllInputs()
        }
        overlay.visibility = visibility
        overlay.setAppearance(touchOpacity, touchScale, touchHaptics)
    }
}
