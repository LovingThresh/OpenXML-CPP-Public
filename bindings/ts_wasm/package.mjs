import { copyFileSync, existsSync, readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { createOpenXML } from "./dist/index.js";

const fullCandidates = [
  process.env.OPENXML_WASI_WASM,
  "../../build-wasm32-full/engine/openxml_wasi.wasm",
  "../../build-wasm32/engine/openxml_wasi.wasm",
].filter(Boolean);

const wordCandidates = [
  process.env.OPENXML_WORD_WASI_WASM,
  "../../build-wasm32-word/engine/openxml_word_wasi.wasm",
].filter(Boolean);

const allowedEnvSyscalls = new Set(["__syscall_unlinkat", "__syscall_rmdir", "__syscall_renameat"]);
function checkImports(binary, allowFullSyscalls = false) {
  const module = new WebAssembly.Module(binary);
  for (const item of WebAssembly.Module.imports(module)) {
    const okWasi = item.module === "wasi_snapshot_preview1" && item.kind === "function";
    const okEnv = allowFullSyscalls && item.module === "env" && item.kind === "function" && allowedEnvSyscalls.has(item.name);
    if (!okWasi && !okEnv) {
      throw new Error(`Unexpected import ${item.module}.${item.name}`);
    }
  }
  return module;
}

let packaged = 0;
for (const path of fullCandidates) {
  if (!existsSync(path)) continue;
  const binary = readFileSync(path);
  const module = checkImports(binary, true);
  const engine = createOpenXML(module);
  if (!engine.capabilities.word || !engine.capabilities.sheet || !engine.capabilities.deck) {
    engine.close();
    throw new Error(`Full Wasm binary ${path} is missing domain capabilities`);
  }
  engine.close();
  writeFileSync("dist/openxml.wasm", binary);
  packaged++;
  break;
}

for (const path of wordCandidates) {
  if (!existsSync(path)) continue;
  const binary = readFileSync(path);
  const module = checkImports(binary);
  // Fail packaging on stale glue, shared memory or incompatible command layouts.
  createOpenXML(module).close();
  writeFileSync("dist/word.wasm", binary);
  packaged++;
  break;
}

if (!packaged) {
  throw new Error("No WASI binary found (set OPENXML_WASI_WASM or OPENXML_WORD_WASI_WASM)");
}

copyFileSync("../../LICENSE", "dist/LICENSE");
copyFileSync("../../LICENSE-AGPL-3.0", "dist/LICENSE-AGPL-3.0");
const sources = "../../build/cross/wasm32";
const emscripten = join(process.env.EMSDK || join(sources, "emsdk"), "upstream/emscripten");
const ports = process.env.EM_PORTS || join(process.env.EM_CACHE || join(emscripten, "cache"), "ports");
const licenses = {
  pugixml: join(sources, "pugixml-1.15/LICENSE.md"),
  Expat: join(sources, "expat-2.7.3/COPYING"),
  fast_float: join(sources, "fast_float-8.0.2/LICENSE-MIT"),
  zlib: join(ports, "zlib/zlib-1.2.13/LICENSE"),
  Emscripten: join(emscripten, "LICENSE"),
  musl: join(emscripten, "system/lib/libc/musl/COPYRIGHT"),
  "libc++": join(emscripten, "system/lib/libcxx/LICENSE.TXT"),
};
const missingNotices = Object.entries(licenses).filter(([, file]) => !existsSync(file));
if (missingNotices.length > 0 && process.env.OPENXML_ALLOW_PARTIAL_NOTICES !== "1") {
  throw new Error(`Missing required third-party license files: ${missingNotices.map(([name]) => name).join(", ")}`);
}
const availableNotices = Object.entries(licenses).filter(([, file]) => existsSync(file));
if (availableNotices.length > 0) {
  writeFileSync("dist/THIRD_PARTY_NOTICES.md", availableNotices
    .map(([name, file]) => `## ${name}\n\n${readFileSync(file, "utf8")}\n`).join("\n"));
}
