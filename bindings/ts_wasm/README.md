# @openxml/wasm

The Word preview ships an ES module, TypeScript declarations and one
single-threaded Wasm32 reactor. It opens DOCX bytes, reads package parts,
replaces text, inserts structured Office Math, validates and saves to a new
`Uint8Array`. It needs no npm runtime dependencies, filesystem mounts,
pthreads, shared memory or cross-origin isolation.

## Edit a document

Compile the module once per host. Create an environment for each independent
job and close its documents before closing the environment. All calls after
compilation are synchronous. Run large edits in a worker.

```ts
import { createOpenXML } from "@openxml/wasm";

function redact(module: WebAssembly.Module, input: Uint8Array) {
  const engine = createOpenXML(module);
  try {
    const doc = engine.openZip(input);
    try {
      const { revision, changed } = doc.replaceText("DRAFT", "终稿 🌏", 1);
      if (doc.validate().introduced !== 0n) throw new Error("Invalid edit");
      return { revision, changed, bytes: doc.saveZip() };
    } finally {
      doc.close();
    }
  } finally {
    engine.close();
  }
}
```

The optional third argument requires an exact match count. A mismatch
throws `OpenXmlError` with code `2005`. The failed command leaves the document
unchanged and can be retried. Each successful edit uses its own implicit
transaction. Receipt revisions and validation counts are `bigint`. A busy
environment rejects `close()` with code `3003` and remains usable. Closing a
released object again is safe.

`engine.validatePackage(bytes)` checks the ZIP and XML inputs without opening
a document. Use this to get package scanner errors. `openZip` can reject a
missing OPC manifest first. `doc.validate()` compares document issues with
the baseline at open time.

`readPart(uri)` copies arbitrary bytes. `readXml("word/document.xml")`
decodes UTF-8 strictly. Returned arrays survive document release and
`WebAssembly.Memory.grow()`. The binding reacquires views after calls into
Wasm and frees each temporary allocation and blob lease, including on errors.
The IDL compiler produces the field offsets and masks from the Wasm32 layout
and IDL. The `operations` namespace lists catalog IDs across all domains.
This package exposes typed Word edits only.

To insert a fraction after the first paragraph, use the same open document.

```ts
import { OmmlBuilder, OMML_ROLE as role } from "@openxml/wasm";

const fraction = new OmmlBuilder().beginFrac(role.BODY)
  .run(role.NUM, "α + β").run(role.DEN, "2").end();
doc.insertOmml("p:0", fraction);
```

## Load the reactor

- In a browser module worker, serve the package's `dist/` directory with
  `application/wasm` for `word.wasm`. Import `createOpenXML` from
  `./dist/index.js` and pass the result of
  `await WebAssembly.compileStreaming(fetch("./dist/word.wasm"))`.
  Transfer the saved buffer with `postMessage(bytes, [bytes.buffer])`.
- In Cloudflare Workers, import the precompiled module with
  `import module from "@openxml/wasm/word.wasm"` and call
  `createOpenXML(module)` inside the request handler. The local test uses
  workerd's Wasm module loader. Hosted plan limits apply separately.
- In Deno, use `await WebAssembly.compile(await Deno.readFile(path))` with
  read access to the module and input. In Node 24, use
  `await WebAssembly.compile(readFileSync(new URL(import.meta.resolve("@openxml/wasm/word.wasm"))))`
  with `readFileSync` from `node:fs`.
- For a WASI Preview 1 host, instantiate with its imports, call the reactor's
  `_initialize` exactly once and pass the instance to `bindOpenXML(instance)`.
  Node's `wasi.initialize(instance)` performs that initialization. The same
  binary exports the C ABI, `malloc`, `free` and linear memory to non-JS hosts.

## Build and test from source

Use Linux or WSL, Emscripten 3.1.74, Python 3.10+ with PyYAML, CMake
3.25–3.x, Ninja, Git, curl, xz, Node 24, npm and Chromium. Run from the
repository root. The cross-build script installs a local SDK when needed.
Keep the SDK and dependency sources available for the license notices.

```sh
tools/build_cross.sh wasm32 word
cd bindings/ts_wasm
python3 -m pip install wasmtime==39.0.0
npm ci --ignore-scripts
npm pack
npm test
python3 -B test/wasi.py
CHROME_BIN=/usr/bin/chromium npm run test:hosts
```

Run `npm run test:ts` for the TypeScript suite alone after the Word build
and `npm ci`. It rebuilds the SDK, checks the public types in strict mode
and runs `test/word.test.ts` directly with the Node 24 test runner. To isolate
a case after building, run the following command.

```sh
node --test --test-name-pattern="UTF-8" test/word.test.ts
```

`npm test` includes this suite and checks `test/contracts.mts` again
against the installed types with the Web Worker library. Its
`@ts-expect-error` checks fail if an invalid call becomes accepted.
Node and Deno load the shared DOCX scenario in `test/roundtrip.mts`
directly. The other hosts use its compiled ES module from `test-dist/`.
Tests and test dependencies stay outside the runtime distribution.

The installed consumer and Wasmtime both check the shared OPC vectors.
Wasmtime uses no JS or preopened directories. Run `node test/node.mjs /tmp/edited.docx` to retain
the Node WASI result for independent inspection. The additional host tests
run Deno, Cloudflare workerd and a Chromium Web Worker locally.
