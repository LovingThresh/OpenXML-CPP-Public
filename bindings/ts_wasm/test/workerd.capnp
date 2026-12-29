using Workerd = import "/workerd/workerd.capnp";
const config :Workerd.Config = (
  services = [(name = "word", worker = (
    compatibilityDate = "2025-11-18",
    modules = [
      (name = "test/cloudflare.mjs", esModule = embed "cloudflare.mjs"),
      (name = "test-dist/roundtrip.mjs", esModule = embed "../test-dist/roundtrip.mjs"),
      (name = "test/fixture.docx", data = embed "/tests/fixtures/word_fields_split_cells.docx"),
      (name = "dist/word.wasm", wasm = embed "../dist/word.wasm"),
      (name = "dist/index.js", esModule = embed "../dist/index.js"),
      (name = "dist/layout.js", esModule = embed "../dist/layout.js"),
      (name = "dist/memory.js", esModule = embed "../dist/memory.js"),
      (name = "dist/omml_builder.js", esModule = embed "../dist/omml_builder.js"),
      (name = "dist/ops.js", esModule = embed "../dist/ops.js"),
      (name = "dist/seeds.js", esModule = embed "../dist/seeds.js"),
      (name = "dist/value_tree.js", esModule = embed "../dist/value_tree.js"),
      (name = "dist/wasi.js", esModule = embed "../dist/wasi.js")
    ]
  ))]
);
