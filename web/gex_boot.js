(function () {
  const setupPanel = document.getElementById("setup-panel");
  const pickBtn = document.getElementById("pick-folder-btn");
  const folderInput = document.getElementById("folder-input");
  const dropZone = document.getElementById("drop-zone");
  const progressWrap = document.getElementById("progress-wrap");
  const progressBar = document.getElementById("copy-progress");
  const progressText = document.getElementById("progress-text");
  const errorText = document.getElementById("error-text");
  const statusPill = document.getElementById("status-pill");
  const clearCacheBtn = document.getElementById("clear-cache-btn");
  const fullscreenBtn = document.getElementById("fullscreen-btn");
  const canvas = document.getElementById("canvas");

  const ASSET_DB_NAME = "gex-assets-v1";
  const ASSET_DB_VERSION = 1;
  const FILE_STORE = "files";
  const META_STORE = "meta";

  let runtimeReady = false;
  let launched = false;

  window.Module = {
    canvas: canvas,
    noInitialRun: true,
    print: function (text) {
      console.log("[GEX]", text);
    },
    printErr: function (text) {
      console.warn("[GEX]", text);
    },
    onRuntimeInitialized: function () {
      runtimeReady = true;
      initSaveFs()
        .catch(function (err) {
          console.warn("[GEX] IDBFS init warning:", err);
        })
        .finally(function () {
          tryAutoLaunchFromCache();
        });
    },
  };

  function openAssetDb() {
    if (!window.indexedDB) {
      return Promise.reject(new Error("IndexedDB unavailable"));
    }
    return new Promise(function (resolve, reject) {
      const req = window.indexedDB.open(ASSET_DB_NAME, ASSET_DB_VERSION);
      req.onupgradeneeded = function () {
        const db = req.result;
        if (!db.objectStoreNames.contains(FILE_STORE)) {
          db.createObjectStore(FILE_STORE, { keyPath: "relPath" });
        }
        if (!db.objectStoreNames.contains(META_STORE)) {
          db.createObjectStore(META_STORE, { keyPath: "key" });
        }
      };
      req.onsuccess = function () {
        resolve(req.result);
      };
      req.onerror = function () {
        reject(req.error || new Error("Failed to open asset cache DB"));
      };
    });
  }

  function getCacheMeta(db) {
    return new Promise(function (resolve, reject) {
      const tx = db.transaction(META_STORE, "readonly");
      const req = tx.objectStore(META_STORE).get("state");
      req.onsuccess = function () {
        resolve(req.result || null);
      };
      req.onerror = function () {
        reject(req.error || new Error("Failed to read cache metadata"));
      };
    });
  }

  function clearAssetStores(db) {
    return new Promise(function (resolve, reject) {
      const tx = db.transaction([FILE_STORE, META_STORE], "readwrite");
      tx.objectStore(FILE_STORE).clear();
      tx.objectStore(META_STORE).clear();
      tx.oncomplete = function () {
        resolve();
      };
      tx.onerror = function () {
        reject(tx.error || new Error("Failed to clear asset cache"));
      };
    });
  }

  function putFileBatch(db, batch) {
    return new Promise(function (resolve, reject) {
      const tx = db.transaction(FILE_STORE, "readwrite");
      const store = tx.objectStore(FILE_STORE);
      for (const record of batch) {
        store.put(record);
      }
      tx.oncomplete = function () {
        resolve();
      };
      tx.onerror = function () {
        reject(tx.error || new Error("Failed to write asset batch to cache"));
      };
    });
  }

  function setCacheMeta(db, meta) {
    return new Promise(function (resolve, reject) {
      const tx = db.transaction(META_STORE, "readwrite");
      tx.objectStore(META_STORE).put(meta);
      tx.oncomplete = function () {
        resolve();
      };
      tx.onerror = function () {
        reject(tx.error || new Error("Failed to commit cache metadata"));
      };
    });
  }

  function deleteAssetDb() {
    if (!window.indexedDB) return Promise.resolve();
    return new Promise(function (resolve) {
      const req = window.indexedDB.deleteDatabase(ASSET_DB_NAME);
      req.onsuccess = function () { resolve(); };
      req.onerror = function () { resolve(); };
      req.onblocked = function () { resolve(); };
    });
  }

  function setError(msg) {
    if (!msg) {
      errorText.textContent = "";
      errorText.classList.add("hidden");
    } else {
      errorText.textContent = msg;
      errorText.classList.remove("hidden");
    }
  }

  function ensureDir(FS, dirPath) {
    const parts = dirPath.split("/").filter(Boolean);
    let current = "";
    for (const part of parts) {
      current += "/" + part;
      try {
        FS.mkdir(current);
      } catch (_) {
        // already exists
      }
    }
  }

  function initSaveFs() {
    return new Promise(function (resolve) {
      const FS = window.Module.FS;
      const IDBFS = window.Module.IDBFS;
      if (!FS || !IDBFS) {
        resolve();
        return;
      }
      ensureDir(FS, "/gex_save");
      try {
        FS.mount(IDBFS, {}, "/gex_save");
      } catch (_) {
        // already mounted
      }
      FS.syncfs(true, function (err) {
        if (err) console.warn("[GEX] Failed to sync saves from IndexedDB:", err);
        resolve();
      });
    });
  }

  function waitForRuntime() {
    if (runtimeReady) return Promise.resolve();
    return new Promise(function (resolve) {
      const timer = setInterval(function () {
        if (runtimeReady) {
          clearInterval(timer);
          resolve();
        }
      }, 25);
    });
  }

  function normalizeRelativePaths(entries) {
    let rootPrefix = null;
    for (const entry of entries) {
      const parts = entry.relPath.split("/").filter(Boolean);
      if (parts.length === 0) continue;
      const leaf = parts[parts.length - 1];
      if (leaf.toLowerCase() === "gex.exe") {
        rootPrefix = parts.slice(0, -1).join("/");
        break;
      }
    }
    if (rootPrefix === null) return null;

    const prefixWithSlash = rootPrefix ? rootPrefix + "/" : "";
    const filtered = [];
    for (const entry of entries) {
      const clean = entry.relPath.replace(/^\/+/, "");
      if (prefixWithSlash && !clean.startsWith(prefixWithSlash)) continue;
      const rel = prefixWithSlash ? clean.slice(prefixWithSlash.length) : clean;
      if (rel) filtered.push({ relPath: rel, file: entry.file });
    }
    return filtered;
  }

  function startGame() {
    launched = true;
    setupPanel.classList.add("hidden");
    canvas.classList.remove("hidden");
    fullscreenBtn.disabled = false;
    statusPill.textContent = "Running";
    canvas.focus();
    window.Module.callMain(["--assets-dir", "/gex_assets"]);
  }

  async function tryAutoLaunchFromCache() {
    if (launched) return;
    let db = null;
    try {
      db = await openAssetDb();
      const meta = await getCacheMeta(db);
      if (!meta || !meta.complete || !meta.fileCount) {
        db.close();
        return;
      }

      if (clearCacheBtn) clearCacheBtn.classList.remove("hidden");
      pickBtn.disabled = true;
      dropZone.classList.add("hidden");
      progressWrap.classList.remove("hidden");
      progressBar.max = meta.fileCount;
      progressBar.value = 0;
      statusPill.textContent = "Restoring cached assets…";
      progressText.textContent = "Loading cached GEX assets from browser storage…";

      await waitForRuntime();
      const FS = window.Module.FS;
      ensureDir(FS, "/gex_assets");

      let restored = 0;
      await new Promise(function (resolve, reject) {
        const tx = db.transaction(FILE_STORE, "readonly");
        const req = tx.objectStore(FILE_STORE).openCursor();
        req.onsuccess = function () {
          const cursor = req.result;
          if (!cursor) {
            resolve();
            return;
          }
          const rec = cursor.value;
          const fullPath = "/gex_assets/" + rec.relPath;
          const slashIdx = fullPath.lastIndexOf("/");
          if (slashIdx > 0) {
            ensureDir(FS, fullPath.slice(0, slashIdx));
          }
          const bytes = rec.data instanceof Uint8Array ? rec.data : new Uint8Array(rec.data);
          FS.writeFile(fullPath, bytes);
          restored++;
          if (restored === meta.fileCount || restored % 10 === 0) {
            progressBar.value = restored;
            progressText.textContent =
              "Restoring cached assets (" + restored + "/" + meta.fileCount + ")…";
          }
          cursor.continue();
        };
        req.onerror = function () {
          reject(req.error || new Error("Failed reading cached assets"));
        };
      });

      db.close();
      db = null;

      if (restored === 0) {
        pickBtn.disabled = false;
        dropZone.classList.remove("hidden");
        progressWrap.classList.add("hidden");
        statusPill.textContent = "Ready — select retail GEX folder";
        return;
      }

      progressBar.value = meta.fileCount;
      startGame();
    } catch (err) {
      if (db) {
        try { db.close(); } catch (_) {}
      }
      console.warn("[GEX] Could not restore cached assets:", err);
      pickBtn.disabled = false;
      dropZone.classList.remove("hidden");
      progressWrap.classList.add("hidden");
      statusPill.textContent = "Ready — select retail GEX folder";
    }
  }

  async function loadAndLaunch(rawEntries) {
    if (launched) return;
    setError("");

    const entries = normalizeRelativePaths(rawEntries);
    if (!entries || entries.length === 0) {
      setError("Could not find GEX.exe in the selected folder. Please select your retail GEX folder.");
      return;
    }

    pickBtn.disabled = true;
    progressWrap.classList.remove("hidden");
    progressBar.max = entries.length;
    progressBar.value = 0;
    statusPill.textContent = "Loading assets…";

    let db = null;
    let cachingEnabled = false;
    try {
      db = await openAssetDb();
      await clearAssetStores(db);
      cachingEnabled = true;
    } catch (cacheErr) {
      console.warn("[GEX] IndexedDB asset caching unavailable:", cacheErr);
      if (db) {
        try { db.close(); } catch (_) {}
        db = null;
      }
    }

    try {
      await waitForRuntime();
      await initSaveFs();

      const FS = window.Module.FS;
      ensureDir(FS, "/gex_assets");

      const BATCH_SIZE = 20;
      let pendingBatch = [];
      let totalBytes = 0;

      for (let i = 0; i < entries.length; i++) {
        const item = entries[i];
        progressBar.value = i;
        progressText.textContent = "Loading (" + (i + 1) + "/" + entries.length + "): " + item.relPath;

        const fullPath = "/gex_assets/" + item.relPath;
        const slashIdx = fullPath.lastIndexOf("/");
        if (slashIdx > 0) {
          ensureDir(FS, fullPath.slice(0, slashIdx));
        }
        const buf = new Uint8Array(await item.file.arrayBuffer());
        FS.writeFile(fullPath, buf);
        totalBytes += buf.byteLength;

        if (cachingEnabled && db) {
          pendingBatch.push({ relPath: item.relPath, data: buf });
          if (pendingBatch.length >= BATCH_SIZE) {
            try {
              await putFileBatch(db, pendingBatch);
            } catch (writeErr) {
              console.warn("[GEX] Stopping asset caching (storage error):", writeErr);
              cachingEnabled = false;
            }
            pendingBatch = [];
          }
        }
      }

      if (cachingEnabled && db) {
        try {
          if (pendingBatch.length > 0) {
            await putFileBatch(db, pendingBatch);
            pendingBatch = [];
          }
          await setCacheMeta(db, {
            key: "state",
            complete: true,
            fileCount: entries.length,
            totalBytes: totalBytes,
            savedAt: Date.now(),
          });
          if (clearCacheBtn) clearCacheBtn.classList.remove("hidden");
        } catch (commitErr) {
          console.warn("[GEX] Failed to finalize asset cache:", commitErr);
        }
      }
      if (db) {
        try { db.close(); } catch (_) {}
        db = null;
      }

      progressBar.value = entries.length;
      startGame();
    } catch (err) {
      if (db) {
        try { db.close(); } catch (_) {}
      }
      console.error("[GEX] Launch failed:", err);
      setError(err && err.message ? err.message : "Failed to load GEX assets.");
      pickBtn.disabled = false;
      statusPill.textContent = "Error loading assets";
    }
  }

  pickBtn.addEventListener("click", function () {
    folderInput.value = "";
    folderInput.click();
  });

  folderInput.addEventListener("change", function () {
    const files = Array.from(folderInput.files || []);
    if (files.length === 0) return;
    const entries = files.map(function (f) {
      return { relPath: f.webkitRelativePath || f.name, file: f };
    });
    loadAndLaunch(entries);
  });

  async function collectDroppedEntry(fsEntry, prefix, out) {
    if (fsEntry.isFile) {
      await new Promise(function (resolve, reject) {
        fsEntry.file(function (file) {
          out.push({ relPath: prefix ? prefix + "/" + file.name : file.name, file: file });
          resolve();
        }, reject);
      });
    } else if (fsEntry.isDirectory) {
      const reader = fsEntry.createReader();
      const nextPrefix = prefix ? prefix + "/" + fsEntry.name : fsEntry.name;
      while (true) {
        const batch = await new Promise(function (resolve, reject) {
          reader.readEntries(resolve, reject);
        });
        if (!batch || batch.length === 0) break;
        for (const child of batch) {
          await collectDroppedEntry(child, nextPrefix, out);
        }
      }
    }
  }

  dropZone.addEventListener("dragover", function (e) {
    e.preventDefault();
    dropZone.classList.add("drag-over");
  });

  dropZone.addEventListener("dragleave", function () {
    dropZone.classList.remove("drag-over");
  });

  dropZone.addEventListener("drop", async function (e) {
    e.preventDefault();
    dropZone.classList.remove("drag-over");
    const items = Array.from((e.dataTransfer && e.dataTransfer.items) || []);
    const entries = [];
    for (const item of items) {
      if (item.webkitGetAsEntry) {
        const fsEntry = item.webkitGetAsEntry();
        if (fsEntry) {
          await collectDroppedEntry(fsEntry, "", entries);
        }
      }
    }
    if (entries.length > 0) {
      loadAndLaunch(entries);
    }
  });

  if (clearCacheBtn) {
    clearCacheBtn.addEventListener("click", async function () {
      clearCacheBtn.disabled = true;
      statusPill.textContent = "Clearing cached assets…";
      await deleteAssetDb();
      window.location.reload();
    });
  }

  fullscreenBtn.addEventListener("click", function () {
    if (canvas.requestFullscreen) {
      canvas.requestFullscreen().catch(function () {});
    }
    canvas.focus();
  });

  canvas.addEventListener("click", function () {
    canvas.focus();
  });
})();
