# Test Fixture Provenance

All test fixtures and seeds in this directory are licensed under the repository license ([LICENSE](../../LICENSE)) and have been audited for personal paths, customer data, and embedded fonts.

| File | Origin | SHA-256 | Embedded Fonts | Customer Data | Sanitization |
| --- | --- | --- | --- | --- | --- |
| `compatibility/seeds/baseline.fodt` | Repository-owned flat ODF seed | `fffaf0c1d3e2417bd019a4688efd40430bfc475a690eb2acda95c6fdbb819466` | No | No | Reviewed |
| `compatibility/seeds/baseline.fods` | Repository-owned flat ODF seed | `d3b2fcb58ff28a5ba51bee2c94c20dd31aaee67794a99a5ab3561ee951227011` | No | No | Reviewed |
| `compatibility/seeds/baseline.fodp` | Repository-owned flat ODF seed | `31cf50120d04e7453481996d25d6961f02714f6752d9548056c1840dba5ad3eb` | No | No | Reviewed |
| `compatibility/baseline.docx` | Converted from seeds/baseline.fodt by LibreOffice | `000c3ee22fa211fc04cd13e8e39b469f9cdc3b0430f40efbd8de8dc2fbba4c0d` | No | No | Reviewed |
| `compatibility/baseline.xlsx` | Converted from seeds/baseline.fods by LibreOffice | `acd3e36f2528081e056fd5eaa8465de51fc8874d7b99bf908cdb1fe070e07735` | No | No | Reviewed |
| `compatibility/baseline.pptx` | Converted from seeds/baseline.fodp by LibreOffice | `6008a5fb18089a3b1216565d0d410274fa95b1dcfffd537a386f0918910b212d` | No | No | Reviewed |
| `compatibility/excel-template-writeback.xlsx` | Synthetic spreadsheet template fixture (sanitized: absPath & printerSettings removed) | `5b120a39d1e2fc9393a1dd13d50f26206c561391999ea0207c54dc4308347337` | No | No | Reviewed |
| `compatibility/word-template-writeback.docx` | Synthetic Word template fixture (sanitized: core/app metadata neutralized) | `05226a8ee5c7dce59475897c1b4ed56601b0710ed14e4e225b4aec936d3ba801` | No | No | Reviewed |
| `compatibility/slide-copy-resources.pptx` | Synthetic slide fixture (sanitized: metadata, thumbnail ICC & printerSettings removed) | `cd460accabe20da672f8d6727fd000e44a452da20b3bc46afb9cb5fa906f77d2` | No | No | Reviewed |
| `ppt_inspect_baseline.pptx` | Synthetic presentation inspection fixture with generic financial sample data | `90a2d0ddc8b9c8f5e9db7f6a73f88ef89010b8c9fd9c18e3ddb1e86696712ae3` | No | No | Reviewed |
| `word_fields_split_cells.docx` | Synthetic Word fields and split-cells fixture with generic contract-style clauses | `081b25ed3442cd3be47c03f02930d3ecf1973db9dbcfbb2cb3ae7655258880cd` | No | No | Reviewed |

Notes:
- `compatibility/baseline.{docx,xlsx,pptx}` are deterministically generated from the checked-in flat ODF seeds (`compatibility/seeds/baseline.fod*`); their hashes are verified by `tests/conformance/recovery.py` against `compatibility/manifest.json`.
- The synthetic template and inspection fixtures use placeholder authors (`Fixture Author`, `Fixture Reviewer`, `Reviewer`, `Editor`, `Reviewer A`) and example domains (`https://example.org/`). Font family names appearing in XML style definitions are format references only; no font binaries are embedded.
