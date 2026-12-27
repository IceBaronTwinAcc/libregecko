const fs = require("node:fs/promises");
const http = require("node:http");
const path = require("node:path");
const { chromium } = require("playwright");

async function main() {
    const directory = path.resolve(process.argv[2] || "build/wasm-bgfx");
    const server = http.createServer(async (request, response) => {
        const pathname = new URL(request.url, "http://localhost").pathname;
        const file = pathname === "/" ? "gex_bgfx_web_test.html" : pathname.slice(1);
        if (!/^gex_bgfx_web_test\.(html|js|wasm)$/.test(file)) {
            response.writeHead(404).end();
            return;
        }
        try {
            const content = await fs.readFile(path.join(directory, file));
            response.setHeader("Content-Type", file.endsWith(".wasm") ? "application/wasm" :
                file.endsWith(".js") ? "text/javascript" : "text/html");
            response.setHeader("Cross-Origin-Opener-Policy", "same-origin");
            response.setHeader("Cross-Origin-Embedder-Policy", "require-corp");
            response.end(content);
        } catch (error) {
            response.writeHead(404).end(String(error));
        }
    });
    await new Promise(resolve => server.listen(0, "127.0.0.1", resolve));
    let browser;
    try {
        browser = await chromium.launch({
            executablePath: process.env.CHROMIUM || "/usr/bin/chromium",
            headless: true,
            args: ["--no-sandbox", "--enable-unsafe-swiftshader", "--use-angle=swiftshader"],
        });
        const page = await browser.newPage();
        const errors = [];
        page.on("pageerror", error => errors.push(String(error)));
        for (const pacing of [false, true]) {
            await page.goto(`http://127.0.0.1:${server.address().port}/${pacing ? "?pacing=1" : ""}`);
            await page.waitForFunction(() => document.body.dataset.exit !== undefined, { timeout: 90000 });
            const result = await page.locator("#result").textContent();
            const exit = await page.evaluate(() => document.body.dataset.exit);
            console.log(result);
            const expected = pacing ? "bgfx game pacing: PASS" : "bgfx synthetic parity: PASS";
            if (exit !== "0" || !result.includes(expected) || errors.length)
                throw new Error(`WebGL ${pacing ? "pacing" : "parity"} failed (${exit}): ${errors.join("\n")}`);
        }
    } finally {
        if (browser)
            await browser.close();
        await new Promise(resolve => server.close(resolve));
    }
}

main().catch(error => {
    console.error(error);
    process.exitCode = 1;
});
