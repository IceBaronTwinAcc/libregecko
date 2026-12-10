const assert = require("node:assert/strict");
const { readFileSync } = require("node:fs");
const { join } = require("node:path");
const { test } = require("node:test");
const { runInNewContext } = require("node:vm");

const boot = readFileSync(join(__dirname, "../web/gex_boot.js"), "utf8");
const threaded = "gex_web_threaded.js";
const serial = "gex_web.js";

async function load({ cores = 4, isolated = true, asyncAtomics = true, threadedFailure } = {}) {
    const scripts = [];
    const element = { addEventListener() {} };
    const setup = { classList: { remove: null } };
    let ready;
    const readyPromise = new Promise((resolve) => { ready = resolve; });
    setup.classList.remove = ready;
    const window = {
        addEventListener() {},
        crossOriginIsolated: isolated,
        SharedArrayBuffer,
        Atomics: asyncAtomics ? Atomics : undefined,
    };
    const document = {
        createElement: () => ({}),
        getElementById: (id) => id === "setup" ? setup : element,
        head: {
            appendChild(script) {
                scripts.push(script.src);
                if (script.src === threaded && threadedFailure === "missing") {
                    script.onerror();
                    return;
                }
                window.createGexWeb = async () => {
                    if (script.src === threaded && threadedFailure === "init") throw new Error("worker unavailable");
                    return {};
                };
                script.onload();
            },
        },
    };
    runInNewContext(boot, {
        window, document, navigator: { hardwareConcurrency: cores },
        console: { warn() {}, error: (message, error) => assert.fail(`${message} ${error}`) },
    });
    await readyPromise;
    return scripts;
}

test("isolated multicore browsers prefer the threaded artifact", async () => {
    assert.deepEqual(await load(), [threaded]);
});

test("one CPU or missing browser capabilities select serial without loading a worker", async () => {
    for (const options of [{ cores: 1 }, { isolated: false }, { asyncAtomics: false }]) {
        assert.deepEqual(await load(options), [serial]);
    }
});

test("missing or failed threaded startup falls back to the serial artifact", async () => {
    for (const threadedFailure of ["missing", "init"]) {
        assert.deepEqual(await load({ threadedFailure }), [threaded, serial]);
    }
});
