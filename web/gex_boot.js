(function () {
  const setupPanel = document.getElementById("setup");
  const pickBtn = document.getElementById("pick-folder-btn");
  const folderInput = document.getElementById("folder-input");
  const canvas = document.getElementById("canvas");

  const ASSET_DB_NAME = "gex-assets-v1";
  const ASSET_DB_VERSION = 1;
  const FILE_STORE = "files";
  const META_STORE = "meta";

  let gameModule;
  let launched = false;

  function loadRuntime(file) {
    return new Promise(function (resolve, reject) {
      const script = document.createElement("script");
      script.src = file;
      script.onload = function () {
        if (typeof window.createGexWeb === "function") {
          resolve(window.createGexWeb);
        } else {
          reject(new Error("Missing WebAssembly module factory in " + file));
        }
      };
      script.onerror = function () {
        reject(new Error("Could not load " + file));
      };
      document.head.appendChild(script);
    }).then(function (createGexWeb) {
      return createGexWeb({
        canvas: canvas,
        noInitialRun: true,
        print: function (text) { console.log("[GEX]", text); },
        printErr: function (text) { console.warn("[GEX]", text); },
      });
    });
  }

  async function selectRuntime() {
    if (window.crossOriginIsolated && navigator.hardwareConcurrency > 1 &&
        typeof window.SharedArrayBuffer === "function" && typeof window.Atomics?.waitAsync === "function") {
      try {
        return await loadRuntime("gex_web_threaded.js");
      } catch (err) {
        console.warn("[GEX] Threaded WebAssembly unavailable; falling back to serial:", err);
      }
    }
    return loadRuntime("gex_web.js");
  }

  function showSetup() {
    if (launched) return;
    pickBtn.disabled = false;
    setupPanel.classList.remove("hidden");
  }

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
      const FS = gameModule.FS;
      const IDBFS = gameModule.IDBFS;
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
    canvas.focus();
    gameModule.callMain(["--assets-dir", "/gex_assets"]);
  }

  async function tryAutoLaunchFromCache() {
    if (launched) return;
    let db = null;
    try {
      db = await openAssetDb();
      const meta = await getCacheMeta(db);
      if (!meta || !meta.complete || !meta.fileCount) {
        db.close();
        showSetup();
        return;
      }

      const FS = gameModule.FS;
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
          cursor.continue();
        };
        req.onerror = function () {
          reject(req.error || new Error("Failed reading cached assets"));
        };
      });

      db.close();
      db = null;

      if (restored === 0) {
        showSetup();
        return;
      }

      startGame();
    } catch (err) {
      if (db) {
        try { db.close(); } catch (_) {}
      }
      console.warn("[GEX] Could not restore cached assets:", err);
      showSetup();
    }
  }

  async function loadAndLaunch(rawEntries) {
    if (launched) return;

    const entries = normalizeRelativePaths(rawEntries);
    if (!entries || entries.length === 0) {
      pickBtn.disabled = false;
      return;
    }

    pickBtn.disabled = true;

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
      const FS = gameModule.FS;
      ensureDir(FS, "/gex_assets");

      const BATCH_SIZE = 20;
      let pendingBatch = [];
      let totalBytes = 0;

      for (let i = 0; i < entries.length; i++) {
        const item = entries[i];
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
        } catch (commitErr) {
          console.warn("[GEX] Failed to finalize asset cache:", commitErr);
        }
      }
      if (db) {
        try { db.close(); } catch (_) {}
        db = null;
      }

      startGame();
    } catch (err) {
      if (db) {
        try { db.close(); } catch (_) {}
      }
      console.error("[GEX] Launch failed:", err);
      pickBtn.disabled = false;
    }
  }

  function toggleFullscreen() {
    if (document.fullscreenElement) {
      document.exitFullscreen().catch(function () {});
    } else {
      const target = document.documentElement.requestFullscreen
        ? document.documentElement
        : canvas;
      if (target && target.requestFullscreen) {
        target.requestFullscreen().catch(function () {});
      }
    }
  }

  window.addEventListener(
    "keydown",
    function (e) {
      if (e.key === "F1" && launched && document.activeElement === canvas) {
        e.preventDefault();
        return;
      }
      if (e.repeat) return;
      if (e.key === "F11" || (e.altKey && e.key === "Enter")) {
        e.preventDefault();
        e.stopImmediatePropagation();
        toggleFullscreen();
      }
    },
    true
  );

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

  canvas.addEventListener("click", function () {
    canvas.focus();
  });

  selectRuntime().then(async function (module) {
    gameModule = module;
    try {
      await initSaveFs();
    } catch (err) {
      console.warn("[GEX] IDBFS init warning:", err);
    }
    await tryAutoLaunchFromCache();
  }).catch(function (err) {
    console.error("[GEX] WebAssembly initialization failed:", err);
  });
})();
