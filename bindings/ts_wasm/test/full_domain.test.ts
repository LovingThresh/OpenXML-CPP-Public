import assert from "node:assert/strict";
import { existsSync, readFileSync } from "node:fs";
import { test } from "node:test";
import { CELL_KIND, createOpenXML } from "@openxml/wasm";

const wasmPath = new URL("../dist/openxml.wasm", import.meta.url);
const hasFull = existsSync(wasmPath);

test("full-domain Word create, transaction, projectText, and block-scoped replace", { skip: !hasFull }, () => {
  const mod = new WebAssembly.Module(readFileSync(wasmPath));
  const engine = createOpenXML(mod);
  try {
    assert.deepEqual(engine.capabilities, { word: true, sheet: true, deck: true });
    const doc = engine.createWord();
    try {
      doc.transaction(tx => {
        doc.addParagraph([
          { text: "前缀 " },
          { text: "待审", bold: true },
          { text: " 后缀" },
        ], { tx });
        doc.addParagraph([
          { text: "第二段 " },
          { text: "待审", bold: true },
          { text: " 结束" },
        ], { tx });
      });
      const paras = doc.projectText();
      assert.equal(paras.length, 2);
      assert.equal(paras[1]!.runs.length, 3);
      assert.equal(paras[1]!.runs[0]!.bold, false);
      assert.equal(paras[1]!.runs[1]!.bold, true);
      assert.equal(paras[1]!.runs[2]!.bold, false);
      assert.equal(paras[1]!.runs[1]!.text, "待审");
      const edit = doc.replaceTextInBlock({
        blockId: paras[1]!.blockId,
        oldText: "待审",
        replacement: "通过",
        expectedCount: 1,
        matchCase: true,
      });
      assert.equal(edit.changed, 1);
      const saved = doc.saveZip();
      const reopened = engine.openZip(saved);
      try {
        const after = reopened.projectText();
        assert.equal(after[0]!.plainText, "前缀 待审 后缀");
        assert.equal(after[1]!.plainText, "第二段 通过 结束");
        assert.equal(reopened.validate().introduced, 0n);
      } finally {
        reopened.close();
      }
    } finally {
      doc.close();
    }
  } finally {
    engine.close();
  }
});

test("full-domain Sheet createWorkbook, writeMatrix, projectValues, and single-cell edit", { skip: !hasFull }, () => {
  const mod = new WebAssembly.Module(readFileSync(wasmPath));
  const engine = createOpenXML(mod);
  try {
    const wb = engine.createWorkbook("Data");
    try {
      const wr = wb.writeMatrix({
        sheetLocator: "sheet:0",
        startRow0: 0,
        startCol0: 0,
        rowCount: 2,
        colCount: 3,
        cells: [10, "甲&乙", true, 20.5, "ok", false],
      });
      assert.equal(wr.processed, 6);
      const saved = wb.saveZip();
      const reopened = engine.openWorkbook(saved);
      try {
        const vals = reopened.projectValues({ sheetLocator: "Data", maxRows: 10, maxCols: 10 });
        assert.equal(vals.length, 6);
        assert.equal(vals[0]!.kind, CELL_KIND.NUMBER);
        assert.equal(vals[0]!.numberValue, 10);
        assert.equal(vals[1]!.text, "甲&乙");
        assert.equal(vals[2]!.boolValue, true);
        reopened.writeMatrix({
          sheetLocator: "sheet:0",
          startRow0: 1,
          startCol0: 0,
          rowCount: 1,
          colCount: 1,
          cells: [99],
          preserveExistingStyle: true,
        });
        const check = reopened.projectValues({ sheetLocator: "Data", maxRows: 10, maxCols: 10 });
        assert.equal(check.find(c => c.row0 === 1 && c.col0 === 0)?.numberValue, 99);
        assert.equal(reopened.validate().introduced, 0n);
      } finally {
        reopened.close();
      }
    } finally {
      wb.close();
    }
  } finally {
    engine.close();
  }
});

test("full-domain Deck createDeck, addSlide, addTextBox, projectSlide, and replaceShapeText", { skip: !hasFull }, () => {
  const mod = new WebAssembly.Module(readFileSync(wasmPath));
  const engine = createOpenXML(mod);
  try {
    const deck = engine.createDeck();
    try {
      deck.transaction(tx => {
        deck.addSlide(undefined, tx);
        deck.addTextBox({
          slideLocator: "slide:0",
          text: "S1-待审",
          bounds: { leftEmu: 100000, topEmu: 200000, widthEmu: 3000000, heightEmu: 500000 },
        }, tx);
        deck.addTextBox({
          slideLocator: "slide:0",
          text: "S2-保持",
          bounds: { leftEmu: 100000, topEmu: 800000, widthEmu: 3000000, heightEmu: 500000 },
        }, tx);
      });
      const saved = deck.saveZip();
      const reopened = engine.openDeck(saved);
      try {
        const slides = reopened.projectPresentation();
        assert.equal(slides.length, 1);
        const s0 = reopened.projectSlide(0);
        assert.equal(s0.shapes.length, 2);
        assert.equal(s0.shapes[0]!.text, "S1-待审");
        assert.equal(s0.shapes[0]!.xEmu, 100000);
        const edit = reopened.replaceShapeText({
          slideLocator: `slide_id:${slides[0]!.slideId}`,
          shapeLocator: `shape_id:${s0.shapes[0]!.id}`,
          oldText: "待审",
          replacement: "通过",
          expectedCount: 1,
          matchCase: true,
        });
        assert.equal(edit.changed, 1);
        const s0After = reopened.projectSlide(0);
        assert.equal(s0After.shapes[0]!.text, "S1-通过");
        assert.equal(s0After.shapes[1]!.text, "S2-保持");
        assert.equal(reopened.validate().introduced, 0n);
      } finally {
        reopened.close();
      }
    } finally {
      deck.close();
    }
  } finally {
    engine.close();
  }
});
