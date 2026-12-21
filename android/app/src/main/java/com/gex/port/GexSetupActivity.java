package com.gex.port;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.content.pm.ActivityInfo;
import android.database.Cursor;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.provider.DocumentsContract;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.widget.FrameLayout;
import android.widget.ProgressBar;
import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

public class GexSetupActivity extends Activity {

    private static final int REQUEST_OPEN_TREE = 1001;

    private AlertDialog activeDialog;
    private ProgressBar progressBar;
    private final ExecutorService executor = Executors.newSingleThreadExecutor();

    private static final class DocEntry {
        final String docId;
        final String name;
        final boolean isDir;

        DocEntry(String docId, String name, boolean isDir) {
            this.docId = docId;
            this.name = name;
            this.isDir = isDir;
        }
    }

    private static final class CopyEntry {
        final Uri uri;
        final String relativePath;

        CopyEntry(Uri uri, String relativePath) {
            this.uri = uri;
            this.relativePath = relativePath;
        }
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE);
        super.onCreate(savedInstanceState);

        if (areAssetsReady()) {
            launchGame();
            return;
        }

        hideSystemBars();
        showPromptAndPick();
    }

    @Override
    protected void onDestroy() {
        dismissActiveDialog();
        executor.shutdownNow();
        super.onDestroy();
    }

    private void dismissActiveDialog() {
        if (activeDialog != null) {
            if (activeDialog.isShowing()) {
                activeDialog.dismiss();
            }
            activeDialog = null;
        }
        progressBar = null;
    }

    private void showPromptAndPick() {
        dismissActiveDialog();
        activeDialog = newSetupDialog()
            .setTitle(R.string.app_name)
            .setMessage(R.string.setup_prompt_message)
            .setCancelable(true)
            .setPositiveButton(android.R.string.ok, (dialog, which) -> launchTreePicker())
            .setNegativeButton(android.R.string.cancel, (dialog, which) -> finish())
            .setOnCancelListener(dialog -> finish())
            .show();
    }

    private void showProgressDialog() {
        dismissActiveDialog();
        int padH = Math.round(24f * getResources().getDisplayMetrics().density);
        int padV = Math.round(12f * getResources().getDisplayMetrics().density);
        FrameLayout container = new FrameLayout(this);
        container.setPadding(padH, padV, padH, padV);
        AlertDialog.Builder builder = newSetupDialog();
        progressBar = new ProgressBar(builder.getContext(), null, android.R.attr.progressBarStyleHorizontal);
        progressBar.setIndeterminate(true);
        container.addView(progressBar, new FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.MATCH_PARENT,
            FrameLayout.LayoutParams.WRAP_CONTENT
        ));

        activeDialog = builder
            .setTitle(R.string.app_name)
            .setMessage(R.string.setup_scanning)
            .setView(container)
            .setCancelable(false)
            .show();
    }

    private void showErrorDialog(String message) {
        dismissActiveDialog();
        activeDialog = newSetupDialog()
            .setTitle(R.string.app_name)
            .setMessage(message)
            .setCancelable(true)
            .setPositiveButton(android.R.string.ok, (dialog, which) -> showPromptAndPick())
            .setNegativeButton(android.R.string.cancel, (dialog, which) -> finish())
            .setOnCancelListener(dialog -> finish())
            .show();
    }

    private AlertDialog.Builder newSetupDialog() {
        return new AlertDialog.Builder(this, android.R.style.Theme_Material_Light_Dialog_Alert);
    }

    @SuppressWarnings("deprecation")
    private void launchTreePicker() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        startActivityForResult(intent, REQUEST_OPEN_TREE);
    }

    @Override
    @SuppressWarnings("deprecation")
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == REQUEST_OPEN_TREE) {
            Uri uri = (resultCode == RESULT_OK && data != null) ? data.getData() : null;
            if (uri != null) {
                startAssetCopy(uri);
            } else {
                showPromptAndPick();
            }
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

    private File assetRootDir() {
        return new File(getFilesDir(), "Gex");
    }

    private boolean areAssetsReady() {
        File dir = assetRootDir();
        if (!dir.isDirectory()) return false;
        if (!new File(dir, ".copy_complete").isFile()) return false;
        File[] children = dir.listFiles();
        if (children == null) return false;

        boolean hasExe = false;
        File sfxDir = null;
        File idlDir = null;
        boolean hasLev = false;
        for (File f : children) {
            if (f.isFile() && f.getName().equalsIgnoreCase("GEX.exe")) hasExe = true;
            if (f.isDirectory() && f.getName().equalsIgnoreCase("SFX")) sfxDir = f;
            if (f.isDirectory() && f.getName().equalsIgnoreCase("IDL")) idlDir = f;
            if (f.isDirectory() && f.getName().equalsIgnoreCase("LEV")) hasLev = true;
        }
        if (!hasExe || sfxDir == null || idlDir == null || !hasLev) return false;

        if (!containsFileIgnoreCase(sfxDir, "GEX.SFX")) return false;
        return containsFileIgnoreCase(idlDir, "GEX000.IDL");
    }

    private static boolean containsFileIgnoreCase(File dir, String targetName) {
        File[] files = dir.listFiles();
        if (files == null) return false;
        for (File f : files) {
            if (f.isFile() && f.getName().equalsIgnoreCase(targetName)) return true;
        }
        return false;
    }

    private void launchGame() {
        Intent intent = new Intent(this, GexActivity.class);
        intent.addFlags(Intent.FLAG_ACTIVITY_NO_ANIMATION);
        startActivity(intent);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE) {
            overrideActivityTransition(OVERRIDE_TRANSITION_OPEN, 0, 0);
            overrideActivityTransition(OVERRIDE_TRANSITION_CLOSE, 0, 0);
        } else {
            @SuppressWarnings("deprecation")
            int zero = 0;
            overridePendingTransition(zero, zero);
        }
        finish();
    }

    private List<DocEntry> listChildren(Uri treeUri, String parentDocId) {
        List<DocEntry> result = new ArrayList<>();
        Uri childrenUri = DocumentsContract.buildChildDocumentsUriUsingTree(treeUri, parentDocId);
        String[] projection = new String[] {
            DocumentsContract.Document.COLUMN_DOCUMENT_ID,
            DocumentsContract.Document.COLUMN_DISPLAY_NAME,
            DocumentsContract.Document.COLUMN_MIME_TYPE
        };
        try (Cursor cursor = getContentResolver().query(childrenUri, projection, null, null, null)) {
            if (cursor == null) return result;
            while (cursor.moveToNext()) {
                String id = cursor.getString(0);
                String name = cursor.getString(1);
                String mime = cursor.getString(2);
                if (id == null || name == null) continue;
                boolean isDir = DocumentsContract.Document.MIME_TYPE_DIR.equals(mime);
                result.add(new DocEntry(id, name, isDir));
            }
        }
        return result;
    }

    private boolean hasRequiredAssets(Uri treeUri, String dirDocId) {
        List<DocEntry> children = listChildren(treeUri, dirDocId);
        boolean hasExe = false;
        String sfxId = null;
        String idlId = null;
        boolean hasLev = false;
        for (DocEntry e : children) {
            if (!e.isDir && e.name.equalsIgnoreCase("GEX.exe")) hasExe = true;
            if (e.isDir && e.name.equalsIgnoreCase("SFX")) sfxId = e.docId;
            if (e.isDir && e.name.equalsIgnoreCase("IDL")) idlId = e.docId;
            if (e.isDir && e.name.equalsIgnoreCase("LEV")) hasLev = true;
        }
        if (!hasExe || sfxId == null || idlId == null || !hasLev) return false;

        boolean hasSfx = false;
        for (DocEntry e : listChildren(treeUri, sfxId)) {
            if (!e.isDir && e.name.equalsIgnoreCase("GEX.SFX")) {
                hasSfx = true;
                break;
            }
        }
        if (!hasSfx) return false;

        for (DocEntry e : listChildren(treeUri, idlId)) {
            if (!e.isDir && e.name.equalsIgnoreCase("GEX000.IDL")) {
                return true;
            }
        }
        return false;
    }

    private String findAssetSourceRoot(Uri treeUri) {
        String rootId = DocumentsContract.getTreeDocumentId(treeUri);
        if (hasRequiredAssets(treeUri, rootId)) return rootId;
        for (DocEntry e : listChildren(treeUri, rootId)) {
            if (e.isDir && e.name.equalsIgnoreCase("Gex")) {
                if (hasRequiredAssets(treeUri, e.docId)) return e.docId;
            }
        }
        return null;
    }

    private void collectEntries(Uri treeUri, String dirDocId, String prefix, List<CopyEntry> out) {
        for (DocEntry child : listChildren(treeUri, dirDocId)) {
            String rel = prefix.isEmpty() ? child.name : (prefix + "/" + child.name);
            if (child.isDir) {
                collectEntries(treeUri, child.docId, rel, out);
            } else {
                Uri docUri = DocumentsContract.buildDocumentUriUsingTree(treeUri, child.docId);
                out.add(new CopyEntry(docUri, rel));
            }
        }
    }

    private static void deleteRecursively(File file) {
        if (file.isDirectory()) {
            File[] children = file.listFiles();
            if (children != null) {
                for (File c : children) {
                    deleteRecursively(c);
                }
            }
        }
        //noinspection ResultOfMethodCallIgnored
        file.delete();
    }

    private void startAssetCopy(final Uri treeUri) {
        showProgressDialog();

        executor.execute(() -> {
            boolean invalidSelection = false;
            String error = null;
            try {
                String sourceRootId = findAssetSourceRoot(treeUri);
                if (sourceRootId == null) {
                    invalidSelection = true;
                } else {
                    List<CopyEntry> entries = new ArrayList<>(256);
                    collectEntries(treeUri, sourceRootId, "", entries);
                    if (entries.isEmpty()) {
                        invalidSelection = true;
                    } else {
                        File destRoot = assetRootDir();
                        if (destRoot.exists()) {
                            deleteRecursively(destRoot);
                        }
                        //noinspection ResultOfMethodCallIgnored
                        destRoot.mkdirs();

                        final int total = entries.size();
                        runOnUiThread(() -> {
                            if (progressBar != null) {
                                progressBar.setIndeterminate(false);
                                progressBar.setMax(total);
                                progressBar.setProgress(0);
                            }
                        });

                        byte[] buffer = new byte[64 * 1024];
                        for (int i = 0; i < total; ++i) {
                            CopyEntry entry = entries.get(i);
                            File outFile = new File(destRoot, entry.relativePath);
                            File parent = outFile.getParentFile();
                            if (parent != null) {
                                //noinspection ResultOfMethodCallIgnored
                                parent.mkdirs();
                            }

                            final int idx = i;
                            runOnUiThread(() -> {
                                if (progressBar != null) {
                                    progressBar.setProgress(idx);
                                }
                                if (activeDialog != null) {
                                    activeDialog.setMessage("Setting up (" + (idx + 1) + "/" + total + ")…");
                                }
                            });

                            try (InputStream input = getContentResolver().openInputStream(entry.uri)) {
                                if (input == null) {
                                    throw new IllegalStateException("Cannot read " + entry.relativePath);
                                }
                                try (FileOutputStream output = new FileOutputStream(outFile)) {
                                    while (true) {
                                        int read = input.read(buffer);
                                        if (read <= 0) break;
                                        output.write(buffer, 0, read);
                                    }
                                }
                            }
                        }

                        try (FileOutputStream marker = new FileOutputStream(new File(destRoot, ".copy_complete"))) {
                            marker.write("ok\n".getBytes(StandardCharsets.UTF_8));
                        }
                    }
                }
            } catch (Exception e) {
                error = (e.getMessage() != null) ? e.getMessage() : "Failed to copy GEX assets.";
            }

            final boolean finalInvalid = invalidSelection;
            final String finalError = error;
            runOnUiThread(() -> {
                if (isFinishing() || isDestroyed()) return;
                dismissActiveDialog();
                if (finalInvalid) {
                    launchTreePicker();
                } else if (finalError == null) {
                    launchGame();
                } else {
                    showErrorDialog(finalError);
                }
            });
        });
    }
}
