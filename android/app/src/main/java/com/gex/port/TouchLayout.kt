package com.gex.port

import android.content.Context
import org.json.JSONArray
import org.json.JSONObject
import java.util.UUID

enum class TouchControlType(
    val key: String,
    val displayName: String,
    val shortLabel: String,
    val baseDiameterDp: Float,
    val buttonId: Int,
    val isDirectional: Boolean = false,
) {
    DPAD("dpad", "D-Pad", "", 148f, buttonId = 0, isDirectional = true),
    STICK("stick", "Analog Stick", "", 148f, buttonId = 0, isDirectional = true),
    JUMP("jump", "Jump (A)", "JUMP", 64f, buttonId = 1),
    WHIP("whip", "Whip (X)", "WHIP", 64f, buttonId = 2),
    LASH("lash", "Lash (B)", "LASH", 64f, buttonId = 3),
    RUN("run", "Run (Y)", "RUN", 64f, buttonId = 4),
    PAUSE("pause", "Pause", "", 48f, buttonId = 5);

    companion object {
        fun fromKey(key: String): TouchControlType? = entries.firstOrNull { it.key == key }
    }
}

data class TouchControlItem(
    val id: String,
    val type: TouchControlType,
    var normX: Float,
    var normY: Float,
    var scale: Float = 1.0f,
) {
    fun copyItem(): TouchControlItem = TouchControlItem(id, type, normX, normY, scale)
}

object TouchLayoutStore {
    private const val PREFS_NAME = "gex_touch_layout"
    private const val KEY_LAYOUT = "layout_v1"

    const val MIN_SCALE = 0.5f
    const val MAX_SCALE = 2.0f
    const val MIN_NORM_X = 0.03f
    const val MAX_NORM_X = 0.97f
    const val MIN_NORM_Y = 0.05f
    const val MAX_NORM_Y = 0.95f

    fun defaultLayout(dpadStyle: Int): MutableList<TouchControlItem> {
        val moveType = if (dpadStyle == 1) TouchControlType.STICK else TouchControlType.DPAD
        return mutableListOf(
            TouchControlItem("move", moveType, 0.14f, 0.72f, 1.0f),
            TouchControlItem("pause", TouchControlType.PAUSE, 0.07f, 0.14f, 1.0f),
            TouchControlItem("jump", TouchControlType.JUMP, 0.86f, 0.84f, 1.0f),
            TouchControlItem("whip", TouchControlType.WHIP, 0.78f, 0.69f, 1.0f),
            TouchControlItem("lash", TouchControlType.LASH, 0.94f, 0.69f, 1.0f),
            TouchControlItem("run", TouchControlType.RUN, 0.86f, 0.54f, 1.0f),
        )
    }

    fun newItem(type: TouchControlType): TouchControlItem {
        val id = "${type.key}_${UUID.randomUUID().toString().take(8)}"
        return TouchControlItem(id, type, 0.5f, 0.5f, 1.0f)
    }

    fun hasSavedLayout(context: Context): Boolean {
        val prefs = context.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)
        return prefs.contains(KEY_LAYOUT)
    }

    fun load(context: Context, dpadStyle: Int): MutableList<TouchControlItem> {
        val prefs = context.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)
        val raw = prefs.getString(KEY_LAYOUT, null) ?: return defaultLayout(dpadStyle)
        return try {
            val arr = JSONArray(raw)
            val result = mutableListOf<TouchControlItem>()
            for (i in 0 until arr.length()) {
                val obj = arr.optJSONObject(i) ?: continue
                val typeKey = obj.optString("type", "")
                val type = TouchControlType.fromKey(typeKey) ?: continue
                val id = obj.optString("id", "").ifEmpty { "${type.key}_$i" }
                val x = obj.optDouble("x", 0.5).toFloat().coerceIn(MIN_NORM_X, MAX_NORM_X)
                val y = obj.optDouble("y", 0.5).toFloat().coerceIn(MIN_NORM_Y, MAX_NORM_Y)
                val scale = obj.optDouble("scale", 1.0).toFloat().coerceIn(MIN_SCALE, MAX_SCALE)
                result.add(TouchControlItem(id, type, x, y, scale))
            }
            if (result.isEmpty()) defaultLayout(dpadStyle) else result
        } catch (_: Exception) {
            defaultLayout(dpadStyle)
        }
    }

    fun save(context: Context, items: List<TouchControlItem>) {
        val arr = JSONArray()
        for (item in items) {
            val obj = JSONObject().apply {
                put("id", item.id)
                put("type", item.type.key)
                put("x", item.normX.coerceIn(MIN_NORM_X, MAX_NORM_X).toDouble())
                put("y", item.normY.coerceIn(MIN_NORM_Y, MAX_NORM_Y).toDouble())
                put("scale", item.scale.coerceIn(MIN_SCALE, MAX_SCALE).toDouble())
            }
            arr.put(obj)
        }
        val prefs = context.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)
        prefs.edit().putString(KEY_LAYOUT, arr.toString()).apply()
    }

    fun applyDpadStyle(items: MutableList<TouchControlItem>, dpadStyle: Int): Boolean {
        val target = if (dpadStyle == 1) TouchControlType.STICK else TouchControlType.DPAD
        val opposite = if (dpadStyle == 1) TouchControlType.DPAD else TouchControlType.STICK
        var changed = false
        for (i in items.indices) {
            val item = items[i]
            if (item.type == opposite) {
                items[i] = item.copy(type = target)
                changed = true
            }
        }
        return changed
    }
}
