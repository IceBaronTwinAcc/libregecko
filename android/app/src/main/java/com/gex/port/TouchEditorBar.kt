package com.gex.port

import android.app.AlertDialog
import android.content.Context
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.util.TypedValue
import android.view.Gravity
import android.view.View
import android.widget.LinearLayout
import android.widget.RelativeLayout
import android.widget.TextView
import kotlin.math.roundToInt

class TouchEditorBar(
    private val context: Context,
    private val callbacks: Callbacks,
) {
    interface Callbacks {
        fun onAddRequested(type: TouchControlType)
        fun onRemoveSelected()
        fun onScaleDelta(delta: Float)
        fun onResetDefaults()
        fun onSave()
        fun onCancel()
        fun currentItems(): List<TouchControlItem>
    }

    val view: LinearLayout = LinearLayout(context).apply {
        orientation = LinearLayout.HORIZONTAL
        gravity = Gravity.CENTER_VERTICAL
        val padH = dp(8)
        val padV = dp(6)
        setPadding(padH, padV, padH, padV)
        background = GradientDrawable().apply {
            setColor(Color.argb(232, 20, 28, 22))
            cornerRadius = dp(14).toFloat()
            setStroke(dp(1), Color.argb(200, 120, 210, 130))
        }
        elevation = dp(8).toFloat()
    }

    private val scaleMinusBtn: TextView
    private val scaleLabel: TextView
    private val scalePlusBtn: TextView
    private val removeBtn: TextView
    private var dockedAtBottom = false

    init {
        val addBtn = makeChip("+ Add", Color.rgb(52, 120, 62)) { showAddDialog() }
        removeBtn = makeChip("Remove", Color.rgb(145, 52, 52)) { callbacks.onRemoveSelected() }
        scaleMinusBtn = makeChip("-", Color.rgb(48, 62, 52)) { callbacks.onScaleDelta(-0.1f) }
        scaleLabel = TextView(context).apply {
            setTextColor(Color.WHITE)
            setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f)
            typeface = Typeface.create(Typeface.DEFAULT, Typeface.BOLD)
            gravity = Gravity.CENTER
            minWidth = dp(42)
            text = "--"
        }
        scalePlusBtn = makeChip("+", Color.rgb(48, 62, 52)) { callbacks.onScaleDelta(0.1f) }
        val resetBtn = makeChip("Reset", Color.rgb(66, 72, 66)) { callbacks.onResetDefaults() }
        val cancelBtn = makeChip("Cancel", Color.rgb(75, 60, 60)) { callbacks.onCancel() }
        val saveBtn = makeChip("Save", Color.rgb(54, 150, 68)) { callbacks.onSave() }

        view.addView(addBtn)
        view.addView(makeGap())
        view.addView(removeBtn)
        view.addView(makeDivider())
        view.addView(scaleMinusBtn)
        view.addView(scaleLabel)
        view.addView(scalePlusBtn)
        view.addView(makeDivider())
        view.addView(resetBtn)
        view.addView(makeGap())
        view.addView(cancelBtn)
        view.addView(makeGap())
        view.addView(saveBtn)

        updateSelection(null)
    }

    fun layoutParams(atBottom: Boolean = false): RelativeLayout.LayoutParams {
        dockedAtBottom = atBottom
        return RelativeLayout.LayoutParams(
            RelativeLayout.LayoutParams.WRAP_CONTENT,
            RelativeLayout.LayoutParams.WRAP_CONTENT,
        ).apply {
            addRule(RelativeLayout.CENTER_HORIZONTAL)
            if (atBottom) {
                addRule(RelativeLayout.ALIGN_PARENT_BOTTOM)
                bottomMargin = dp(10)
            } else {
                addRule(RelativeLayout.ALIGN_PARENT_TOP)
                topMargin = dp(10)
            }
        }
    }

    fun setDockedAtBottom(atBottom: Boolean) {
        if (dockedAtBottom == atBottom) return
        view.layoutParams = layoutParams(atBottom)
    }

    fun updateSelection(selected: TouchControlItem?) {
        val enabled = selected != null
        removeBtn.isEnabled = enabled
        removeBtn.alpha = if (enabled) 1.0f else 0.4f
        scaleMinusBtn.isEnabled = enabled
        scaleMinusBtn.alpha = if (enabled) 1.0f else 0.4f
        scalePlusBtn.isEnabled = enabled
        scalePlusBtn.alpha = if (enabled) 1.0f else 0.4f
        scaleLabel.text = if (selected != null) "${(selected.scale * 100f).roundToInt()}%" else "--"
    }

    private fun showAddDialog() {
        val presentTypes = callbacks.currentItems().map { it.type }.toSet()
        val types = TouchControlType.entries
        val labels = types.map { type ->
            if (presentTypes.contains(type)) "${type.displayName} (added)" else type.displayName
        }.toTypedArray()

        AlertDialog.Builder(context)
            .setTitle("Add Touch Input")
            .setItems(labels) { _, which ->
                callbacks.onAddRequested(types[which])
            }
            .setNegativeButton("Cancel", null)
            .show()
    }

    private fun makeChip(label: String, bgColor: Int, onClick: () -> Unit): TextView {
        return TextView(context).apply {
            text = label
            setTextColor(Color.WHITE)
            setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f)
            typeface = Typeface.create(Typeface.DEFAULT, Typeface.BOLD)
            gravity = Gravity.CENTER
            val padH = dp(10)
            val padV = dp(6)
            setPadding(padH, padV, padH, padV)
            background = GradientDrawable().apply {
                setColor(bgColor)
                cornerRadius = dp(8).toFloat()
            }
            setOnClickListener { onClick() }
        }
    }

    private fun makeGap(): View = View(context).apply {
        layoutParams = LinearLayout.LayoutParams(dp(5), 1)
    }

    private fun makeDivider(): View = View(context).apply {
        layoutParams = LinearLayout.LayoutParams(dp(1), dp(20)).apply {
            leftMargin = dp(7)
            rightMargin = dp(7)
        }
        setBackgroundColor(Color.argb(90, 255, 255, 255))
    }

    private fun dp(value: Int): Int =
        TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, value.toFloat(), context.resources.displayMetrics).toInt()
}
