package com.gex.port

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.DashPathEffect
import android.graphics.Paint
import android.graphics.Path
import android.graphics.RectF
import android.graphics.Typeface
import android.os.Build
import android.util.TypedValue
import android.view.HapticFeedbackConstants
import android.view.MotionEvent
import android.view.View
import kotlin.math.abs
import kotlin.math.hypot
import kotlin.math.max
import kotlin.math.min

class TouchControlsOverlayView(context: Context) : View(context) {

    interface InputListener {
        fun onDirectionChanged(xAxis: Float, yAxis: Float)
        fun onButtonChanged(buttonId: Int, pressed: Boolean)
    }

    interface EditListener {
        fun onSelectionChanged(selected: TouchControlItem?)
        fun onDragNearTopChanged(nearTop: Boolean)
    }

    var inputListener: InputListener? = null
    var editListener: EditListener? = null

    private var items: MutableList<TouchControlItem> = mutableListOf()
    private var globalScalePercent: Int = 100
    private var hapticsMode: Int = 1 // 0 = off, 1 = press, 2 = press & release
    private var editMode: Boolean = false
    private var selectedId: String? = null

    // Gameplay multi-touch state
    private data class DirPointerState(val itemId: String, var xAxis: Float, var yAxis: Float)

    private val dirPointers = HashMap<Int, DirPointerState>()
    private val buttonPointers = HashMap<Int, MutableSet<String>>()
    private val pressedItemIds = HashSet<String>()
    private val activeButtonIds = HashSet<Int>()
    private var lastDirX = 0f
    private var lastDirY = 0f

    // Edit mode drag & pinch state
    private var dragPointerId = MotionEvent.INVALID_POINTER_ID
    private var dragOffsetX = 0f
    private var dragOffsetY = 0f
    private var pinchPointerA = MotionEvent.INVALID_POINTER_ID
    private var pinchPointerB = MotionEvent.INVALID_POINTER_ID
    private var pinchStartDist = 0f
    private var pinchStartScale = 1.0f
    private var lastNearTop = false

    private val density = resources.displayMetrics.density
    private val tempRect = RectF()
    private val tempPath = Path()

    // Paints
    private val scrimPaint = Paint().apply {
        color = Color.argb(95, 0, 0, 0)
        style = Paint.Style.FILL
    }
    private val gridPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.argb(48, 255, 255, 255)
        strokeWidth = dp(1f)
        style = Paint.Style.STROKE
    }
    private val bgFillPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.argb(110, 16, 24, 18)
        style = Paint.Style.FILL
    }
    private val bgStrokePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.argb(120, 90, 130, 95)
        style = Paint.Style.STROKE
        strokeWidth = dp(1.5f)
    }
    private val normalFillPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.argb(190, 42, 54, 46)
        style = Paint.Style.FILL
    }
    private val pressedFillPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.argb(235, 96, 200, 96)
        style = Paint.Style.FILL
    }
    private val normalStrokePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.argb(190, 140, 180, 145)
        style = Paint.Style.STROKE
        strokeWidth = dp(1.5f)
    }
    private val pressedStrokePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.argb(220, 180, 250, 175)
        style = Paint.Style.STROKE
        strokeWidth = dp(2f)
    }
    private val iconFillPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.WHITE
        style = Paint.Style.FILL
    }
    private val labelPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.WHITE
        textAlign = Paint.Align.CENTER
        typeface = Typeface.create(Typeface.DEFAULT, Typeface.BOLD)
    }
    private val selectRingPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.rgb(120, 245, 140)
        style = Paint.Style.STROKE
        strokeWidth = dp(2.5f)
        pathEffect = DashPathEffect(floatArrayOf(dp(8f), dp(5f)), 0f)
    }
    private val editBadgeBgPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.argb(210, 20, 32, 24)
        style = Paint.Style.FILL
    }
    private val editBadgeTextPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.rgb(170, 255, 180)
        textAlign = Paint.Align.CENTER
        textSize = sp(11f)
        typeface = Typeface.create(Typeface.DEFAULT, Typeface.BOLD)
    }

    init {
        isFocusable = false
        isFocusableInTouchMode = false
        isHapticFeedbackEnabled = true
    }

    fun setLayoutItems(newItems: List<TouchControlItem>) {
        releaseAllInputs()
        items = newItems.map { it.copyItem() }.toMutableList()
        if (selectedId != null && items.none { it.id == selectedId }) {
            selectControl(null)
        }
        invalidate()
    }

    fun getLayoutItems(): List<TouchControlItem> = items.map { it.copyItem() }

    fun setAppearance(opacityPercent: Int, scalePercent: Int, haptics: Int) {
        alpha = if (editMode) 1.0f else opacityPercent.coerceIn(10, 100) / 100f
        globalScalePercent = scalePercent.coerceIn(70, 130)
        hapticsMode = haptics
        invalidate()
    }

    fun setEditMode(enabled: Boolean, opacityPercent: Int) {
        if (editMode == enabled) return
        releaseAllInputs()
        editMode = enabled
        dragPointerId = MotionEvent.INVALID_POINTER_ID
        pinchPointerA = MotionEvent.INVALID_POINTER_ID
        pinchPointerB = MotionEvent.INVALID_POINTER_ID
        lastNearTop = false
        alpha = if (enabled) 1.0f else opacityPercent.coerceIn(10, 100) / 100f
        if (!enabled) {
            selectControl(null)
        } else {
            selectControl(items.firstOrNull()?.id)
        }
        invalidate()
    }

    fun isEditMode(): Boolean = editMode

    fun getSelectedItem(): TouchControlItem? = items.firstOrNull { it.id == selectedId }

    fun addControl(type: TouchControlType): TouchControlItem {
        val item = TouchLayoutStore.newItem(type)
        // Slightly offset if another control is already right at the center.
        var attempts = 0
        while (attempts < 8 && items.any { abs(it.normX - item.normX) < 0.04f && abs(it.normY - item.normY) < 0.04f }) {
            item.normX = (0.5f + ((attempts % 3) - 1) * 0.08f).coerceIn(TouchLayoutStore.MIN_NORM_X, TouchLayoutStore.MAX_NORM_X)
            item.normY = (0.5f + ((attempts / 3) - 1) * 0.10f).coerceIn(TouchLayoutStore.MIN_NORM_Y, TouchLayoutStore.MAX_NORM_Y)
            attempts++
        }
        items.add(item)
        selectControl(item.id)
        invalidate()
        return item
    }

    fun removeSelectedControl(): Boolean {
        val id = selectedId ?: return false
        val idx = items.indexOfFirst { it.id == id }
        if (idx < 0) return false
        items.removeAt(idx)
        selectControl(items.getOrNull(min(idx, items.lastIndex))?.id)
        invalidate()
        return true
    }

    fun adjustSelectedScale(delta: Float): TouchControlItem? {
        val item = getSelectedItem() ?: return null
        val rounded = kotlin.math.round((item.scale + delta) * 10f) / 10f
        item.scale = rounded.coerceIn(TouchLayoutStore.MIN_SCALE, TouchLayoutStore.MAX_SCALE)
        clampItemToBounds(item)
        editListener?.onSelectionChanged(item)
        invalidate()
        return item
    }

    fun releaseAllInputs() {
        val hadDir = (lastDirX != 0f || lastDirY != 0f)
        dirPointers.clear()
        buttonPointers.clear()
        pressedItemIds.clear()
        if (hadDir) {
            lastDirX = 0f
            lastDirY = 0f
            inputListener?.onDirectionChanged(0f, 0f)
        }
        if (activeButtonIds.isNotEmpty()) {
            val toRelease = activeButtonIds.toList()
            activeButtonIds.clear()
            for (btnId in toRelease) {
                inputListener?.onButtonChanged(btnId, false)
            }
        }
        invalidate()
    }

    private fun selectControl(id: String?) {
        selectedId = id
        editListener?.onSelectionChanged(getSelectedItem())
    }

    private fun dp(value: Float): Float = value * density

    private fun sp(value: Float): Float =
        TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_SP, value, resources.displayMetrics)

    private fun controlRadiusPx(item: TouchControlItem): Float {
        val diamDp = item.type.baseDiameterDp * (globalScalePercent / 100f) * item.scale
        return dp(diamDp) * 0.5f
    }

    private fun controlCenterX(item: TouchControlItem): Float = item.normX * width

    private fun controlCenterY(item: TouchControlItem): Float = item.normY * height

    private fun clampItemToBounds(item: TouchControlItem) {
        if (width <= 0 || height <= 0) {
            item.normX = item.normX.coerceIn(TouchLayoutStore.MIN_NORM_X, TouchLayoutStore.MAX_NORM_X)
            item.normY = item.normY.coerceIn(TouchLayoutStore.MIN_NORM_Y, TouchLayoutStore.MAX_NORM_Y)
            return
        }
        val r = controlRadiusPx(item)
        val pad = dp(4f)
        val minX = min(width * 0.5f, r + pad)
        val maxX = max(width * 0.5f, width - r - pad)
        val minY = min(height * 0.5f, r + pad)
        val maxY = max(height * 0.5f, height - r - pad)
        val cx = (item.normX * width).coerceIn(minX, maxX)
        val cy = (item.normY * height).coerceIn(minY, maxY)
        item.normX = (cx / width).coerceIn(TouchLayoutStore.MIN_NORM_X, TouchLayoutStore.MAX_NORM_X)
        item.normY = (cy / height).coerceIn(TouchLayoutStore.MIN_NORM_Y, TouchLayoutStore.MAX_NORM_Y)
    }

    private fun findTopmostControlAt(x: Float, y: Float, hitScale: Float): TouchControlItem? {
        // Iterate in reverse draw order so topmost wins.
        for (i in items.indices.reversed()) {
            val item = items[i]
            val r = controlRadiusPx(item) * hitScale
            val dx = x - controlCenterX(item)
            val dy = y - controlCenterY(item)
            if (dx * dx + dy * dy <= r * r) {
                return item
            }
        }
        return null
    }

    private fun performTouchHaptic(press: Boolean) {
        if (hapticsMode == 0) return
        if (press) {
            performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY)
        } else if (hapticsMode >= 2) {
            val code = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O_MR1) {
                HapticFeedbackConstants.VIRTUAL_KEY_RELEASE
            } else {
                HapticFeedbackConstants.CLOCK_TICK
            }
            performHapticFeedback(code)
        }
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        if (width <= 0 || height <= 0) return false
        return if (editMode) handleEditTouch(event) else handleGameplayTouch(event)
    }

    // --- Edit Mode Touch Handling ---

    private fun handleEditTouch(event: MotionEvent): Boolean {
        val action = event.actionMasked
        val idx = event.actionIndex
        val pointerId = event.getPointerId(idx)

        when (action) {
            MotionEvent.ACTION_DOWN -> {
                val x = event.getX(idx)
                val y = event.getY(idx)
                val hit = findTopmostControlAt(x, y, 1.15f)
                if (hit != null) {
                    // Bring selected item to front so overlapping controls are easy to edit.
                    items.remove(hit)
                    items.add(hit)
                    selectControl(hit.id)
                    dragPointerId = pointerId
                    dragOffsetX = x - controlCenterX(hit)
                    dragOffsetY = y - controlCenterY(hit)
                    updateNearTop(hit)
                } else {
                    dragPointerId = MotionEvent.INVALID_POINTER_ID
                    selectControl(null)
                    setNearTop(false)
                }
                invalidate()
            }

            MotionEvent.ACTION_POINTER_DOWN -> {
                val selected = getSelectedItem()
                if (selected != null && event.pointerCount >= 2 && pinchPointerB == MotionEvent.INVALID_POINTER_ID) {
                    pinchPointerA = event.getPointerId(0)
                    pinchPointerB = event.getPointerId(1)
                    dragPointerId = MotionEvent.INVALID_POINTER_ID
                    val dx = event.getX(0) - event.getX(1)
                    val dy = event.getY(0) - event.getY(1)
                    pinchStartDist = max(dp(24f), hypot(dx, dy))
                    pinchStartScale = selected.scale
                }
            }

            MotionEvent.ACTION_MOVE -> {
                if (pinchPointerA != MotionEvent.INVALID_POINTER_ID && pinchPointerB != MotionEvent.INVALID_POINTER_ID) {
                    val iA = event.findPointerIndex(pinchPointerA)
                    val iB = event.findPointerIndex(pinchPointerB)
                    val selected = getSelectedItem()
                    if (iA >= 0 && iB >= 0 && selected != null) {
                        val dx = event.getX(iA) - event.getX(iB)
                        val dy = event.getY(iA) - event.getY(iB)
                        val dist = hypot(dx, dy)
                        val ratio = dist / pinchStartDist
                        selected.scale = (pinchStartScale * ratio).coerceIn(
                            TouchLayoutStore.MIN_SCALE,
                            TouchLayoutStore.MAX_SCALE,
                        )
                        clampItemToBounds(selected)
                        editListener?.onSelectionChanged(selected)
                        invalidate()
                    }
                } else if (dragPointerId != MotionEvent.INVALID_POINTER_ID) {
                    val pIdx = event.findPointerIndex(dragPointerId)
                    val selected = getSelectedItem()
                    if (pIdx >= 0 && selected != null) {
                        val newCx = event.getX(pIdx) - dragOffsetX
                        val newCy = event.getY(pIdx) - dragOffsetY
                        selected.normX = newCx / width
                        selected.normY = newCy / height
                        clampItemToBounds(selected)
                        updateNearTop(selected)
                        invalidate()
                    }
                }
            }

            MotionEvent.ACTION_POINTER_UP -> {
                if (pointerId == pinchPointerA || pointerId == pinchPointerB) {
                    pinchPointerA = MotionEvent.INVALID_POINTER_ID
                    pinchPointerB = MotionEvent.INVALID_POINTER_ID
                }
                if (pointerId == dragPointerId) {
                    dragPointerId = MotionEvent.INVALID_POINTER_ID
                }
            }

            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                dragPointerId = MotionEvent.INVALID_POINTER_ID
                pinchPointerA = MotionEvent.INVALID_POINTER_ID
                pinchPointerB = MotionEvent.INVALID_POINTER_ID
                setNearTop(false)
            }
        }
        return true
    }

    private fun updateNearTop(item: TouchControlItem) {
        val topEdge = controlCenterY(item) - controlRadiusPx(item)
        setNearTop(topEdge < dp(80f))
    }

    private fun setNearTop(nearTop: Boolean) {
        if (lastNearTop != nearTop) {
            lastNearTop = nearTop
            editListener?.onDragNearTopChanged(nearTop)
        }
    }

    // --- Gameplay Multi-Touch Handling ---

    private fun handleGameplayTouch(event: MotionEvent): Boolean {
        val action = event.actionMasked
        val idx = event.actionIndex
        val pointerId = event.getPointerId(idx)

        when (action) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> {
                val x = event.getX(idx)
                val y = event.getY(idx)
                val hit = findTopmostControlAt(x, y, 1.15f)
                if (hit == null) {
                    return action != MotionEvent.ACTION_DOWN
                }
                if (hit.type.isDirectional) {
                    val (ax, ay) = computeDirectionAxes(hit, x, y)
                    dirPointers[pointerId] = DirPointerState(hit.id, ax, ay)
                    syncDirectionOutput()
                    if (ax != 0f || ay != 0f) {
                        performTouchHaptic(true)
                    }
                } else {
                    val hits = findActionButtonsAt(x, y)
                    buttonPointers[pointerId] = hits
                    syncButtonOutput()
                }
                invalidate()
                return true
            }

            MotionEvent.ACTION_MOVE -> {
                var dirty = false
                for (i in 0 until event.pointerCount) {
                    val pid = event.getPointerId(i)
                    val x = event.getX(i)
                    val y = event.getY(i)
                    val dirState = dirPointers[pid]
                    if (dirState != null) {
                        val item = items.firstOrNull { it.id == dirState.itemId }
                        if (item != null) {
                            val (ax, ay) = computeDirectionAxes(item, x, y)
                            if (ax != dirState.xAxis || ay != dirState.yAxis) {
                                dirState.xAxis = ax
                                dirState.yAxis = ay
                                dirty = true
                            }
                        }
                    } else if (buttonPointers.containsKey(pid)) {
                        val hits = findActionButtonsAt(x, y)
                        if (hits != buttonPointers[pid]) {
                            buttonPointers[pid] = hits
                            dirty = true
                        }
                    }
                }
                if (dirty) {
                    syncDirectionOutput()
                    syncButtonOutput()
                    invalidate()
                }
                return true
            }

            MotionEvent.ACTION_UP, MotionEvent.ACTION_POINTER_UP -> {
                val removedDir = dirPointers.remove(pointerId)
                val removedBtn = buttonPointers.remove(pointerId)
                if (removedDir != null) {
                    syncDirectionOutput()
                    performTouchHaptic(false)
                }
                if (removedBtn != null) {
                    syncButtonOutput()
                }
                invalidate()
                return true
            }

            MotionEvent.ACTION_CANCEL -> {
                releaseAllInputs()
                return true
            }
        }
        return false
    }

    private fun computeDirectionAxes(item: TouchControlItem, touchX: Float, touchY: Float): Pair<Float, Float> {
        val r = max(1f, controlRadiusPx(item))
        val dx = touchX - controlCenterX(item)
        val dy = touchY - controlCenterY(item)
        val dist = hypot(dx, dy)
        val deadzone = r * 0.16f
        if (dist < deadzone) return 0f to 0f

        return if (item.type == TouchControlType.STICK) {
            val nx = (dx / r).coerceIn(-1f, 1f)
            val ny = (dy / r).coerceIn(-1f, 1f)
            val mag = hypot(nx, ny)
            if (mag > 1f) (nx / mag) to (ny / mag) else nx to ny
        } else {
            // 8-way D-Pad with generous diagonal sectors.
            val nx = dx / dist
            val ny = dy / dist
            val ax = when {
                nx < -0.38f -> -1f
                nx > 0.38f -> 1f
                else -> 0f
            }
            val ay = when {
                ny < -0.38f -> -1f
                ny > 0.38f -> 1f
                else -> 0f
            }
            ax to ay
        }
    }

    private fun findActionButtonsAt(x: Float, y: Float): MutableSet<String> {
        val hits = HashSet<String>()
        for (item in items) {
            if (item.type.isDirectional) continue
            val r = controlRadiusPx(item) * 1.15f
            val dx = x - controlCenterX(item)
            val dy = y - controlCenterY(item)
            if (dx * dx + dy * dy <= r * r) {
                hits.add(item.id)
            }
        }
        return hits
    }

    private fun syncDirectionOutput() {
        var x = 0f
        var y = 0f
        for (state in dirPointers.values) {
            x += state.xAxis
            y += state.yAxis
        }
        x = x.coerceIn(-1f, 1f)
        y = y.coerceIn(-1f, 1f)
        if (x != lastDirX || y != lastDirY) {
            lastDirX = x
            lastDirY = y
            inputListener?.onDirectionChanged(x, y)
        }
    }

    private fun syncButtonOutput() {
        val newPressedItems = HashSet<String>()
        for (set in buttonPointers.values) {
            newPressedItems.addAll(set)
        }

        val newActiveButtons = HashSet<Int>()
        for (itemId in newPressedItems) {
            val item = items.firstOrNull { it.id == itemId } ?: continue
            if (item.type.buttonId > 0) {
                newActiveButtons.add(item.type.buttonId)
            }
        }

        // Release buttons no longer held.
        val released = activeButtonIds.filter { !newActiveButtons.contains(it) }
        for (btnId in released) {
            activeButtonIds.remove(btnId)
            inputListener?.onButtonChanged(btnId, false)
            performTouchHaptic(false)
        }

        // Press newly active buttons.
        val pressed = newActiveButtons.filter { !activeButtonIds.contains(it) }
        for (btnId in pressed) {
            activeButtonIds.add(btnId)
            inputListener?.onButtonChanged(btnId, true)
            performTouchHaptic(true)
        }

        pressedItemIds.clear()
        pressedItemIds.addAll(newPressedItems)
    }

    // --- Rendering ---

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        if (width <= 0 || height <= 0) return

        if (editMode) {
            drawEditBackdrop(canvas)
        }

        for (item in items) {
            val cx = controlCenterX(item)
            val cy = controlCenterY(item)
            val r = controlRadiusPx(item)
            when (item.type) {
                TouchControlType.DPAD -> drawDpad(canvas, item, cx, cy, r)
                TouchControlType.STICK -> drawStick(canvas, item, cx, cy, r)
                TouchControlType.PAUSE -> drawPauseButton(canvas, item, cx, cy, r)
                else -> drawActionButton(canvas, item, cx, cy, r)
            }
            if (editMode && item.id == selectedId) {
                drawSelectionHighlight(canvas, item, cx, cy, r)
            }
        }
    }

    private fun drawEditBackdrop(canvas: Canvas) {
        canvas.drawRect(0f, 0f, width.toFloat(), height.toFloat(), scrimPaint)
        val step = dp(28f)
        var x = step
        while (x < width) {
            canvas.drawLine(x, 0f, x, height.toFloat(), gridPaint)
            x += step
        }
        var y = step
        while (y < height) {
            canvas.drawLine(0f, y, width.toFloat(), y, gridPaint)
            y += step
        }
    }

    private fun activeDirForItem(item: TouchControlItem): Pair<Float, Float> {
        for (state in dirPointers.values) {
            if (state.itemId == item.id) return state.xAxis to state.yAxis
        }
        return 0f to 0f
    }

    private fun drawDpad(canvas: Canvas, item: TouchControlItem, cx: Float, cy: Float, r: Float) {
        canvas.drawCircle(cx, cy, r, bgFillPaint)
        canvas.drawCircle(cx, cy, r, bgStrokePaint)

        val (ax, ay) = activeDirForItem(item)
        val armLen = r * 0.84f
        val armHalfW = r * 0.28f
        val corner = r * 0.14f

        // Base cross shape
        tempRect.set(cx - armHalfW, cy - armLen, cx + armHalfW, cy + armLen)
        canvas.drawRoundRect(tempRect, corner, corner, normalFillPaint)
        tempRect.set(cx - armLen, cy - armHalfW, cx + armLen, cy + armHalfW)
        canvas.drawRoundRect(tempRect, corner, corner, normalFillPaint)

        // Highlight pressed arms
        if (ay < -0.2f) {
            tempRect.set(cx - armHalfW, cy - armLen, cx + armHalfW, cy - armHalfW * 0.3f)
            canvas.drawRoundRect(tempRect, corner, corner, pressedFillPaint)
        }
        if (ay > 0.2f) {
            tempRect.set(cx - armHalfW, cy + armHalfW * 0.3f, cx + armHalfW, cy + armLen)
            canvas.drawRoundRect(tempRect, corner, corner, pressedFillPaint)
        }
        if (ax < -0.2f) {
            tempRect.set(cx - armLen, cy - armHalfW, cx - armHalfW * 0.3f, cy + armHalfW)
            canvas.drawRoundRect(tempRect, corner, corner, pressedFillPaint)
        }
        if (ax > 0.2f) {
            tempRect.set(cx + armHalfW * 0.3f, cy - armHalfW, cx + armLen, cy + armHalfW)
            canvas.drawRoundRect(tempRect, corner, corner, pressedFillPaint)
        }

        // Cross outline
        tempRect.set(cx - armHalfW, cy - armLen, cx + armHalfW, cy + armLen)
        canvas.drawRoundRect(tempRect, corner, corner, normalStrokePaint)
        tempRect.set(cx - armLen, cy - armHalfW, cx + armLen, cy + armHalfW)
        canvas.drawRoundRect(tempRect, corner, corner, normalStrokePaint)

        // Directional triangles
        val triDist = r * 0.56f
        val triSize = r * 0.12f
        drawTriangle(canvas, cx, cy - triDist, triSize, 0f, -1f)
        drawTriangle(canvas, cx, cy + triDist, triSize, 0f, 1f)
        drawTriangle(canvas, cx - triDist, cy, triSize, -1f, 0f)
        drawTriangle(canvas, cx + triDist, cy, triSize, 1f, 0f)
    }

    private fun drawTriangle(canvas: Canvas, x: Float, y: Float, size: Float, dx: Float, dy: Float) {
        val px = -dy
        val py = dx
        tempPath.reset()
        tempPath.moveTo(x + dx * size, y + dy * size)
        tempPath.lineTo(x - dx * size * 0.6f + px * size * 0.85f, y - dy * size * 0.6f + py * size * 0.85f)
        tempPath.lineTo(x - dx * size * 0.6f - px * size * 0.85f, y - dy * size * 0.6f - py * size * 0.85f)
        tempPath.close()
        canvas.drawPath(tempPath, iconFillPaint)
    }

    private fun drawStick(canvas: Canvas, item: TouchControlItem, cx: Float, cy: Float, r: Float) {
        canvas.drawCircle(cx, cy, r, bgFillPaint)
        canvas.drawCircle(cx, cy, r, bgStrokePaint)

        val (ax, ay) = activeDirForItem(item)
        val active = (ax != 0f || ay != 0f)
        val knobR = r * 0.42f
        val maxTravel = r - knobR - dp(3f)
        val kx = cx + ax * maxTravel
        val ky = cy + ay * maxTravel

        canvas.drawCircle(kx, ky, knobR, if (active) pressedFillPaint else normalFillPaint)
        canvas.drawCircle(kx, ky, knobR, if (active) pressedStrokePaint else normalStrokePaint)
    }

    private fun drawActionButton(canvas: Canvas, item: TouchControlItem, cx: Float, cy: Float, r: Float) {
        val pressed = pressedItemIds.contains(item.id)
        canvas.drawCircle(cx, cy, r, if (pressed) pressedFillPaint else normalFillPaint)
        canvas.drawCircle(cx, cy, r, if (pressed) pressedStrokePaint else normalStrokePaint)

        val label = item.type.shortLabel
        if (label.isNotEmpty()) {
            labelPaint.textSize = (r * 0.46f).coerceIn(dp(9f), dp(22f))
            val textY = cy - (labelPaint.descent() + labelPaint.ascent()) * 0.5f
            canvas.drawText(label, cx, textY, labelPaint)
        }
    }

    private fun drawPauseButton(canvas: Canvas, item: TouchControlItem, cx: Float, cy: Float, r: Float) {
        val pressed = pressedItemIds.contains(item.id)
        canvas.drawCircle(cx, cy, r, if (pressed) pressedFillPaint else normalFillPaint)
        canvas.drawCircle(cx, cy, r, if (pressed) pressedStrokePaint else normalStrokePaint)

        val barW = r * 0.22f
        val barH = r * 0.72f
        val gap = r * 0.14f
        val corner = barW * 0.35f
        tempRect.set(cx - gap - barW, cy - barH * 0.5f, cx - gap, cy + barH * 0.5f)
        canvas.drawRoundRect(tempRect, corner, corner, iconFillPaint)
        tempRect.set(cx + gap, cy - barH * 0.5f, cx + gap + barW, cy + barH * 0.5f)
        canvas.drawRoundRect(tempRect, corner, corner, iconFillPaint)
    }

    private fun drawSelectionHighlight(canvas: Canvas, item: TouchControlItem, cx: Float, cy: Float, r: Float) {
        val ringR = r + dp(5f)
        canvas.drawCircle(cx, cy, ringR, selectRingPaint)

        val pct = kotlin.math.round(item.scale * 100f).toInt()
        val text = "${item.type.displayName}  $pct%"
        val textW = editBadgeTextPaint.measureText(text)
        val padH = dp(8f)
        val padV = dp(4f)
        val badgeH = (editBadgeTextPaint.descent() - editBadgeTextPaint.ascent()) + padV * 2f
        val badgeW = textW + padH * 2f

        val preferAbove = cy - ringR - badgeH - dp(6f) >= dp(4f)
        val badgeCenterY = if (preferAbove) cy - ringR - badgeH * 0.5f - dp(4f) else cy + ringR + badgeH * 0.5f + dp(4f)
        val badgeCenterX = cx.coerceIn(badgeW * 0.5f + dp(4f), width - badgeW * 0.5f - dp(4f))

        tempRect.set(
            badgeCenterX - badgeW * 0.5f,
            badgeCenterY - badgeH * 0.5f,
            badgeCenterX + badgeW * 0.5f,
            badgeCenterY + badgeH * 0.5f,
        )
        canvas.drawRoundRect(tempRect, dp(6f), dp(6f), editBadgeBgPaint)
        canvas.drawRoundRect(tempRect, dp(6f), dp(6f), normalStrokePaint)

        val textY = badgeCenterY - (editBadgeTextPaint.descent() + editBadgeTextPaint.ascent()) * 0.5f
        canvas.drawText(text, badgeCenterX, textY, editBadgeTextPaint)
    }
}
