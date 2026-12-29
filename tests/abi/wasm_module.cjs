// Exercise the shipped C exports, independently of the C++ test executables.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { target, records } = require('./generated/abi_layout_wasm32.json');

async function roundTrip() {
    const createOpenXML = require(path.resolve(process.argv[2]));
    const api = await createOpenXML();
    assert.equal(target.ptr, 4);
    assert.equal(target.endian, 'little');
    assert.ok(!('SharedArrayBuffer' in globalThis && api.HEAPU8.buffer instanceof SharedArrayBuffer));
    assert.ok(api._openxml_operation_count() > 0);

    const allocations = [];
    function allocate(n) {
        const ptr = api._malloc(n);
        assert.notEqual(ptr, 0);
        allocations.push(ptr);
        api.HEAPU8.fill(0, ptr, ptr + n);
        return ptr;
    }
    // A call into the kernel can grow memory and detach all previous views.
    const view = () => new DataView(api.HEAPU8.buffer);
    const out = allocate(target.ptr);
    const handle = () => view().getUint32(out, true);
    const size = allocate(8);
    const uint64 = () => view().getBigUint64(size, true);
    function string(text) {
        const { fields, size } = records.openxml_str_t;
        const bytes = Buffer.from(text);
        const str = allocate(size);
        const data = allocate(bytes.length);
        api.HEAPU8.set(bytes, data);
        view().setUint32(str + fields.ptr.offset, data, true);
        view().setUint32(str + fields.byte_len.offset, bytes.length, true);
        return str;
    }
    function blob(lease) {
        assert.equal(api._openxml_blob_data(lease, out, size), 0);
        const bytes = api.HEAPU8.slice(handle(), handle() + Number(uint64()));
        api._openxml_blob_release(lease);
        return bytes;
    }
    const opInfo = api._openxml_operation_at(0);
    assert.notEqual(opInfo, 0);
    const opLayout = records.openxml_operation_info_t;
    assert.ok(view().getUint32(opInfo + opLayout.fields.request_min_size.offset, true) <=
              view().getUint32(opInfo + opLayout.fields.request_size.offset, true));
    assert.ok(view().getUint32(opInfo + opLayout.fields.request_min_size.offset, true) >= 24);
    assert.equal(view().getUint8(opInfo + opLayout.fields.min_abi_minor.offset), 0);

    const uri = string('word/document.xml');
    function readPart(doc) {
        assert.equal(api._openxml_doc_part(doc, uri, out, 0), 0);
        return new TextDecoder('utf-8', { fatal: true }).decode(blob(handle()));
    }
    const layout = records.openxml_validation_report_t;
    const report = allocate(layout.size);
    function validate(doc, tx = 0) {
        assert.equal(api._openxml_doc_validate(doc, tx, report, 0, 0, 0), 0);
        assert.equal(view().getBigUint64(report + layout.fields.introduced.offset, true), 0n);
        const current = view().getBigUint64(report + layout.fields.current.offset, true);
        assert.equal(typeof current, 'bigint');
        return current;
    }

    assert.equal(api._openxml_env_create(0, out), 0);
    const env = handle();
    function open(bytes) {
        const data = allocate(bytes.length);
        api.HEAPU8.set(bytes, data);
        assert.equal(api._openxml_doc_open_zip(env, data, BigInt(bytes.length), 0, out), 0);
        return handle();
    }
    assert.equal(api._openxml_doc_open_zip(env, allocate(1), 1n, 0, out), 3004); // malformed archive
    assert.equal(handle(), 0);
    const doc = open(fs.readFileSync(path.join(__dirname, '../fixtures/word_fields_split_cells.docx')));
    // Dirty high 4 bytes of an 8-byte Wasm32 pointer slot must be hard-rejected.
    const dirtyUri = string('word/document.xml');
    view().setUint32(dirtyUri + records.openxml_str_t.fields.ptr.offset + 4, 0xDEADBEEF, true);
    assert.equal(api._openxml_doc_part(doc, dirtyUri, out, 0), 1003);
    assert.equal(handle(), 0);

    const baseline = validate(doc);
    const original = readPart(doc);
    assert.match(original, /Confidentiality Scope/);
    const edited = original.replace('Confidentiality Scope', '保密范围 🌏');
    assert.equal(api._openxml_tx_begin(doc, 0, out), 0);
    const tx = handle();
    assert.equal(api._openxml_tx_write_xml(tx, dirtyUri, string(edited), 0), 1003);
    // Aborted transaction is released; begin a clean transaction for the real edit.
    api._openxml_tx_release(tx);
    assert.equal(api._openxml_tx_begin(doc, 0, out), 0);
    const tx2 = handle();
    assert.equal(api._openxml_tx_write_xml(tx2, uri, string(edited), 0), 0);
    assert.equal(validate(doc, tx2), baseline);
    assert.equal(api._openxml_tx_prepare(tx2, size, 0), 0);
    assert.equal(api._openxml_tx_publish(tx2, uint64()), 0);
    api._openxml_tx_release(tx2);
    assert.equal(api._openxml_doc_save_zip(doc, out, 0), 0);
    const lease = handle();
    api._openxml_doc_release(doc);

    const before = api.HEAPU8.buffer;
    allocate(before.byteLength);
    assert.notEqual(api.HEAPU8.buffer, before);
    const saved = blob(lease);
    const reopened = open(saved);
    assert.equal(readPart(reopened), edited);
    assert.equal(validate(reopened), baseline);
    api._openxml_doc_release(reopened);
    assert.equal(api._openxml_env_destroy(env), 0);
    assert.equal(api._openxml_can_unload(), 1);
    for (const ptr of allocations) api._free(ptr);
    if (process.argv[3]) fs.writeFileSync(process.argv[3], saved);
    console.log('Wasm DOCX edit, dirty-ptr rejection, memory growth, reopen, validation and release passed');
}

roundTrip().catch(error => {
    console.error(error);
    process.exitCode = 1;
});
