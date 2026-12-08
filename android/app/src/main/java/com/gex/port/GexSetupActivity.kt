package com.gex.port

import android.content.Intent
import android.content.pm.ActivityInfo
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.view.View
import android.widget.Button
import android.widget.ProgressBar
import android.widget.TextView
import androidx.activity.result.contract.ActivityResultContracts
import androidx.appcompat.app.AlertDialog
import androidx.appcompat.app.AppCompatActivity
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import androidx.documentfile.provider.DocumentFile
import androidx.lifecycle.lifecycleScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import java.io.File
import java.io.FileOutputStream

class GexSetupActivity : AppCompatActivity() {

    private lateinit var pickButton: Button
    private lateinit var progressBar: ProgressBar
    private lateinit var statusText: TextView

    private var launchedPickerOnce = false

    private val openTreeLauncher =
        registerForActivityResult(ActivityResultContracts.OpenDocumentTree()) { uri: Uri? ->
            if (uri != null) {
                startAssetCopy(uri)
            } else {
                pickButton.isEnabled = true
            }
        }

    override fun onCreate(savedInstanceState: Bundle?) {
        requestedOrientation = ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE
        super.onCreate(savedInstanceState)

        if (areAssetsReady()) {
            launchGame()
            return
        }

        setContentView(R.layout.activity_setup)
        hideSystemBars()

        pickButton = findViewById(R.id.pick_folder_button)
        progressBar = findViewById(R.id.copy_progress)
        statusText = findViewById(R.id.status_text)

        pickButton.setOnClickListener {
            showPromptAndPick()
        }

        if (!launchedPickerOnce) {
            launchedPickerOnce = true
            showPromptAndPick()
        }
    }

    private fun showPromptAndPick() {
        pickButton.isEnabled = false
        AlertDialog.Builder(this)
            .setTitle(R.string.app_name)
            .setMessage(R.string.setup_prompt_message)
            .setCancelable(true)
            .setPositiveButton(android.R.string.ok) { _, _ ->
                openTreeLauncher.launch(null)
            }
            .setNegativeButton(android.R.string.cancel) { _, _ ->
                pickButton.isEnabled = true
            }
            .setOnCancelListener {
                pickButton.isEnabled = true
            }
            .show()
    }

    private fun hideSystemBars() {
        WindowCompat.setDecorFitsSystemWindows(window, false)
        val controller = WindowInsetsControllerCompat(window, window.decorView)
        controller.hide(WindowInsetsCompat.Type.systemBars())
        controller.systemBarsBehavior =
            WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
    }

    private fun assetRootDir(): File = File(filesDir, "Gex")

    private fun areAssetsReady(): Boolean {
        val dir = assetRootDir()
        if (!dir.isDirectory) return false
        if (!File(dir, ".copy_complete").isFile) return false
        val children = dir.listFiles() ?: return false
        if (children.none { it.isFile && it.name.equals("GEX.exe", ignoreCase = true) }) return false
        val sfxDir = children.firstOrNull { it.isDirectory && it.name.equals("SFX", ignoreCase = true) }
            ?: return false
        if (sfxDir.listFiles()?.none { it.isFile && it.name.equals("GEX.SFX", ignoreCase = true) } != false)
            return false
        val idlDir = children.firstOrNull { it.isDirectory && it.name.equals("IDL", ignoreCase = true) }
            ?: return false
        if (idlDir.listFiles()?.none { it.isFile && it.name.equals("GEX000.IDL", ignoreCase = true) } != false)
            return false
        return children.any { it.isDirectory && it.name.equals("LEV", ignoreCase = true) }
    }

    private fun launchGame() {
        val intent = Intent(this, GexActivity::class.java).apply {
            addFlags(Intent.FLAG_ACTIVITY_NO_ANIMATION)
        }
        startActivity(intent)
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE) {
            overrideActivityTransition(OVERRIDE_TRANSITION_OPEN, 0, 0)
            overrideActivityTransition(OVERRIDE_TRANSITION_CLOSE, 0, 0)
        } else {
            @Suppress("DEPRECATION")
            overridePendingTransition(0, 0)
        }
        finish()
    }

    private fun hasRequiredAssets(dir: DocumentFile): Boolean {
        val children = dir.listFiles()
        val hasExe = children.any { it.isFile && it.name.equals("GEX.exe", ignoreCase = true) }
        if (!hasExe) return false
        val sfxDir = children.firstOrNull { it.isDirectory && it.name.equals("SFX", ignoreCase = true) }
            ?: return false
        if (sfxDir.listFiles().none { it.isFile && it.name.equals("GEX.SFX", ignoreCase = true) })
            return false
        val idlDir = children.firstOrNull { it.isDirectory && it.name.equals("IDL", ignoreCase = true) }
            ?: return false
        if (idlDir.listFiles().none { it.isFile && it.name.equals("GEX000.IDL", ignoreCase = true) })
            return false
        return children.any { it.isDirectory && it.name.equals("LEV", ignoreCase = true) }
    }

    private fun findAssetSourceRoot(picked: DocumentFile): DocumentFile? {
        if (hasRequiredAssets(picked)) return picked

        val gexSubdir = picked.listFiles().firstOrNull {
            it.isDirectory && it.name.equals("Gex", ignoreCase = true)
        }
        if (gexSubdir != null && hasRequiredAssets(gexSubdir)) return gexSubdir
        return null
    }

    private data class CopyEntry(val source: DocumentFile, val relativePath: String)

    private fun collectEntries(dir: DocumentFile, prefix: String, out: MutableList<CopyEntry>) {
        for (child in dir.listFiles()) {
            val name = child.name ?: continue
            val rel = if (prefix.isEmpty()) name else "$prefix/$name"
            if (child.isDirectory) {
                collectEntries(child, rel, out)
            } else if (child.isFile) {
                out.add(CopyEntry(child, rel))
            }
        }
    }

    private fun startAssetCopy(treeUri: Uri) {
        pickButton.isEnabled = false
        progressBar.visibility = View.VISIBLE
        progressBar.isIndeterminate = true
        statusText.visibility = View.VISIBLE
        statusText.text = getString(R.string.setup_scanning)

        lifecycleScope.launch {
            var invalidSelection = false
            val error = withContext(Dispatchers.IO) {
                try {
                    val picked = DocumentFile.fromTreeUri(this@GexSetupActivity, treeUri)
                    val sourceRoot = picked?.let { findAssetSourceRoot(it) }
                    if (sourceRoot == null) {
                        invalidSelection = true
                        return@withContext null
                    }

                    val entries = ArrayList<CopyEntry>(256)
                    collectEntries(sourceRoot, "", entries)
                    if (entries.isEmpty()) {
                        invalidSelection = true
                        return@withContext null
                    }

                    val destRoot = assetRootDir()
                    if (destRoot.exists()) {
                        destRoot.deleteRecursively()
                    }
                    destRoot.mkdirs()

                    withContext(Dispatchers.Main) {
                        progressBar.isIndeterminate = false
                        progressBar.max = entries.size
                        progressBar.progress = 0
                    }

                    val buffer = ByteArray(64 * 1024)
                    entries.forEachIndexed { index, entry ->
                        val outFile = File(destRoot, entry.relativePath)
                        outFile.parentFile?.mkdirs()

                        withContext(Dispatchers.Main) {
                            progressBar.progress = index
                            statusText.text = "Setting up (${index + 1}/${entries.size})…"
                        }

                        contentResolver.openInputStream(entry.source.uri)?.use { input ->
                            FileOutputStream(outFile).use { output ->
                                while (true) {
                                    val read = input.read(buffer)
                                    if (read <= 0) break
                                    output.write(buffer, 0, read)
                                }
                            }
                        } ?: throw IllegalStateException("Cannot read ${entry.relativePath}")
                    }

                    File(destRoot, ".copy_complete").writeText("ok\n")
                    null
                } catch (e: Exception) {
                    e.message ?: "Failed to copy GEX assets."
                }
            }

            if (invalidSelection) {
                progressBar.visibility = View.GONE
                statusText.visibility = View.GONE
                openTreeLauncher.launch(null)
            } else if (error == null) {
                progressBar.progress = progressBar.max
                launchGame()
            } else {
                progressBar.visibility = View.GONE
                statusText.text = error
                pickButton.isEnabled = true
            }
        }
    }
}
