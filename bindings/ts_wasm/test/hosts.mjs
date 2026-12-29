import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { chromium } from "playwright-core";

execFileSync("deno", ["run", "--no-config", "--no-prompt",
  "--allow-read=dist/word.wasm,../../tests/fixtures/word_fields_split_cells.docx", "test/deno.mjs"], { stdio: "inherit" });
execFileSync("workerd", ["test", "-I../..", "test/workerd.capnp"], { stdio: "inherit" });

const browser = await chromium.launch({ executablePath: process.env.CHROME_BIN ?? "/usr/bin/chromium" });
try {
  const page = await browser.newPage();
  await page.context().route("**/*", route => {
    const path = new URL(route.request().url()).pathname;
    if (path === "/") return route.fulfill({ contentType: "text/html", body: "<!doctype html>" });
    if (path === "/test/fixture.docx") return route.fulfill({ path: "../../tests/fixtures/word_fields_split_cells.docx" });
    if (path === "/dist/word.wasm") return route.fulfill({ path: "dist/word.wasm", contentType: "application/wasm" });
    if (/^\/(dist|test|test-dist)\/[a-z_]+\.m?js$/.test(path)) {
      return route.fulfill({ path: path.slice(1), contentType: "text/javascript" });
    }
    return route.abort();
  });
  await page.goto("https://openxml.test/");
  const signature = await page.evaluate(() => new Promise((resolve, reject) => {
    const worker = new Worker("test/worker.mjs", { type: "module" });
    const timer = setTimeout(() => reject(new Error("Timed out waiting for Web Worker")), 30000);
    worker.onerror = error => reject(new Error(error.message || "Worker failed to load"));
    worker.onmessage = event => {
      clearTimeout(timer);
      resolve(Array.from(event.data.slice(0, 4)));
      worker.terminate();
    };
  }));
  assert.deepEqual(signature, [0x50, 0x4b, 3, 4]);
  console.log(`Chromium ${browser.version()} module Web Worker DOCX round trip passed`);
} finally {
  await browser.close();
}
