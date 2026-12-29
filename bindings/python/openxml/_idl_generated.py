"""Generated from spec/openxml_v4.idl.yaml. Do not edit by hand."""

from __future__ import annotations

import ctypes
from typing import Any

ABI_MAJOR: int = 4
ABI_MINOR: int = 0
ABI_PATCH: int = 0
OP_COUNT: int = 201

ERRORS: dict[int, tuple[str, str, bool]] = {
    0: ("OPENXML_OK", "SUCCESS", False),
    1001: ("OPENXML_ERR_INVALID_ARGUMENT", "INPUT_REJECT", False),
    1002: ("OPENXML_ERR_INVALID_UTF8_OR_XML", "INPUT_REJECT", False),
    1003: ("OPENXML_ERR_ABI_STRUCT_MISMATCH", "INPUT_REJECT", False),
    1004: ("OPENXML_ERR_UNSUPPORTED_REQUIRED", "CAPABILITY", False),
    1005: ("OPENXML_ERR_FEATURE_DISABLED", "CAPABILITY", False),
    1006: ("OPENXML_ERR_VALIDATION", "INPUT_REJECT", False),
    1007: ("OPENXML_ERR_READ_ONLY", "INPUT_REJECT", False),
    2005: ("OPENXML_ERR_TX_CONFLICT", "WRITE_CONFLICT", True),
    2001: ("OPENXML_ERR_STALE_LOCATOR", "STALE_REF", True),
    2002: ("OPENXML_ERR_DOC_DETACHED", "STALE_REF", False),
    2003: ("OPENXML_ERR_HOST_FENCE_CONFLICT", "WRITE_CONFLICT", True),
    2004: ("OPENXML_ERR_MERGE_CELL_CONFLICT", "WRITE_CONFLICT", False),
    3001: ("OPENXML_ERR_BUDGET_EXCEEDED", "RESOURCE_LIMIT", True),
    3002: ("OPENXML_ERR_VIEW_PIN_BUDGET", "RESOURCE_LIMIT", True),
    3003: ("OPENXML_ERR_ENV_BUSY", "RESOURCE_LIMIT", True),
    3004: ("OPENXML_ERR_MALFORMED_ARCHIVE", "SECURITY_DENY", False),
    3005: ("OPENXML_ERR_SECURITY_LIMIT", "SECURITY_DENY", False),
    3006: ("OPENXML_ERR_ENCRYPTED_PACKAGE", "CAPABILITY", False),
    4001: ("OPENXML_ERR_CANCELLED", "CANCELLED", True),
    5001: ("OPENXML_ERR_DOC_QUARANTINED", "RECOVERY_FAIL", False),
    6001: ("OPENXML_ERR_PUBLISH_UNCERTAIN", "PUBLISH_STATE", True),
    6002: ("OPENXML_ERR_PUBLISH_IO", "PUBLISH_STATE", True),
}

ERROR_NAMES: dict[str, int] = {
    "OPENXML_OK": 0,
    "OPENXML_ERR_INVALID_ARGUMENT": 1001,
    "OPENXML_ERR_INVALID_UTF8_OR_XML": 1002,
    "OPENXML_ERR_ABI_STRUCT_MISMATCH": 1003,
    "OPENXML_ERR_UNSUPPORTED_REQUIRED": 1004,
    "OPENXML_ERR_FEATURE_DISABLED": 1005,
    "OPENXML_ERR_VALIDATION": 1006,
    "OPENXML_ERR_READ_ONLY": 1007,
    "OPENXML_ERR_TX_CONFLICT": 2005,
    "OPENXML_ERR_STALE_LOCATOR": 2001,
    "OPENXML_ERR_DOC_DETACHED": 2002,
    "OPENXML_ERR_HOST_FENCE_CONFLICT": 2003,
    "OPENXML_ERR_MERGE_CELL_CONFLICT": 2004,
    "OPENXML_ERR_BUDGET_EXCEEDED": 3001,
    "OPENXML_ERR_VIEW_PIN_BUDGET": 3002,
    "OPENXML_ERR_ENV_BUSY": 3003,
    "OPENXML_ERR_MALFORMED_ARCHIVE": 3004,
    "OPENXML_ERR_SECURITY_LIMIT": 3005,
    "OPENXML_ERR_ENCRYPTED_PACKAGE": 3006,
    "OPENXML_ERR_CANCELLED": 4001,
    "OPENXML_ERR_DOC_QUARANTINED": 5001,
    "OPENXML_ERR_PUBLISH_UNCERTAIN": 6001,
    "OPENXML_ERR_PUBLISH_IO": 6002,
}

ERROR_CATEGORIES: dict[int, str] = {
    0: "SUCCESS",
    1: "INPUT_REJECT",
    2: "CAPABILITY",
    3: "WRITE_CONFLICT",
    4: "STALE_REF",
    5: "RESOURCE_LIMIT",
    6: "SECURITY_DENY",
    7: "CANCELLED",
    8: "RECOVERY_FAIL",
    9: "PUBLISH_STATE",
}

ENUMS: dict[str, dict[str, int]] = {
    "PayloadClass": {'A_FLAT_COMMAND': 0, 'B_FLAT_NODE_POOL': 1, 'FAST_PATH_MATRIX': 2, 'C_ARENA_RESULT': 3},
    "ValueKind": {'OBJECT': 0, 'ARRAY': 1, 'TEXT': 2, 'INTEGER': 3, 'NUMBER': 4, 'BOOL': 5, 'NIL': 6},
    "WordActionInspectText": {'STORIES': 0, 'RUNS': 1},
    "WordActionManageHyperlinks": {'ADD_EXTERNAL': 0, 'ADD_INTERNAL': 1, 'LIST': 2, 'UPDATE_ANCHOR': 3},
    "WordActionSetCustomProperty": {'SET': 0, 'GET': 1},
    "WordActionConfigureSection": {'GET': 0, 'SET_FINAL': 1, 'ADD_BREAK': 2},
    "WordActionManageComments": {'LIST': 0, 'REPLY': 1, 'SET_DONE': 2, 'RESOLVE': 3, 'EDIT': 4, 'DELETE': 5},
    "WordActionManageRevisions": {'LIST': 0, 'ACCEPT_ALL': 1, 'REJECT_ALL': 2, 'ACCEPT_ONE': 3, 'REJECT_ONE': 4, 'ACCEPT_SELECTED': 5, 'REJECT_SELECTED': 6},
    "WordActionManageCustomXml": {'ADD': 0, 'LIST': 1},
    "WordActionExtractImages": {'LIST': 0, 'EXTRACT': 1},
    "WordActionManageNotes": {'ADD': 0, 'UPDATE': 1, 'DELETE': 2},
    "SheetActionStreamRead": {'READ': 0, 'LIST_SHEETS': 1},
    "SheetActionManageDefinedNames": {'DEFINE': 0, 'RESOLVE': 1},
    "SheetActionInspectFormula": {'PRECEDENTS': 0, 'DEPENDENTS': 1, 'SPILL_INFO': 2, 'A1_TO_R1C1': 3, 'R1C1_TO_A1': 4},
    "SheetProtectionScope": {'SHEET': 0, 'WORKBOOK': 1},
    "SheetValidationKind": {'LIST': 0, 'WHOLE': 1, 'DECIMAL': 2, 'DATE': 3, 'TIME': 4, 'TEXT_LENGTH': 5, 'CUSTOM': 6},
    "SheetActionProtectSheet": {'PROTECT': 0, 'UNPROTECT': 1},
    "SheetActionManageNotes": {'ADD': 0, 'UPDATE': 1, 'GET': 2, 'LIST': 3, 'DELETE': 4},
    "SheetActionManageThreadedComments": {'ADD': 0, 'REPLY': 1, 'LIST': 2, 'SET_DONE': 3},
    "SheetActionExtractImages": {'LIST': 0, 'EXTRACT': 1},
    "DeckActionSetShapeZorder": {'BRING_TO_FRONT': 0, 'SEND_TO_BACK': 1, 'BRING_FORWARD': 2, 'SEND_BACKWARD': 3},
    "DeckActionExtractImages": {'LIST': 0, 'EXTRACT': 1},
    "DeckActionManageSlideNotes": {'SET': 0, 'GET': 1},
    "DeckActionManageComments": {'ADD': 0, 'REPLY': 1, 'LIST': 2, 'DELETE': 3},
    "DeckActionEditSmartArt": {'UPDATE_TEXT': 0, 'SET_COLOR': 1, 'ADD_NODE': 2, 'DELETE_NODE': 3, 'CREATE': 4},
    "DeckAvMediaKind": {'AUDIO': 0, 'VIDEO': 1},
    "Session": {'PACKAGE': 0, 'FRAGMENT': 1},
    "StageFormat": {'ZIP': 0, 'FLAT': 1, 'SNAPSHOT': 2},
    "PublishOutcome": {'NOT_PUBLISHED': 0, 'PUBLISHED': 1, 'UNCERTAIN': 2},
    "DocState": {'READY': 0, 'EDITING': 1, 'PENDING': 2, 'PUBLISHING': 3, 'RESTORING': 4, 'QUARANTINED': 5},
    "ChangeScope": {'NONE': 0, 'PARTS': 1, 'DOCUMENT': 2},
    "ChangeKind": {'UNKNOWN': 0, 'APPEARANCE': 1, 'STYLES': 2, 'THEME': 3, 'MASTER': 4, 'NUMBERING': 5, 'RELATIONSHIPS': 6, 'MEDIA': 7, 'STRUCTURE': 8, 'CONTENT': 9},
    "ValidationCode": {'NONE': 0, 'MISSING_ATTRIBUTE': 1, 'BAD_VALUE': 2, 'MISSING_CHILD': 3, 'DUPLICATE_CHILD': 4, 'OUT_OF_ORDER': 5, 'BAD_ROOT': 6},
    "ErrorPhase": {'PREFLIGHT': 0, 'EXECUTION': 1, 'VALIDATION': 2, 'PUBLICATION': 3},
    "Budget": {'SHARED_BASELINE': 0, 'PRIVATE_CHUNKS': 1, 'UNDO': 2, 'STAGING': 3, 'DECOMPRESS': 4, 'PINNED_VIEWS': 5, 'BLOB_LEASES': 6},
    "OmmlNodeKind": {'ROOT': 0, 'RUN': 1, 'FRAC': 2, 'RAD': 3, 'SUP': 4, 'SUB': 5, 'MATRIX': 6, 'DELIMITER': 7, 'NARY': 8, 'SUB_SUP': 9, 'LIM_LOW': 10, 'LIM_UPP': 11, 'GROUP': 12},
    "OmmlSlotRole": {'NONE': 0, 'BODY': 1, 'NUM': 2, 'DEN': 3, 'RAD_E': 4, 'BASE': 5, 'SUP': 6, 'SUB': 7, 'DEG': 8, 'LIM': 9},
    "OmmlFracType": {'BAR': 0, 'SKEWED': 1, 'LINEAR': 2, 'NO_BAR': 3},
    "OmmlScriptStyle": {'NORMAL': 0, 'BOLD': 1, 'ITALIC': 2, 'BOLD_ITALIC': 3},
    "OmmlDisplayMode": {'INLINE': 0, 'DISPLAY': 1},
    "CellValueKind": {'BLANK': 0, 'NUMBER': 1, 'TEXT': 2, 'BOOL': 3, 'FORMULA': 4, 'ERROR': 5},
    "SheetErrorCode": {'NONE': 0, 'NULL_VALUE': 1, 'DIV_ZERO': 2, 'VALUE': 3, 'REF': 4, 'NAME': 5, 'NUM': 6, 'NA': 7},
    "InsertPos": {'BEFORE': 0, 'AFTER': 1, 'AT_OFFSET': 2},
    "MergeConflictPolicy": {'REJECT': 0, 'EXPAND': 1, 'SPLIT': 2},
    "MatrixExecMode": {'ATOMIC': 0, 'INCREMENTAL': 1, 'DRY_RUN': 2},
    "CalcTrigger": {'INHERIT': 0, 'MANUAL': 1, 'AUTO': 2},
    "DurableUidScheme": {'NONE': 0, 'WORD_PARA_ID_HEX8': 1, 'UUID_V4_BINARY': 2, 'HASH_BLAKE3_128': 3},
    "SheetStreamStringMode": {'INLINE': 0, 'SHARED_BOUNDED': 1, 'SHARED_SINGLE_COLUMN': 2, 'SHARED_SPILL': 3},
    "SheetStreamStep": {'ROW': 0, 'EOF': 1},
    "SlideStreamStep": {'SLIDE': 0, 'EOF': 1},
    "SlideStreamShapeKind": {'SHAPE': 0, 'GROUP': 1, 'IMAGE': 2, 'CONNECTOR': 3, 'GRAPHIC_FRAME': 4, 'CONTENT_PART': 5},
    "SheetRenderSourceLayer": {'DEFAULT': 0, 'THEME': 1, 'CELL_STYLE_XF': 2, 'CELL_XF': 3, 'DIRECT': 4},
    "SheetRenderResourceKind": {'UNKNOWN': 0, 'IMAGE': 1, 'DRAWING': 2, 'CHART': 3, 'COMMENT': 4, 'THREADED_COMMENT': 5, 'EXTERNAL_LINK': 6, 'OTHER': 7},
    "SheetRenderAlignH": {'GENERAL': 0, 'LEFT': 1, 'CENTER': 2, 'RIGHT': 3, 'FILL': 4, 'JUSTIFY': 5, 'CENTER_CONTINUOUS': 6, 'DISTRIBUTED': 7},
    "SheetRenderAlignV": {'BOTTOM': 0, 'TOP': 1, 'CENTER': 2, 'JUSTIFY': 3, 'DISTRIBUTED': 4},
    "DeckRenderSourceLayer": {'DEFAULT': 0, 'THEME': 1, 'MASTER': 2, 'LAYOUT': 3, 'DIRECT': 4},
    "DeckRenderShapeKind": {'SHAPE': 0, 'GROUP': 1, 'IMAGE': 2, 'CONNECTOR': 3, 'TABLE': 4, 'CHART': 5, 'OLE': 6, 'CONTENT_PART': 7},
    "DeckRenderResourceKind": {'UNKNOWN': 0, 'IMAGE': 1, 'SVG': 2, 'CHART': 3, 'OLE': 4, 'MEDIA': 5, 'OTHER': 6},
    "WordStoryScope": {'BODY': 0, 'HEADER': 1, 'FOOTER': 2, 'FOOTNOTE': 3, 'ENDNOTE': 4, 'COMMENT': 5},
    "WordStoryStep": {'PARAGRAPH': 0, 'EOF': 1, 'WINDOW_END': 2},
    "WordRenderSourceLayer": {'APP_DEFAULT': 0, 'DOC_DEFAULT': 1, 'TABLE': 2, 'NUMBERING': 3, 'PARA_STYLE': 4, 'CHAR_STYLE': 5, 'DIRECT': 6},
    "WordRenderStyleKind": {'PARAGRAPH': 0, 'CHARACTER': 1, 'TABLE': 2, 'NUMBERING': 3, 'UNKNOWN': 4},
    "WordRenderAlign": {'LEFT': 0, 'CENTER': 1, 'RIGHT': 2, 'BOTH': 3, 'DISTRIBUTE': 4, 'UNKNOWN': 5},
    "WordRenderResourceKind": {'UNKNOWN': 0, 'IMAGE': 1, 'SVG': 2, 'CHART': 3, 'OLE': 4, 'SHAPE': 5, 'OTHER': 6},
    "WordRenderHeaderSlot": {'DEFAULT_HEADER': 0, 'FIRST_HEADER': 1, 'EVEN_HEADER': 2, 'DEFAULT_FOOTER': 3, 'FIRST_FOOTER': 4, 'EVEN_FOOTER': 5},
    "SessionAttachMode": {'TAKE': 0, 'ATTACH': 1},
    "LiveHostKind": {'GENERIC': 0, 'OFFICE_JS': 1, 'WPS_JSAPI': 2, 'UNO': 3, 'ONLYOFFICE': 4},
    "LivePatchKind": {'NONE': 0, 'REPLACE_FRAGMENT_FLAT_OPC': 1, 'REPLACE_XML_PARTS': 2, 'RELOAD_DOCUMENT': 3},
    "LiveEventKind": {'ATTACHED': 0, 'FENCE_UPDATED': 1, 'COMMITTED': 2, 'PATCH_APPLIED': 3, 'DETACHED': 4, 'PERMS_RESTRICTED': 5},
}

# Fixed 64-bit little-endian ABI structures (exact offset match with abi_layout_x64_*.json).
class C_openxml_hdr(ctypes.Structure):
    _fields_ = [
        ("struct_size", ctypes.c_uint32),
        ("abi_minor", ctypes.c_uint16),
        ("flags", ctypes.c_uint16),
    ]

class C_openxml_str(ctypes.Structure):
    _fields_ = [
        ("ptr", ctypes.c_uint64),
        ("byte_len", ctypes.c_uint32),
        ("reserved", ctypes.c_uint32),
    ]

class C_openxml_slice(ctypes.Structure):
    _fields_ = [
        ("ptr", ctypes.c_uint64),
        ("len", ctypes.c_uint32),
        ("elem_stride", ctypes.c_uint32),
    ]

class C_openxml_operation_info(ctypes.Structure):
    _fields_ = [
        ("op_key", C_openxml_str),
        ("partition", C_openxml_str),
        ("legacy_name", C_openxml_str),
        ("wire_name", C_openxml_str),
        ("request_type", C_openxml_str),
        ("op_id", ctypes.c_uint32),
        ("request_size", ctypes.c_uint32),
        ("payload_class", ctypes.c_uint8),
        ("mutates", ctypes.c_uint8),
        ("available", ctypes.c_uint8),
        ("min_abi_minor", ctypes.c_uint8),
        ("request_min_size", ctypes.c_uint32),
    ]

class C_openxml_bounds(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("left_emu", ctypes.c_int64),
        ("top_emu", ctypes.c_int64),
        ("width_emu", ctypes.c_int64),
        ("height_emu", ctypes.c_int64),
    ]

class C_openxml_value_node(ctypes.Structure):
    _fields_ = [
        ("integer_value", ctypes.c_int64),
        ("number_value", ctypes.c_double),
        ("parent_idx", ctypes.c_uint32),
        ("key_offset", ctypes.c_uint32),
        ("key_len", ctypes.c_uint32),
        ("text_offset", ctypes.c_uint32),
        ("text_len", ctypes.c_uint32),
        ("kind", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8),
        ("flags", ctypes.c_uint16),
    ]

class C_openxml_value_tree(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("nodes", C_openxml_slice),
        ("utf8_pool", C_openxml_str),
    ]

class C_openxml_result_view(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("revision", ctypes.c_uint64),
        ("nodes", C_openxml_slice),
        ("utf8_pool", C_openxml_str),
    ]

class C_openxml_publish_key(ctypes.Structure):
    _fields_ = [
        ("principal_id", C_openxml_str),
        ("session_epoch", ctypes.c_uint64),
        ("client_idempotency_key", C_openxml_str),
    ]

class C_openxml_publish_receipt(ctypes.Structure):
    _fields_ = [
        ("revision", ctypes.c_uint64),
        ("written", ctypes.c_uint64),
        ("outcome", ctypes.c_uint32),
        ("replayed", ctypes.c_uint32),
    ]

class C_openxml_validation_report(ctypes.Structure):
    _fields_ = [
        ("historical", ctypes.c_uint64),
        ("current", ctypes.c_uint64),
        ("introduced", ctypes.c_uint64),
        ("reported", ctypes.c_uint32),
        ("truncated", ctypes.c_uint32),
    ]

class C_openxml_validation_issue(ctypes.Structure):
    _fields_ = [
        ("path_id", ctypes.c_uint64),
        ("code", ctypes.c_uint32),
        ("part_index", ctypes.c_uint32),
        ("occurrence", ctypes.c_uint32),
        ("introduced", ctypes.c_uint32),
    ]

class C_openxml_borrow(ctypes.Structure):
    _fields_ = [
        ("root", ctypes.c_uint64),
        ("revision", ctypes.c_uint64),
    ]

class C_openxml_view_pins(ctypes.Structure):
    _fields_ = [
        ("count", ctypes.c_uint64),
        ("oldest_active_view_id", ctypes.c_uint64),
        ("oldest_revision", ctypes.c_uint64),
        ("revision_lag", ctypes.c_uint64),
    ]

class C_openxml_change_set(ctypes.Structure):
    _fields_ = [
        ("root", ctypes.c_uint64),
        ("base_revision", ctypes.c_uint64),
        ("revision", ctypes.c_uint64),
        ("scope", ctypes.c_uint32),
        ("count", ctypes.c_uint32),
        ("reported", ctypes.c_uint32),
        ("truncated", ctypes.c_uint32),
    ]

class C_openxml_part_change(ctypes.Structure):
    _fields_ = [
        ("uri", C_openxml_str),
        ("generation", ctypes.c_uint64),
        ("kind", ctypes.c_uint32),
        ("reserved", ctypes.c_uint32),
    ]

class C_openxml_error_detail(ctypes.Structure):
    _fields_ = [
        ("path", C_openxml_str),
        ("code", ctypes.c_int32),
        ("op_id", ctypes.c_uint32),
        ("category", ctypes.c_uint32),
        ("phase", ctypes.c_uint8),
        ("retryable", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 2),
    ]

class C_openxml_durable_uid(ctypes.Structure):
    _fields_ = [
        ("lo", ctypes.c_uint64),
        ("hi", ctypes.c_uint64),
        ("scheme", ctypes.c_uint32),
        ("reserved", ctypes.c_uint32),
    ]

class C_openxml_env_options(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("shared_baseline", ctypes.c_uint64),
        ("private_chunks", ctypes.c_uint64),
        ("undo", ctypes.c_uint64),
        ("staging", ctypes.c_uint64),
        ("decompress", ctypes.c_uint64),
        ("pinned_views", ctypes.c_uint64),
        ("blob_leases", ctypes.c_uint64),
        ("flight_recorder_hook", ctypes.c_uint64),
        ("flight_recorder_context", ctypes.c_uint64),
    ]

class C_openxml_open_options(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("session", ctypes.c_uint32),
        ("reserved", ctypes.c_uint32),
        ("password_provider", ctypes.c_uint64),
        ("password_context", ctypes.c_uint64),
    ]

class C_openxml_doc_info(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("revision", ctypes.c_uint64),
        ("part_count", ctypes.c_uint32),
        ("session", ctypes.c_uint32),
        ("has_digital_signatures", ctypes.c_uint8),
        ("encrypted", ctypes.c_uint8),
        ("reserved_flags", ctypes.c_uint16),
        ("reserved", ctypes.c_uint32),
        ("document_uid", C_openxml_durable_uid),
    ]

class C_openxml_word_writer_options(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("flags_reserved", ctypes.c_uint64),
    ]

class C_openxml_sheet_stream_writer_options(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("string_mode", ctypes.c_uint32),
        ("compression_level", ctypes.c_int32),
        ("shared_column_col0", ctypes.c_uint32),
        ("reserved_flags", ctypes.c_uint32),
        ("temp_dir", C_openxml_str),
        ("max_zip_bytes", ctypes.c_uint64),
        ("max_part_bytes", ctypes.c_uint64),
        ("max_shared_string_bytes", ctypes.c_uint64),
        ("max_shared_string_count", ctypes.c_uint64),
        ("max_temp_bytes", ctypes.c_uint64),
        ("max_row_bytes", ctypes.c_uint64),
        ("max_cells_per_row", ctypes.c_uint32),
        ("reserved_tail", ctypes.c_uint32),
    ]

class C_openxml_sheet_stream_reader_options(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("temp_dir", C_openxml_str),
        ("max_zip_bytes", ctypes.c_uint64),
        ("max_part_bytes", ctypes.c_uint64),
        ("max_row_bytes", ctypes.c_uint64),
        ("max_shared_string_bytes", ctypes.c_uint64),
        ("max_shared_string_count", ctypes.c_uint64),
        ("max_cells_per_row", ctypes.c_uint32),
        ("start_row0", ctypes.c_uint32),
        ("max_rows", ctypes.c_uint32),
        ("reserved_tail", ctypes.c_uint32),
    ]

class C_openxml_slide_reader_options(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("max_zip_bytes", ctypes.c_uint64),
        ("max_slide_index_bytes", ctypes.c_uint64),
        ("max_relationship_bytes", ctypes.c_uint64),
        ("max_slide_bytes", ctypes.c_uint64),
        ("max_notes_bytes", ctypes.c_uint64),
        ("start_slide0", ctypes.c_uint32),
        ("max_slides", ctypes.c_uint32),
        ("include_notes", ctypes.c_uint8),
        ("reserved_flags", ctypes.c_uint8),
        ("reserved_pad", ctypes.c_uint16),
        ("reserved_tail", ctypes.c_uint32),
    ]

class C_openxml_slide_stream_shape(ctypes.Structure):
    _fields_ = [
        ("name", C_openxml_str),
        ("id", ctypes.c_uint32),
        ("kind", ctypes.c_uint32),
        ("group_depth", ctypes.c_uint32),
        ("first_paragraph", ctypes.c_uint32),
        ("paragraph_count", ctypes.c_uint32),
        ("reserved", ctypes.c_uint32),
    ]

class C_openxml_slide_stream_page(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("part_uri", C_openxml_str),
        ("name", C_openxml_str),
        ("notes", C_openxml_str),
        ("shapes", C_openxml_slice),
        ("paragraphs", C_openxml_slice),
        ("slide_index0", ctypes.c_uint32),
        ("slide_id", ctypes.c_uint32),
        ("reserved_tail", ctypes.c_uint64),
    ]

class C_openxml_slide_reader_stats(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slides_read", ctypes.c_uint64),
        ("slides_total", ctypes.c_uint64),
        ("shapes_read", ctypes.c_uint64),
        ("zip_bytes", ctypes.c_uint64),
        ("uncompressed_bytes", ctypes.c_uint64),
        ("peak_slide_bytes", ctypes.c_uint64),
        ("reserved_tail", ctypes.c_uint64),
    ]

class C_openxml_word_story_reader_options(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("part_uri", C_openxml_str),
        ("max_zip_bytes", ctypes.c_uint64),
        ("max_relationship_bytes", ctypes.c_uint64),
        ("max_part_bytes", ctypes.c_uint64),
        ("max_paragraph_group_bytes", ctypes.c_uint64),
        ("offset", ctypes.c_uint64),
        ("limit", ctypes.c_uint32),
        ("part_index", ctypes.c_uint32),
        ("scope", ctypes.c_uint32),
        ("reserved_tail", ctypes.c_uint32),
    ]

class C_openxml_word_story_paragraph(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("part_uri", C_openxml_str),
        ("paragraph_id", C_openxml_str),
        ("record_id", C_openxml_str),
        ("text", C_openxml_str),
        ("ordinal", ctypes.c_uint64),
        ("table_depth", ctypes.c_uint32),
        ("textbox_depth", ctypes.c_uint32),
        ("scope", ctypes.c_uint32),
        ("reserved_tail", ctypes.c_uint32),
    ]

class C_openxml_word_story_reader_stats(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("paragraphs_read", ctypes.c_uint64),
        ("paragraphs_scanned", ctypes.c_uint64),
        ("zip_bytes", ctypes.c_uint64),
        ("declared_bytes", ctypes.c_uint64),
        ("inflated_bytes", ctypes.c_uint64),
        ("peak_parser_bytes", ctypes.c_uint64),
        ("part_uri", C_openxml_str),
        ("scope", ctypes.c_uint32),
        ("reserved_tail", ctypes.c_uint32),
    ]

class C_openxml_sheet_stream_cell(ctypes.Structure):
    _fields_ = [
        ("text", C_openxml_str),
        ("number_value", ctypes.c_double),
        ("cell_col0", ctypes.c_uint32),
        ("kind", ctypes.c_uint8),
        ("bool_value", ctypes.c_uint8),
        ("error_code", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8),
    ]

class C_openxml_sheet_stream_row(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("cells", C_openxml_slice),
        ("index_row0", ctypes.c_uint32),
        ("reserved", ctypes.c_uint32),
    ]

class C_openxml_sheet_stream_stats(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("rows_processed", ctypes.c_uint64),
        ("cells_processed", ctypes.c_uint64),
        ("zip_bytes", ctypes.c_uint64),
        ("uncompressed_bytes", ctypes.c_uint64),
        ("shared_string_count", ctypes.c_uint64),
        ("shared_string_bytes", ctypes.c_uint64),
        ("temp_spill_bytes", ctypes.c_uint64),
        ("sheet_count", ctypes.c_uint32),
        ("spilled_to_disk", ctypes.c_uint8),
        ("reserved_pad", ctypes.c_uint8),
        ("reserved_pad2", ctypes.c_uint16),
    ]

class C_openxml_sheet_render_query(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("start_row0", ctypes.c_uint32),
        ("max_rows", ctypes.c_uint32),
        ("start_col0", ctypes.c_uint32),
        ("max_cols", ctypes.c_uint32),
        ("include_print", ctypes.c_uint8),
        ("include_resources", ctypes.c_uint8),
        ("reserved_pad", ctypes.c_uint16),
        ("reserved_tail", ctypes.c_uint32),
    ]

class C_openxml_sheet_render_row_metric(ctypes.Structure):
    _fields_ = [
        ("index_row0", ctypes.c_uint32),
        ("height_pt100", ctypes.c_int32),
        ("style_xf_id", ctypes.c_uint32),
        ("hidden", ctypes.c_uint8),
        ("collapsed", ctypes.c_uint8),
        ("custom_metric", ctypes.c_uint8),
        ("outline_level", ctypes.c_uint8),
    ]

class C_openxml_sheet_render_col_metric(ctypes.Structure):
    _fields_ = [
        ("min_col0", ctypes.c_uint32),
        ("max_col0", ctypes.c_uint32),
        ("width_pt100", ctypes.c_int32),
        ("style_xf_id", ctypes.c_uint32),
        ("hidden", ctypes.c_uint8),
        ("collapsed", ctypes.c_uint8),
        ("custom_metric", ctypes.c_uint8),
        ("outline_level", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_sheet_render_merge_range(ctypes.Structure):
    _fields_ = [
        ("start_row0", ctypes.c_uint32),
        ("start_col0", ctypes.c_uint32),
        ("row_count", ctypes.c_uint32),
        ("col_count", ctypes.c_uint32),
    ]

class C_openxml_sheet_render_layout_view(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 3),
        ("sheet_name", C_openxml_str),
        ("sheet_uri", C_openxml_str),
        ("rows", C_openxml_slice),
        ("cols", C_openxml_slice),
        ("merges", C_openxml_slice),
        ("revision", ctypes.c_uint64),
        ("row_count", ctypes.c_uint32),
        ("col_count", ctypes.c_uint32),
        ("frozen_rows", ctypes.c_uint32),
        ("frozen_cols", ctypes.c_uint32),
        ("default_row_height_pt100", ctypes.c_int32),
        ("default_col_width_pt100", ctypes.c_int32),
        ("scale_pct100k", ctypes.c_int32),
        ("fit_pages_wide", ctypes.c_uint32),
        ("fit_pages_tall", ctypes.c_uint32),
        ("sheet_index", ctypes.c_uint32),
        ("show_gridlines", ctypes.c_uint8),
        ("right_to_left", ctypes.c_uint8),
        ("landscape", ctypes.c_uint8),
        ("fit_to_page", ctypes.c_uint8),
        ("reserved_tail", ctypes.c_uint32),
    ]

class C_openxml_sheet_render_theme_color(ctypes.Structure):
    _fields_ = [
        ("name", C_openxml_str),
        ("slot_index", ctypes.c_uint32),
        ("base_rgba8", ctypes.c_uint32),
    ]

class C_openxml_sheet_render_style_entry(ctypes.Structure):
    _fields_ = [
        ("font_name", C_openxml_str),
        ("num_fmt_code", C_openxml_str),
        ("xf_id", ctypes.c_uint32),
        ("font_id", ctypes.c_uint32),
        ("fill_id", ctypes.c_uint32),
        ("border_id", ctypes.c_uint32),
        ("num_fmt_id", ctypes.c_uint32),
        ("cell_style_xf_id", ctypes.c_uint32),
        ("source_layer", ctypes.c_uint32),
        ("font_size_pt100", ctypes.c_int32),
        ("font_rgba8", ctypes.c_uint32),
        ("fill_rgba8", ctypes.c_uint32),
        ("border_rgba8", ctypes.c_uint32),
        ("font_theme_index", ctypes.c_int32),
        ("fill_theme_index", ctypes.c_int32),
        ("font_tint_pct100k", ctypes.c_int32),
        ("fill_tint_pct100k", ctypes.c_int32),
        ("bold", ctypes.c_uint8),
        ("italic", ctypes.c_uint8),
        ("underline", ctypes.c_uint8),
        ("strike", ctypes.c_uint8),
        ("wrap_text", ctypes.c_uint8),
        ("horizontal", ctypes.c_uint8),
        ("vertical", ctypes.c_uint8),
        ("has_fill", ctypes.c_uint8),
        ("has_border", ctypes.c_uint8),
        ("reserved_pad0", ctypes.c_uint8),
        ("reserved_pad1", ctypes.c_uint16),
    ]

class C_openxml_sheet_render_styles_view(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("theme_name", C_openxml_str),
        ("theme_uri", C_openxml_str),
        ("theme_colors", C_openxml_slice),
        ("styles", C_openxml_slice),
        ("revision", ctypes.c_uint64),
        ("theme_color_count", ctypes.c_uint32),
        ("style_count", ctypes.c_uint32),
    ]

class C_openxml_sheet_render_cell(ctypes.Structure):
    _fields_ = [
        ("text", C_openxml_str),
        ("formula", C_openxml_str),
        ("number_value", ctypes.c_double),
        ("cell_row0", ctypes.c_uint32),
        ("cell_col0", ctypes.c_uint32),
        ("style_xf_id", ctypes.c_uint32),
        ("kind", ctypes.c_uint8),
        ("bool_value", ctypes.c_uint8),
        ("error_code", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8),
    ]

class C_openxml_sheet_render_resource(ctypes.Structure):
    _fields_ = [
        ("rel_id", C_openxml_str),
        ("part_uri", C_openxml_str),
        ("content_type", C_openxml_str),
        ("anchor_ref", C_openxml_str),
        ("title", C_openxml_str),
        ("byte_size", ctypes.c_uint64),
        ("kind", ctypes.c_uint32),
        ("reserved", ctypes.c_uint32),
    ]

class C_openxml_sheet_render_values_view(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_name", C_openxml_str),
        ("sheet_uri", C_openxml_str),
        ("cells", C_openxml_slice),
        ("resources", C_openxml_slice),
        ("revision", ctypes.c_uint64),
        ("window_start_row0", ctypes.c_uint32),
        ("window_start_col0", ctypes.c_uint32),
        ("total_cells_in_sheet", ctypes.c_uint32),
        ("truncated", ctypes.c_uint8),
        ("reserved_pad0", ctypes.c_uint8),
        ("reserved_pad1", ctypes.c_uint16),
    ]

class C_openxml_deck_render_query(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("slide_index0", ctypes.c_uint32),
        ("include_tables", ctypes.c_uint8),
        ("include_charts", ctypes.c_uint8),
        ("include_resources", ctypes.c_uint8),
        ("include_notes", ctypes.c_uint8),
        ("reserved_tail", ctypes.c_uint64),
    ]

class C_openxml_deck_render_theme_color(ctypes.Structure):
    _fields_ = [
        ("name", C_openxml_str),
        ("slot_index", ctypes.c_uint32),
        ("base_rgba8", ctypes.c_uint32),
    ]

class C_openxml_deck_render_theme(ctypes.Structure):
    _fields_ = [
        ("theme_uri", C_openxml_str),
        ("theme_name", C_openxml_str),
        ("major_latin_font", C_openxml_str),
        ("major_ea_font", C_openxml_str),
        ("minor_latin_font", C_openxml_str),
        ("minor_ea_font", C_openxml_str),
        ("color_start", ctypes.c_uint32),
        ("color_count", ctypes.c_uint32),
    ]

class C_openxml_deck_render_master(ctypes.Structure):
    _fields_ = [
        ("master_uri", C_openxml_str),
        ("theme_uri", C_openxml_str),
        ("name", C_openxml_str),
        ("master_id", ctypes.c_uint32),
        ("theme_index", ctypes.c_uint32),
        ("bg_rgba8", ctypes.c_uint32),
        ("layout_count", ctypes.c_uint32),
        ("has_bg_fill", ctypes.c_uint8),
        ("reserved_pad0", ctypes.c_uint8),
        ("reserved_pad1", ctypes.c_uint16),
        ("reserved_tail", ctypes.c_uint32),
    ]

class C_openxml_deck_render_layout(ctypes.Structure):
    _fields_ = [
        ("layout_uri", C_openxml_str),
        ("master_uri", C_openxml_str),
        ("name", C_openxml_str),
        ("type_name", C_openxml_str),
        ("master_index", ctypes.c_uint32),
        ("bg_rgba8", ctypes.c_uint32),
        ("used_by_slides", ctypes.c_uint32),
        ("has_bg_fill", ctypes.c_uint8),
        ("reserved_pad0", ctypes.c_uint8),
        ("reserved_pad1", ctypes.c_uint16),
    ]

class C_openxml_deck_render_slide_summary(ctypes.Structure):
    _fields_ = [
        ("slide_uri", C_openxml_str),
        ("layout_uri", C_openxml_str),
        ("master_uri", C_openxml_str),
        ("theme_uri", C_openxml_str),
        ("name", C_openxml_str),
        ("slide_index0", ctypes.c_uint32),
        ("slide_id", ctypes.c_uint32),
        ("layout_index", ctypes.c_uint32),
        ("master_index", ctypes.c_uint32),
        ("theme_index", ctypes.c_uint32),
        ("hidden", ctypes.c_uint8),
        ("has_notes", ctypes.c_uint8),
        ("reserved_pad", ctypes.c_uint16),
    ]

class C_openxml_deck_render_presentation_view(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("themes", C_openxml_slice),
        ("theme_colors", C_openxml_slice),
        ("masters", C_openxml_slice),
        ("layouts", C_openxml_slice),
        ("slides", C_openxml_slice),
        ("revision", ctypes.c_uint64),
        ("slide_width_emu", ctypes.c_int64),
        ("slide_height_emu", ctypes.c_int64),
        ("slide_count", ctypes.c_uint32),
        ("master_count", ctypes.c_uint32),
        ("layout_count", ctypes.c_uint32),
        ("theme_count", ctypes.c_uint32),
    ]

class C_openxml_deck_render_shape(ctypes.Structure):
    _fields_ = [
        ("name", C_openxml_str),
        ("preset_geom", C_openxml_str),
        ("placeholder_type", C_openxml_str),
        ("x_emu", ctypes.c_int64),
        ("y_emu", ctypes.c_int64),
        ("cx_emu", ctypes.c_int64),
        ("cy_emu", ctypes.c_int64),
        ("line_width_emu", ctypes.c_int64),
        ("id", ctypes.c_uint32),
        ("parent_shape_id", ctypes.c_uint32),
        ("kind", ctypes.c_uint32),
        ("group_depth", ctypes.c_uint32),
        ("placeholder_idx", ctypes.c_int32),
        ("rotation_60k", ctypes.c_int32),
        ("fill_rgba8", ctypes.c_uint32),
        ("fill_source_layer", ctypes.c_uint32),
        ("line_rgba8", ctypes.c_uint32),
        ("first_paragraph", ctypes.c_uint32),
        ("paragraph_count", ctypes.c_uint32),
        ("table_index", ctypes.c_uint32),
        ("chart_index", ctypes.c_uint32),
        ("resource_index", ctypes.c_uint32),
        ("crop_l_pct100k", ctypes.c_int32),
        ("crop_t_pct100k", ctypes.c_int32),
        ("crop_r_pct100k", ctypes.c_int32),
        ("crop_b_pct100k", ctypes.c_int32),
        ("has_fill", ctypes.c_uint8),
        ("has_line", ctypes.c_uint8),
        ("flip_h", ctypes.c_uint8),
        ("flip_v", ctypes.c_uint8),
        ("hidden", ctypes.c_uint8),
        ("reserved_pad0", ctypes.c_uint8),
        ("reserved_pad1", ctypes.c_uint16),
    ]

class C_openxml_deck_render_paragraph(ctypes.Structure):
    _fields_ = [
        ("bullet_char", C_openxml_str),
        ("align", C_openxml_str),
        ("level", ctypes.c_uint32),
        ("first_run", ctypes.c_uint32),
        ("run_count", ctypes.c_uint32),
        ("reserved", ctypes.c_uint32),
    ]

class C_openxml_deck_render_run(ctypes.Structure):
    _fields_ = [
        ("text", C_openxml_str),
        ("font_name", C_openxml_str),
        ("font_size_pt100", ctypes.c_int32),
        ("color_rgba8", ctypes.c_uint32),
        ("color_source_layer", ctypes.c_uint32),
        ("bold", ctypes.c_uint8),
        ("italic", ctypes.c_uint8),
        ("underline", ctypes.c_uint8),
        ("strike", ctypes.c_uint8),
    ]

class C_openxml_deck_render_table(ctypes.Structure):
    _fields_ = [
        ("shape_id", ctypes.c_uint32),
        ("row_count", ctypes.c_uint32),
        ("col_count", ctypes.c_uint32),
        ("first_cell", ctypes.c_uint32),
        ("cell_count", ctypes.c_uint32),
        ("reserved", ctypes.c_uint32),
    ]

class C_openxml_deck_render_table_cell(ctypes.Structure):
    _fields_ = [
        ("text", C_openxml_str),
        ("row0", ctypes.c_uint32),
        ("col0", ctypes.c_uint32),
        ("row_span", ctypes.c_uint32),
        ("col_span", ctypes.c_uint32),
        ("fill_rgba8", ctypes.c_uint32),
        ("text_rgba8", ctypes.c_uint32),
        ("has_fill", ctypes.c_uint8),
        ("bold", ctypes.c_uint8),
        ("v_merged", ctypes.c_uint8),
        ("h_merged", ctypes.c_uint8),
        ("reserved_tail", ctypes.c_uint32),
    ]

class C_openxml_deck_render_chart(ctypes.Structure):
    _fields_ = [
        ("chart_uri", C_openxml_str),
        ("chart_type", C_openxml_str),
        ("title", C_openxml_str),
        ("legend", C_openxml_str),
        ("value_axis_format", C_openxml_str),
        ("shape_id", ctypes.c_uint32),
        ("first_category", ctypes.c_uint32),
        ("category_count", ctypes.c_uint32),
        ("first_series", ctypes.c_uint32),
        ("series_count", ctypes.c_uint32),
        ("show_value_labels", ctypes.c_uint8),
        ("reserved_pad0", ctypes.c_uint8),
        ("reserved_pad1", ctypes.c_uint16),
    ]

class C_openxml_deck_render_chart_series(ctypes.Structure):
    _fields_ = [
        ("name", C_openxml_str),
        ("first_value", ctypes.c_uint32),
        ("value_count", ctypes.c_uint32),
    ]

class C_openxml_deck_render_resource(ctypes.Structure):
    _fields_ = [
        ("part_uri", C_openxml_str),
        ("rel_id", C_openxml_str),
        ("svg_part_uri", C_openxml_str),
        ("shape_id", ctypes.c_uint32),
        ("kind", ctypes.c_uint32),
    ]

class C_openxml_deck_render_slide_view(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 3),
        ("slide_uri", C_openxml_str),
        ("layout_uri", C_openxml_str),
        ("master_uri", C_openxml_str),
        ("theme_uri", C_openxml_str),
        ("name", C_openxml_str),
        ("notes", C_openxml_str),
        ("bg_image_uri", C_openxml_str),
        ("shapes", C_openxml_slice),
        ("paragraphs", C_openxml_slice),
        ("runs", C_openxml_slice),
        ("tables", C_openxml_slice),
        ("table_cells", C_openxml_slice),
        ("charts", C_openxml_slice),
        ("chart_series", C_openxml_slice),
        ("chart_categories", C_openxml_slice),
        ("chart_values", C_openxml_slice),
        ("resources", C_openxml_slice),
        ("revision", ctypes.c_uint64),
        ("slide_width_emu", ctypes.c_int64),
        ("slide_height_emu", ctypes.c_int64),
        ("slide_index0", ctypes.c_uint32),
        ("slide_id", ctypes.c_uint32),
        ("bg_rgba8", ctypes.c_uint32),
        ("bg_source_layer", ctypes.c_uint32),
        ("hidden", ctypes.c_uint8),
        ("has_bg_fill", ctypes.c_uint8),
        ("reserved_pad", ctypes.c_uint16),
        ("reserved_tail", ctypes.c_uint32),
    ]

class C_openxml_word_render_query(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("part_uri", C_openxml_str),
        ("start_block0", ctypes.c_uint32),
        ("max_blocks", ctypes.c_uint32),
        ("section_index0", ctypes.c_uint32),
        ("story_scope", ctypes.c_uint32),
        ("include_headers_footers", ctypes.c_uint8),
        ("include_theme", ctypes.c_uint8),
        ("resolve_theme_rgba", ctypes.c_uint8),
        ("include_table_paragraphs", ctypes.c_uint8),
        ("reserved_tail", ctypes.c_uint32),
    ]

class C_openxml_word_render_theme_color(ctypes.Structure):
    _fields_ = [
        ("name", C_openxml_str),
        ("slot_index", ctypes.c_uint32),
        ("base_rgba8", ctypes.c_uint32),
    ]

class C_openxml_word_render_style_entry(ctypes.Structure):
    _fields_ = [
        ("style_id", C_openxml_str),
        ("name", C_openxml_str),
        ("based_on", C_openxml_str),
        ("next_style", C_openxml_str),
        ("source_style_id", C_openxml_str),
        ("font_family", C_openxml_str),
        ("east_asia_font", C_openxml_str),
        ("kind", ctypes.c_uint32),
        ("source_layer", ctypes.c_uint32),
        ("font_size_pt100", ctypes.c_int32),
        ("foreground_rgba8", ctypes.c_uint32),
        ("shading_rgba8", ctypes.c_uint32),
        ("alignment", ctypes.c_uint32),
        ("space_before_pt100", ctypes.c_int32),
        ("space_after_pt100", ctypes.c_int32),
        ("line_spacing_pt100", ctypes.c_int32),
        ("indent_left_pt100", ctypes.c_int32),
        ("indent_right_pt100", ctypes.c_int32),
        ("first_line_pt100", ctypes.c_int32),
        ("hanging_pt100", ctypes.c_int32),
        ("num_id", ctypes.c_uint32),
        ("ilvl", ctypes.c_uint32),
        ("outline_level", ctypes.c_uint32),
        ("is_default", ctypes.c_uint8),
        ("is_custom", ctypes.c_uint8),
        ("bold", ctypes.c_uint8),
        ("italic", ctypes.c_uint8),
        ("strike", ctypes.c_uint8),
        ("caps", ctypes.c_uint8),
        ("small_caps", ctypes.c_uint8),
        ("vanish", ctypes.c_uint8),
        ("has_foreground", ctypes.c_uint8),
        ("has_shading", ctypes.c_uint8),
        ("has_numbering", ctypes.c_uint8),
        ("keep_next", ctypes.c_uint8),
        ("keep_lines", ctypes.c_uint8),
        ("page_break_before", ctypes.c_uint8),
        ("cycle_detected", ctypes.c_uint8),
        ("chain_truncated", ctypes.c_uint8),
    ]

class C_openxml_word_render_styles_view(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("theme_name", C_openxml_str),
        ("theme_uri", C_openxml_str),
        ("major_latin_font", C_openxml_str),
        ("major_ea_font", C_openxml_str),
        ("minor_latin_font", C_openxml_str),
        ("minor_ea_font", C_openxml_str),
        ("default_font_family", C_openxml_str),
        ("default_east_asia_font", C_openxml_str),
        ("theme_colors", C_openxml_slice),
        ("styles", C_openxml_slice),
        ("revision", ctypes.c_uint64),
        ("default_font_size_pt100", ctypes.c_int32),
        ("default_foreground_rgba8", ctypes.c_uint32),
        ("default_space_after_pt100", ctypes.c_int32),
        ("default_line_spacing_pt100", ctypes.c_int32),
        ("theme_color_count", ctypes.c_uint32),
        ("style_count", ctypes.c_uint32),
    ]

class C_openxml_word_render_numbering_level(ctypes.Structure):
    _fields_ = [
        ("num_fmt", C_openxml_str),
        ("lvl_text", C_openxml_str),
        ("font_family", C_openxml_str),
        ("abstract_num_id", ctypes.c_uint32),
        ("num_id", ctypes.c_uint32),
        ("ilvl", ctypes.c_uint32),
        ("start", ctypes.c_uint32),
        ("indent_left_pt100", ctypes.c_int32),
        ("hanging_pt100", ctypes.c_int32),
        ("restart_level", ctypes.c_uint32),
        ("is_override", ctypes.c_uint8),
        ("reserved_pad0", ctypes.c_uint8),
        ("reserved_pad1", ctypes.c_uint16),
    ]

class C_openxml_word_render_numbering_def(ctypes.Structure):
    _fields_ = [
        ("num_id", ctypes.c_uint32),
        ("abstract_num_id", ctypes.c_uint32),
        ("first_level", ctypes.c_uint32),
        ("level_count", ctypes.c_uint32),
    ]

class C_openxml_word_render_numbering_item(ctypes.Structure):
    _fields_ = [
        ("block_id", C_openxml_str),
        ("style_id", C_openxml_str),
        ("rendered_label", C_openxml_str),
        ("num_fmt", C_openxml_str),
        ("lvl_text", C_openxml_str),
        ("para_index", ctypes.c_uint32),
        ("num_id", ctypes.c_uint32),
        ("abstract_num_id", ctypes.c_uint32),
        ("ilvl", ctypes.c_uint32),
        ("counter_value", ctypes.c_uint32),
        ("source_layer", ctypes.c_uint32),
        ("numbered", ctypes.c_uint8),
        ("suppressed", ctypes.c_uint8),
        ("reserved_pad0", ctypes.c_uint16),
        ("reserved_tail", ctypes.c_uint32),
    ]

class C_openxml_word_render_numbering_view(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("definitions", C_openxml_slice),
        ("levels", C_openxml_slice),
        ("items", C_openxml_slice),
        ("revision", ctypes.c_uint64),
        ("total_paragraphs", ctypes.c_uint32),
        ("total_numbered", ctypes.c_uint32),
    ]

class C_openxml_word_render_header_footer_ref(ctypes.Structure):
    _fields_ = [
        ("rel_id", C_openxml_str),
        ("part_uri", C_openxml_str),
        ("text", C_openxml_str),
        ("section_index", ctypes.c_uint32),
        ("slot", ctypes.c_uint32),
        ("present", ctypes.c_uint8),
        ("inherited", ctypes.c_uint8),
        ("has_page_field", ctypes.c_uint8),
        ("has_numpages_field", ctypes.c_uint8),
        ("reserved_tail", ctypes.c_uint32),
    ]

class C_openxml_word_render_section(ctypes.Structure):
    _fields_ = [
        ("break_type", C_openxml_str),
        ("v_align", C_openxml_str),
        ("doc_grid_type", C_openxml_str),
        ("page_width_emu", ctypes.c_int64),
        ("page_height_emu", ctypes.c_int64),
        ("margin_top_emu", ctypes.c_int64),
        ("margin_right_emu", ctypes.c_int64),
        ("margin_bottom_emu", ctypes.c_int64),
        ("margin_left_emu", ctypes.c_int64),
        ("margin_header_emu", ctypes.c_int64),
        ("margin_footer_emu", ctypes.c_int64),
        ("margin_gutter_emu", ctypes.c_int64),
        ("column_space_emu", ctypes.c_int64),
        ("section_index", ctypes.c_uint32),
        ("column_count", ctypes.c_uint32),
        ("page_num_start", ctypes.c_uint32),
        ("doc_grid_pitch_pt100", ctypes.c_int32),
        ("first_block_index", ctypes.c_uint32),
        ("block_count", ctypes.c_uint32),
        ("first_story_ref", ctypes.c_uint32),
        ("story_ref_count", ctypes.c_uint32),
        ("landscape", ctypes.c_uint8),
        ("different_first_page", ctypes.c_uint8),
        ("has_page_num_start", ctypes.c_uint8),
        ("has_margins", ctypes.c_uint8),
        ("reserved_tail", ctypes.c_uint32),
    ]

class C_openxml_word_render_layout_view(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("theme_name", C_openxml_str),
        ("theme_uri", C_openxml_str),
        ("sections", C_openxml_slice),
        ("header_footer_refs", C_openxml_slice),
        ("revision", ctypes.c_uint64),
        ("section_count", ctypes.c_uint32),
        ("paragraph_count", ctypes.c_uint32),
        ("table_count", ctypes.c_uint32),
        ("default_tab_stop_pt100", ctypes.c_int32),
        ("zoom_pct100k", ctypes.c_int32),
        ("even_odd_headers", ctypes.c_uint8),
        ("track_revisions", ctypes.c_uint8),
        ("reserved_pad", ctypes.c_uint16),
    ]

class C_openxml_word_render_table(ctypes.Structure):
    _fields_ = [
        ("block_id", C_openxml_str),
        ("tbl_style", C_openxml_str),
        ("width_emu", ctypes.c_int64),
        ("table_index", ctypes.c_uint32),
        ("section_index", ctypes.c_uint32),
        ("parent_table_index", ctypes.c_uint32),
        ("nesting_depth", ctypes.c_uint32),
        ("row_count", ctypes.c_uint32),
        ("col_count", ctypes.c_uint32),
        ("alignment", ctypes.c_uint32),
        ("first_grid_col", ctypes.c_uint32),
        ("grid_col_count", ctypes.c_uint32),
        ("first_row", ctypes.c_uint32),
        ("first_cell", ctypes.c_uint32),
        ("cell_count", ctypes.c_uint32),
    ]

class C_openxml_word_render_table_row(ctypes.Structure):
    _fields_ = [
        ("height_rule", C_openxml_str),
        ("height_emu", ctypes.c_int64),
        ("table_index", ctypes.c_uint32),
        ("row_index", ctypes.c_uint32),
        ("first_cell", ctypes.c_uint32),
        ("cell_count", ctypes.c_uint32),
        ("is_header", ctypes.c_uint8),
        ("cant_split", ctypes.c_uint8),
        ("reserved_pad0", ctypes.c_uint16),
        ("reserved_tail", ctypes.c_uint32),
    ]

class C_openxml_word_render_table_cell(ctypes.Structure):
    _fields_ = [
        ("text", C_openxml_str),
        ("v_align", C_openxml_str),
        ("width_emu", ctypes.c_int64),
        ("table_index", ctypes.c_uint32),
        ("cell_row0", ctypes.c_uint32),
        ("cell_col0", ctypes.c_uint32),
        ("grid_span", ctypes.c_uint32),
        ("fill_rgba8", ctypes.c_uint32),
        ("border_rgba8", ctypes.c_uint32),
        ("first_paragraph_index", ctypes.c_uint32),
        ("paragraph_count", ctypes.c_uint32),
        ("v_merge", ctypes.c_uint8),
        ("has_fill", ctypes.c_uint8),
        ("has_border", ctypes.c_uint8),
        ("reserved_pad0", ctypes.c_uint8),
        ("reserved_tail", ctypes.c_uint32),
    ]

class C_openxml_word_render_tables_view(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("tables", C_openxml_slice),
        ("grid_col_widths_emu", C_openxml_slice),
        ("rows", C_openxml_slice),
        ("cells", C_openxml_slice),
        ("revision", ctypes.c_uint64),
        ("table_count", ctypes.c_uint32),
        ("reserved_tail", ctypes.c_uint32),
    ]

class C_openxml_word_render_paragraph(ctypes.Structure):
    _fields_ = [
        ("part_uri", C_openxml_str),
        ("block_id", C_openxml_str),
        ("style_id", C_openxml_str),
        ("rendered_list_label", C_openxml_str),
        ("plain_text", C_openxml_str),
        ("para_index", ctypes.c_uint32),
        ("section_index", ctypes.c_uint32),
        ("story_scope", ctypes.c_uint32),
        ("table_index", ctypes.c_uint32),
        ("table_row0", ctypes.c_uint32),
        ("table_col0", ctypes.c_uint32),
        ("alignment", ctypes.c_uint32),
        ("outline_level", ctypes.c_uint32),
        ("space_before_pt100", ctypes.c_int32),
        ("space_after_pt100", ctypes.c_int32),
        ("line_spacing_pt100", ctypes.c_int32),
        ("indent_left_pt100", ctypes.c_int32),
        ("indent_right_pt100", ctypes.c_int32),
        ("first_line_pt100", ctypes.c_int32),
        ("hanging_pt100", ctypes.c_int32),
        ("num_id", ctypes.c_uint32),
        ("ilvl", ctypes.c_uint32),
        ("first_run", ctypes.c_uint32),
        ("run_count", ctypes.c_uint32),
        ("table_depth", ctypes.c_uint32),
        ("textbox_depth", ctypes.c_uint32),
        ("keep_next", ctypes.c_uint8),
        ("keep_lines", ctypes.c_uint8),
        ("page_break_before", ctypes.c_uint8),
        ("widow_control", ctypes.c_uint8),
        ("bidi", ctypes.c_uint8),
        ("numbered", ctypes.c_uint8),
        ("reserved_pad0", ctypes.c_uint16),
        ("reserved_tail", ctypes.c_uint32),
    ]

class C_openxml_word_render_run(ctypes.Structure):
    _fields_ = [
        ("text", C_openxml_str),
        ("r_style_id", C_openxml_str),
        ("source_style_id", C_openxml_str),
        ("font_family", C_openxml_str),
        ("east_asia_font", C_openxml_str),
        ("underline", C_openxml_str),
        ("highlight", C_openxml_str),
        ("hyperlink_url", C_openxml_str),
        ("hyperlink_anchor", C_openxml_str),
        ("para_index", ctypes.c_uint32),
        ("run_index", ctypes.c_uint32),
        ("source_byte_offset", ctypes.c_uint32),
        ("source_byte_len", ctypes.c_uint32),
        ("font_size_pt100", ctypes.c_int32),
        ("foreground_rgba8", ctypes.c_uint32),
        ("shading_rgba8", ctypes.c_uint32),
        ("source_layer", ctypes.c_uint32),
        ("resource_index", ctypes.c_uint32),
        ("bold", ctypes.c_uint8),
        ("italic", ctypes.c_uint8),
        ("strike", ctypes.c_uint8),
        ("caps", ctypes.c_uint8),
        ("small_caps", ctypes.c_uint8),
        ("vanish", ctypes.c_uint8),
        ("has_foreground", ctypes.c_uint8),
        ("has_shading", ctypes.c_uint8),
        ("is_tab", ctypes.c_uint8),
        ("is_break", ctypes.c_uint8),
        ("cycle_detected", ctypes.c_uint8),
        ("chain_truncated", ctypes.c_uint8),
    ]

class C_openxml_word_render_text_view(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("part_uri", C_openxml_str),
        ("paragraphs", C_openxml_slice),
        ("runs", C_openxml_slice),
        ("revision", ctypes.c_uint64),
        ("story_scope", ctypes.c_uint32),
        ("total_paragraphs", ctypes.c_uint32),
        ("start_block0", ctypes.c_uint32),
        ("truncated", ctypes.c_uint8),
        ("reserved_pad0", ctypes.c_uint8),
        ("reserved_pad1", ctypes.c_uint16),
    ]

class C_openxml_word_render_field(ctypes.Structure):
    _fields_ = [
        ("part_uri", C_openxml_str),
        ("field_id", C_openxml_str),
        ("block_id", C_openxml_str),
        ("field_type", C_openxml_str),
        ("instruction", C_openxml_str),
        ("cached_text", C_openxml_str),
        ("target_bookmark", C_openxml_str),
        ("field_index", ctypes.c_uint32),
        ("para_index", ctypes.c_uint32),
        ("story_scope", ctypes.c_uint32),
        ("is_complex", ctypes.c_uint8),
        ("is_dirty", ctypes.c_uint8),
        ("is_locked", ctypes.c_uint8),
        ("reserved_pad", ctypes.c_uint8),
    ]

class C_openxml_word_render_fields_view(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("fields", C_openxml_slice),
        ("revision", ctypes.c_uint64),
        ("field_count", ctypes.c_uint32),
        ("reserved_tail", ctypes.c_uint32),
    ]

class C_openxml_word_render_bookmark(ctypes.Structure):
    _fields_ = [
        ("id", C_openxml_str),
        ("name", C_openxml_str),
        ("scope", C_openxml_str),
        ("part_uri", C_openxml_str),
        ("start_block_id", C_openxml_str),
        ("end_block_id", C_openxml_str),
        ("text", C_openxml_str),
        ("bookmark_index", ctypes.c_uint32),
        ("start_para_index", ctypes.c_uint32),
        ("end_para_index", ctypes.c_uint32),
        ("start_offset", ctypes.c_uint32),
        ("end_offset", ctypes.c_uint32),
        ("spans_blocks", ctypes.c_uint8),
        ("spans_cells", ctypes.c_uint8),
        ("inside_field", ctypes.c_uint8),
        ("is_column", ctypes.c_uint8),
        ("hidden", ctypes.c_uint8),
        ("balanced", ctypes.c_uint8),
        ("has_end", ctypes.c_uint8),
        ("reserved_pad0", ctypes.c_uint8),
        ("reserved_tail", ctypes.c_uint32),
    ]

class C_openxml_word_render_bookmarks_view(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("bookmarks", C_openxml_slice),
        ("revision", ctypes.c_uint64),
        ("bookmark_count", ctypes.c_uint32),
        ("reserved_tail", ctypes.c_uint32),
    ]

class C_openxml_word_render_media_item(ctypes.Structure):
    _fields_ = [
        ("part_uri", C_openxml_str),
        ("svg_part_uri", C_openxml_str),
        ("rel_id", C_openxml_str),
        ("owner_part_uri", C_openxml_str),
        ("name", C_openxml_str),
        ("alt_text", C_openxml_str),
        ("content_type", C_openxml_str),
        ("wrap_mode", C_openxml_str),
        ("byte_size", ctypes.c_uint64),
        ("svg_byte_size", ctypes.c_uint64),
        ("cx_emu", ctypes.c_int64),
        ("cy_emu", ctypes.c_int64),
        ("x_emu", ctypes.c_int64),
        ("y_emu", ctypes.c_int64),
        ("resource_index", ctypes.c_uint32),
        ("para_index", ctypes.c_uint32),
        ("run_index", ctypes.c_uint32),
        ("drawing_id", ctypes.c_uint32),
        ("kind", ctypes.c_uint32),
        ("story_scope", ctypes.c_uint32),
        ("rotation_60k", ctypes.c_int32),
        ("opacity_pct100k", ctypes.c_int32),
        ("crop_l_pct100k", ctypes.c_int32),
        ("crop_t_pct100k", ctypes.c_int32),
        ("crop_r_pct100k", ctypes.c_int32),
        ("crop_b_pct100k", ctypes.c_int32),
        ("is_floating", ctypes.c_uint8),
        ("has_svg", ctypes.c_uint8),
        ("has_crop", ctypes.c_uint8),
        ("reserved_pad0", ctypes.c_uint8),
        ("reserved_tail", ctypes.c_uint32),
    ]

class C_openxml_word_render_media_view(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("items", C_openxml_slice),
        ("revision", ctypes.c_uint64),
        ("item_count", ctypes.c_uint32),
        ("reserved_tail", ctypes.c_uint32),
    ]

class C_openxml_edit_receipt(ctypes.Structure):
    _fields_ = [
        ("revision", ctypes.c_uint64),
        ("changed", ctypes.c_uint32),
        ("reserved", ctypes.c_uint32),
    ]

class C_openxml_matrix_write_receipt(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("revision", ctypes.c_uint64),
        ("processed", ctypes.c_uint64),
        ("failed_index0", ctypes.c_uint64),
        ("status", ctypes.c_int32),
        ("reserved", ctypes.c_uint32),
    ]

class C_openxml_resolved_run_style(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("style_id", C_openxml_str),
        ("font_family", C_openxml_str),
        ("source_style_id", C_openxml_str),
        ("revision", ctypes.c_uint64),
        ("font_size_pt100", ctypes.c_int32),
        ("foreground_rgba8", ctypes.c_uint32),
        ("source_layer", ctypes.c_uint32),
        ("bold", ctypes.c_uint8),
        ("italic", ctypes.c_uint8),
        ("reserved", ctypes.c_uint16),
        ("cycle_detected", ctypes.c_uint8),
        ("chain_truncated", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]

class C_openxml_omml_node(ctypes.Structure):
    _fields_ = [
        ("kind", ctypes.c_uint16),
        ("role", ctypes.c_uint16),
        ("parent_idx", ctypes.c_uint32),
        ("first_child_idx", ctypes.c_uint32),
        ("next_sibling_idx", ctypes.c_uint32),
        ("text_offset", ctypes.c_uint32),
        ("text_len", ctypes.c_uint32),
        ("props_idx", ctypes.c_uint32),
        ("flags", ctypes.c_uint32),
    ]

class C_openxml_omml_props(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("begin_char_utf32", ctypes.c_uint32),
        ("end_char_utf32", ctypes.c_uint32),
        ("matrix_rows", ctypes.c_uint16),
        ("matrix_cols", ctypes.c_uint16),
        ("frac_type", ctypes.c_uint8),
        ("delim_grow", ctypes.c_uint8),
        ("rad_hide_deg", ctypes.c_uint8),
        ("script_style", ctypes.c_uint8),
    ]

class C_openxml_omml_tree(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("nodes", C_openxml_slice),
        ("utf8_pool", C_openxml_str),
        ("props_pool", C_openxml_slice),
        ("max_depth_limit", ctypes.c_uint32),
        ("display_mode", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 3),
    ]

class C_openxml_cell_value(ctypes.Structure):
    _fields_ = [
        ("number_val", ctypes.c_double),
        ("text_or_formula", C_openxml_str),
        ("style_xf_id", ctypes.c_uint32),
        ("kind", ctypes.c_uint8),
        ("bool_val", ctypes.c_uint8),
        ("error_code", ctypes.c_uint8),
        ("apply_style_xf", ctypes.c_uint8),
    ]

class C_openxml_session_options(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("host_revision_token", C_openxml_str),
        ("target_part_uri", C_openxml_str),
        ("event_callback", ctypes.c_uint64),
        ("event_context", ctypes.c_uint64),
        ("host_kind", ctypes.c_uint32),
        ("session_perms", ctypes.c_uint32),
        ("host_perms", ctypes.c_uint32),
        ("reserved", ctypes.c_uint32),
    ]

class C_openxml_host_fence(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("canonical_range_sha256", C_openxml_str),
        ("host_revision_token", C_openxml_str),
        ("expected_revision", ctypes.c_uint64),
        ("host_perms", ctypes.c_uint32),
        ("reserved", ctypes.c_uint32),
    ]

class C_openxml_session_info(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("doc_revision", ctypes.c_uint64),
        ("base_revision", ctypes.c_uint64),
        ("attach_mode", ctypes.c_uint32),
        ("host_kind", ctypes.c_uint32),
        ("doc_session", ctypes.c_uint32),
        ("doc_perms", ctypes.c_uint32),
        ("session_perms", ctypes.c_uint32),
        ("host_perms", ctypes.c_uint32),
        ("effective_perms", ctypes.c_uint32),
        ("detached", ctypes.c_uint8),
        ("has_host_token", ctypes.c_uint8),
        ("reserved_flags", ctypes.c_uint16),
    ]

class C_openxml_live_patch_info(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("base_revision", ctypes.c_uint64),
        ("target_revision", ctypes.c_uint64),
        ("payload_bytes", ctypes.c_uint64),
        ("patch_kind", ctypes.c_uint32),
        ("change_scope", ctypes.c_uint32),
        ("changed_part_count", ctypes.c_uint32),
        ("fence_verified", ctypes.c_uint32),
    ]

class C_openxml_cmd_word_insert_columns(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("table_locator", C_openxml_str),
        ("col_widths_emu", C_openxml_slice),
        ("initial_cell_texts", C_openxml_slice),
        ("default_width_emu", ctypes.c_int64),
        ("insert_at_col0", ctypes.c_uint32),
        ("col_count", ctypes.c_uint32),
        ("copy_adjacent_style", ctypes.c_uint8),
        ("adjust_table_grid", ctypes.c_uint8),
        ("merge_conflict_policy", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 5),
    ]

class C_openxml_cmd_word_insert_omml(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("anchor_locator", C_openxml_str),
        ("tree", ctypes.c_uint64),
        ("insert_position", ctypes.c_uint32),
        ("char_offset_utf8", ctypes.c_uint32),
    ]

class C_openxml_sheet_matrix_write_req(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("cells", C_openxml_slice),
        ("start_row0", ctypes.c_uint32),
        ("start_col0", ctypes.c_uint32),
        ("row_count", ctypes.c_uint32),
        ("col_count", ctypes.c_uint32),
        ("exec_mode", ctypes.c_uint8),
        ("calc_trigger", ctypes.c_uint8),
        ("preserve_existing_style", ctypes.c_uint8),
        ("clear_spill_blockers", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_cmd_word_inspect_style(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("target_locator", C_openxml_str),
        ("include_chain", ctypes.c_uint8),
        ("resolve_theme_rgba", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]

class C_openxml_cmd_package_get_core_properties(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
    ]

class C_openxml_cmd_package_set_core_properties(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("title", C_openxml_str),
        ("subject", C_openxml_str),
        ("creator", C_openxml_str),
        ("keywords", C_openxml_str),
        ("description", C_openxml_str),
        ("category", C_openxml_str),
        ("revision", C_openxml_str),
    ]

class C_openxml_cmd_package_remove_personal_info(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("anonymized_author", C_openxml_str),
    ]

class C_openxml_cmd_package_remove_comments(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
    ]

class C_openxml_cmd_package_copy_package(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("path", C_openxml_str),
        ("overwrite", ctypes.c_uint8),
        ("output_memory", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]

class C_openxml_cmd_package_validate(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("scope", C_openxml_str),
        ("max_errors", ctypes.c_uint32),
        ("fail_on_error", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 3),
    ]

class C_openxml_cmd_package_scan_placeholders(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("open_delimiter", C_openxml_str),
        ("close_delimiter", C_openxml_str),
    ]

class C_openxml_cmd_package_list_parts(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("prefix", C_openxml_str),
        ("content_type_contains", C_openxml_str),
    ]

class C_openxml_cmd_package_read_part_xml(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("part_uri", C_openxml_str),
        ("max_bytes", ctypes.c_uint64),
    ]

class C_openxml_cmd_package_write_part_xml(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("part_uri", C_openxml_str),
        ("xml", C_openxml_str),
        ("expected_sha256", C_openxml_str),
        ("allow_opc_metadata", ctypes.c_uint8),
        ("validate", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]

class C_openxml_cmd_package_add_image_resource(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("data", C_openxml_slice),
        ("path", C_openxml_str),
        ("mime_type", C_openxml_str),
        ("name", C_openxml_str),
    ]

class C_openxml_cmd_word_add_paragraph(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("anchor", C_openxml_str),
        ("position", C_openxml_str),
        ("text", C_openxml_str),
        ("runs", ctypes.c_uint64),
        ("style", C_openxml_str),
        ("paragraph_format", ctypes.c_uint64),
        ("author", C_openxml_str),
        ("track_revisions", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_word_add_heading(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("text", C_openxml_str),
        ("runs", ctypes.c_uint64),
        ("anchor", C_openxml_str),
        ("position", C_openxml_str),
        ("level", ctypes.c_uint32),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_cmd_word_set_text(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("block_id", C_openxml_str),
        ("expected_content_hash", C_openxml_str),
        ("text", C_openxml_str),
        ("runs", ctypes.c_uint64),
        ("prepend_runs", ctypes.c_uint64),
        ("append_runs", ctypes.c_uint64),
        ("author", C_openxml_str),
        ("track_revisions", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_word_replace_text(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("text_occurrence", ctypes.c_uint64),
        ("block_id", C_openxml_str),
        ("expected_content_hash", C_openxml_str),
        ("old", C_openxml_str),
        ("replacement", C_openxml_str),
        ("author", C_openxml_str),
        ("expected_count", ctypes.c_uint32),
        ("max_replacements", ctypes.c_uint32),
        ("match_case", ctypes.c_uint8),
        ("interpret_escapes", ctypes.c_uint8),
        ("track_revisions", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 5),
    ]

class C_openxml_cmd_word_format_text_range(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 3),
        ("text_occurrence", ctypes.c_uint64),
        ("block_id", C_openxml_str),
        ("expected_content_hash", C_openxml_str),
        ("format", ctypes.c_uint64),
        ("paragraph_format", ctypes.c_uint64),
        ("underline", C_openxml_str),
        ("font", C_openxml_str),
        ("east_asia_font", C_openxml_str),
        ("complex_script_font", C_openxml_str),
        ("highlight", C_openxml_str),
        ("vertical_alignment", C_openxml_str),
        ("borders", C_openxml_str),
        ("color_rgba8", ctypes.c_uint32),
        ("size_pt100", ctypes.c_int32),
        ("character_spacing_pt100", ctypes.c_int32),
        ("num_id", ctypes.c_uint32),
        ("ilvl", ctypes.c_uint32),
        ("match_case", ctypes.c_uint8),
        ("bold", ctypes.c_uint8),
        ("italic", ctypes.c_uint8),
        ("strike", ctypes.c_uint8),
        ("hidden", ctypes.c_uint8),
        ("page_break_before", ctypes.c_uint8),
        ("suppress_numbering", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 5),
    ]

class C_openxml_cmd_word_apply_style(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("block_id", C_openxml_str),
        ("block_ids", C_openxml_slice),
        ("style", C_openxml_str),
        ("clear_direct_formatting", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_word_add_list(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("kind", C_openxml_str),
        ("items", ctypes.c_uint64),
        ("number_format", C_openxml_str),
        ("anchor", C_openxml_str),
        ("position", C_openxml_str),
        ("start", ctypes.c_uint32),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_cmd_word_add_markdown(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("markdown", C_openxml_str),
        ("style_map", ctypes.c_uint64),
        ("anchor", C_openxml_str),
        ("position", C_openxml_str),
    ]

class C_openxml_cmd_word_inspect_text(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("block_id", C_openxml_str),
        ("story", C_openxml_str),
        ("offset", ctypes.c_uint32),
        ("limit", ctypes.c_uint32),
        ("action", ctypes.c_uint8),
        ("include_inline_tokens", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]

class C_openxml_cmd_word_manage_hyperlinks(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("block_id", C_openxml_str),
        ("url", C_openxml_str),
        ("anchor", C_openxml_str),
        ("text", C_openxml_str),
        ("new_anchor", C_openxml_str),
        ("action", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_word_delete_block(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("block_id", C_openxml_str),
        ("block_ids", C_openxml_slice),
        ("range", ctypes.c_uint64),
        ("author", C_openxml_str),
        ("track_revisions", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_word_move_block(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("block_id", C_openxml_str),
        ("anchor", C_openxml_str),
        ("position", C_openxml_str),
    ]

class C_openxml_cmd_word_split_paragraph(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("block_id", C_openxml_str),
        ("bookmark_split_policy", C_openxml_str),
        ("second_style", C_openxml_str),
        ("second_paragraph_format", ctypes.c_uint64),
        ("second_prepend_runs", ctypes.c_uint64),
        ("expected_content_hash", C_openxml_str),
        ("break_index", ctypes.c_uint32),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_cmd_word_list_bookmarks(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("scope", C_openxml_str),
    ]

class C_openxml_cmd_word_replace_bookmark_text(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("name", C_openxml_str),
        ("text", C_openxml_str),
        ("match_case", ctypes.c_uint8),
        ("preserve_first_run_formatting", ctypes.c_uint8),
        ("allow_internal_bookmarks", ctypes.c_uint8),
        ("allow_inside_field", ctypes.c_uint8),
        ("allow_column_range", ctypes.c_uint8),
        ("allow_duplicate_name", ctypes.c_uint8),
        ("keep_text", ctypes.c_uint8),
        ("update_references", ctypes.c_uint8),
        ("new_name", C_openxml_str),
    ]

class C_openxml_cmd_word_set_custom_property(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("name", C_openxml_str),
        ("value", ctypes.c_uint64),
        ("action", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_word_merge_documents(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("source_data", C_openxml_slice),
        ("source_path", C_openxml_str),
        ("anchor", C_openxml_str),
        ("position", C_openxml_str),
        ("insert_page_break", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_word_set_header_footer(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("kind", C_openxml_str),
        ("header", ctypes.c_uint64),
        ("footer", ctypes.c_uint64),
        ("section_index", ctypes.c_uint32),
        ("different_first_page", ctypes.c_uint8),
        ("clear_existing", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 2),
    ]

class C_openxml_cmd_word_configure_section(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("break_type", C_openxml_str),
        ("page_size", C_openxml_str),
        ("orientation", C_openxml_str),
        ("margins", ctypes.c_uint64),
        ("page_borders", ctypes.c_uint64),
        ("width_pt100", ctypes.c_int32),
        ("height_pt100", ctypes.c_int32),
        ("columns", ctypes.c_uint32),
        ("page_number_start", ctypes.c_uint32),
        ("action", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_word_add_page_break(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("kind", C_openxml_str),
        ("anchor", C_openxml_str),
        ("position", C_openxml_str),
    ]

class C_openxml_cmd_word_add_watermark(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("text", C_openxml_str),
        ("font", C_openxml_str),
        ("source_resource", C_openxml_str),
        ("title", C_openxml_str),
        ("color_rgba8", ctypes.c_uint32),
        ("opacity_pct100k", ctypes.c_int32),
        ("width_pt100", ctypes.c_int32),
        ("height_pt100", ctypes.c_int32),
        ("diagonal", ctypes.c_uint8),
        ("washout", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]

class C_openxml_cmd_word_inspect_layout(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("section", ctypes.c_uint32),
        ("include_headers_footers", ctypes.c_uint8),
        ("include_theme", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 2),
    ]

class C_openxml_cmd_word_define_style(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 3),
        ("kind", C_openxml_str),
        ("style_id", C_openxml_str),
        ("name", C_openxml_str),
        ("based_on", C_openxml_str),
        ("next_style", C_openxml_str),
        ("font", C_openxml_str),
        ("east_asia_font", C_openxml_str),
        ("complex_script_font", C_openxml_str),
        ("alignment", C_openxml_str),
        ("line_spacing", ctypes.c_double),
        ("line_spacing_rule", C_openxml_str),
        ("tab_stops", ctypes.c_uint64),
        ("paragraph_format", ctypes.c_uint64),
        ("borders", C_openxml_str),
        ("fill", C_openxml_str),
        ("vertical_alignment", C_openxml_str),
        ("size_pt100", ctypes.c_int32),
        ("color_rgba8", ctypes.c_uint32),
        ("character_spacing_pt100", ctypes.c_int32),
        ("space_before_pt100", ctypes.c_int32),
        ("space_after_pt100", ctypes.c_int32),
        ("indent_left_pt100", ctypes.c_int32),
        ("indent_right_pt100", ctypes.c_int32),
        ("first_line_pt100", ctypes.c_int32),
        ("hanging_pt100", ctypes.c_int32),
        ("num_id", ctypes.c_uint32),
        ("ilvl", ctypes.c_uint32),
        ("bold", ctypes.c_uint8),
        ("italic", ctypes.c_uint8),
        ("keep_next", ctypes.c_uint8),
        ("keep_lines", ctypes.c_uint8),
        ("widow_control", ctypes.c_uint8),
        ("page_break_before", ctypes.c_uint8),
        ("suppress_numbering", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 5),
    ]

class C_openxml_cmd_word_inspect_numbering(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("block_id", C_openxml_str),
        ("offset", ctypes.c_uint32),
        ("limit", ctypes.c_uint32),
        ("include_definitions", ctypes.c_uint8),
        ("include_paragraphs", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]

class C_openxml_cmd_word_set_paragraph_numbering(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("block_id", C_openxml_str),
        ("block_ids", C_openxml_slice),
        ("expected_content_hash", C_openxml_str),
        ("num_id", ctypes.c_uint32),
        ("ilvl", ctypes.c_uint32),
        ("restart_at", ctypes.c_uint32),
        ("suppress_numbering", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 3),
    ]

class C_openxml_cmd_word_list_fields(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("block_id", C_openxml_str),
        ("field_type", C_openxml_str),
    ]

class C_openxml_cmd_word_move_field(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("field_id", C_openxml_str),
        ("block_id", C_openxml_str),
        ("position", C_openxml_str),
        ("anchor_text", C_openxml_str),
        ("occurrence", ctypes.c_uint32),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_cmd_word_update_field(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("field_id", C_openxml_str),
        ("target_bookmark", C_openxml_str),
        ("switches", C_openxml_slice),
        ("instruction", C_openxml_str),
        ("cached_text", C_openxml_str),
        ("extract_trailing_text", C_openxml_str),
        ("evaluate", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_word_validate_references(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("check_stale_labels", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_word_add_toc(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("title_text", C_openxml_str),
        ("title_style", C_openxml_str),
        ("position", C_openxml_str),
        ("anchor", C_openxml_str),
        ("before", C_openxml_str),
        ("after", C_openxml_str),
        ("min_level", ctypes.c_uint32),
        ("max_level", ctypes.c_uint32),
        ("hyperlinks", ctypes.c_uint8),
        ("show_page_numbers", ctypes.c_uint8),
        ("update_fields_on_open", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 5),
    ]

class C_openxml_cmd_word_add_footnote(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("kind", C_openxml_str),
        ("body_text", C_openxml_str),
        ("text", C_openxml_str),
    ]

class C_openxml_cmd_word_add_caption(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("kind", C_openxml_str),
        ("description", C_openxml_str),
        ("cross_ref_target", C_openxml_str),
        ("cross_ref_prefix", C_openxml_str),
        ("chapter_number", ctypes.c_uint32),
        ("chapter_numbered", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 3),
    ]

class C_openxml_cmd_word_inspect_notes(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("kind", C_openxml_str),
        ("note_id", ctypes.c_int32),
        ("include_separators", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 3),
    ]

class C_openxml_cmd_word_manage_notes(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("kind", C_openxml_str),
        ("text", C_openxml_str),
        ("body_text", C_openxml_str),
        ("block_id", C_openxml_str),
        ("note_id", ctypes.c_int32),
        ("action", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 3),
    ]

class C_openxml_cmd_word_add_table(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("data", ctypes.c_uint64),
        ("style", C_openxml_str),
        ("col_widths_emu", C_openxml_slice),
        ("row_heights_emu", C_openxml_slice),
        ("row_height_rule", C_openxml_str),
        ("alignment", C_openxml_str),
        ("borders", C_openxml_str),
        ("vertical_alignment", C_openxml_str),
        ("anchor", C_openxml_str),
        ("position", C_openxml_str),
        ("rows", ctypes.c_uint32),
        ("columns", ctypes.c_uint32),
        ("table_width_pt100", ctypes.c_int32),
        ("row_height_pt100", ctypes.c_int32),
        ("header_row", ctypes.c_uint8),
        ("repeat_header", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]

class C_openxml_cmd_word_inspect_table(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("table_id", C_openxml_str),
    ]

class C_openxml_cmd_word_update_table_cells(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("table_id", C_openxml_str),
        ("cells", ctypes.c_uint64),
        ("row_heights_emu", C_openxml_slice),
        ("row_height_rule", C_openxml_str),
    ]

class C_openxml_cmd_word_insert_table_rows(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("table_id", C_openxml_str),
        ("values", ctypes.c_uint64),
        ("row_height_rule", C_openxml_str),
        ("index_row0", ctypes.c_uint32),
        ("count", ctypes.c_uint32),
        ("row_height_pt100", ctypes.c_int32),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_cmd_word_delete_table_rows(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("table_id", C_openxml_str),
        ("rows", ctypes.c_uint64),
        ("index_row0", ctypes.c_uint32),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_cmd_word_delete_table_columns(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("table_id", C_openxml_str),
        ("index_col0", ctypes.c_uint32),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_cmd_word_merge_table_cells(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("table_id", C_openxml_str),
        ("start_row0", ctypes.c_uint32),
        ("start_col0", ctypes.c_uint32),
        ("end_row0", ctypes.c_uint32),
        ("end_col0", ctypes.c_uint32),
        ("discard_content", ctypes.c_uint8),
        ("allow_overwrite_existing_merge", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]

class C_openxml_cmd_word_split_table_cell(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("table_id", C_openxml_str),
        ("index_row0", ctypes.c_uint32),
        ("index_col0", ctypes.c_uint32),
        ("target_rows", ctypes.c_uint32),
        ("target_cols", ctypes.c_uint32),
        ("distribute_content", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_word_add_comment(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("block_id", C_openxml_str),
        ("quote", C_openxml_str),
        ("expected_content_hash", C_openxml_str),
        ("text", C_openxml_str),
        ("author", C_openxml_str),
        ("initials", C_openxml_str),
        ("timestamp_utc", C_openxml_str),
        ("start_offset", ctypes.c_uint32),
        ("end_offset", ctypes.c_uint32),
        ("allow_overlap", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_word_manage_comments(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("comment_id", C_openxml_str),
        ("text", C_openxml_str),
        ("author", C_openxml_str),
        ("initials", C_openxml_str),
        ("timestamp_utc", C_openxml_str),
        ("action", ctypes.c_uint8),
        ("done", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]

class C_openxml_cmd_word_set_track_revisions(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("enabled", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_word_manage_revisions(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("revision_id", C_openxml_str),
        ("revision_ids", C_openxml_slice),
        ("action", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_word_protect_document(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("kind", C_openxml_str),
        ("enforce", ctypes.c_uint8),
        ("allow_formatting", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]

class C_openxml_cmd_word_fill_content_control(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("tag", C_openxml_str),
        ("alias", C_openxml_str),
        ("value", ctypes.c_uint64),
        ("expected_count", ctypes.c_uint32),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_cmd_word_add_content_control(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("tag", C_openxml_str),
        ("alias", C_openxml_str),
        ("kind", C_openxml_str),
        ("text", C_openxml_str),
        ("items", ctypes.c_uint64),
    ]

class C_openxml_cmd_word_fill_template(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("data", ctypes.c_uint64),
        ("tables", ctypes.c_uint64),
        ("open_delimiter", C_openxml_str),
        ("close_delimiter", C_openxml_str),
        ("expected_count", ctypes.c_uint32),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_cmd_word_mail_merge(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("kind", C_openxml_str),
        ("data", ctypes.c_uint64),
        ("regions", ctypes.c_uint64),
        ("empty_region", C_openxml_str),
        ("unmatched_field", C_openxml_str),
        ("max_records", ctypes.c_uint32),
        ("max_expanded_blocks", ctypes.c_uint32),
    ]

class C_openxml_cmd_word_manage_custom_xml(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("xml", C_openxml_str),
        ("data", C_openxml_slice),
        ("action", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_word_add_image(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("source_resource", C_openxml_str),
        ("fallback_source_resource", C_openxml_str),
        ("svg_source_resource", C_openxml_str),
        ("alt_text", C_openxml_str),
        ("bounds", ctypes.c_uint64),
        ("wrap_mode", C_openxml_str),
        ("anchor", C_openxml_str),
        ("position", C_openxml_str),
        ("width_pt100", ctypes.c_int32),
        ("height_pt100", ctypes.c_int32),
        ("floating", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_word_extract_images(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("image_id", C_openxml_str),
        ("action", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_word_add_drawing(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("kind", C_openxml_str),
        ("text", C_openxml_str),
        ("paragraphs", ctypes.c_uint64),
        ("runs", ctypes.c_uint64),
        ("preset", C_openxml_str),
        ("bounds", ctypes.c_uint64),
        ("fill", C_openxml_str),
        ("borders", C_openxml_str),
        ("name", C_openxml_str),
        ("alt_text", C_openxml_str),
        ("insets", ctypes.c_uint64),
        ("vertical_alignment", C_openxml_str),
        ("alignment", C_openxml_str),
        ("font", C_openxml_str),
        ("anchor", C_openxml_str),
        ("size_pt100", ctypes.c_int32),
        ("color_rgba8", ctypes.c_uint32),
        ("bold", ctypes.c_uint8),
        ("italic", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]

class C_openxml_cmd_word_add_chart(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("chart_type", C_openxml_str),
        ("title", C_openxml_str),
        ("categories", C_openxml_slice),
        ("series", ctypes.c_uint64),
    ]

class C_openxml_cmd_word_add_equation(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("omml_xml", C_openxml_str),
    ]

class C_openxml_cmd_word_add_ole_object(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("data", C_openxml_slice),
        ("path", C_openxml_str),
        ("file_name", C_openxml_str),
        ("extension", C_openxml_str),
        ("content_type", C_openxml_str),
        ("kind", C_openxml_str),
        ("label_text", C_openxml_str),
    ]

class C_openxml_cmd_sheet_add_sheet(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("name", C_openxml_str),
        ("position", C_openxml_str),
    ]

class C_openxml_cmd_sheet_rename_sheet(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("new_name", C_openxml_str),
    ]

class C_openxml_cmd_sheet_delete_sheet(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
    ]

class C_openxml_cmd_sheet_set_sheet_properties(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("visibility", C_openxml_str),
        ("tab_color_rgba8", ctypes.c_uint32),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_cmd_sheet_set_workbook_view(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("active_sheet_locator", C_openxml_str),
        ("calc_mode", C_openxml_str),
        ("full_calc_on_load", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_sheet_move_sheet(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("from_index", ctypes.c_uint32),
        ("to_index", ctypes.c_uint32),
    ]

class C_openxml_cmd_sheet_copy_sheet(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("source_sheet_locator", C_openxml_str),
        ("sheet_locator", C_openxml_str),
        ("source_data", C_openxml_slice),
        ("source_path", C_openxml_str),
        ("new_name", C_openxml_str),
        ("insert_index", ctypes.c_uint32),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_cmd_sheet_append_rows(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("values", ctypes.c_uint64),
        ("start_col0", ctypes.c_uint32),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_cmd_sheet_clear_range(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("range", C_openxml_str),
        ("scope", C_openxml_str),
    ]

class C_openxml_cmd_sheet_unmerge_cells(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("range", C_openxml_str),
        ("kind", C_openxml_str),
    ]

class C_openxml_cmd_sheet_merge_cells(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("range", C_openxml_str),
    ]

class C_openxml_cmd_sheet_copy_range(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("source", C_openxml_str),
        ("destination", C_openxml_str),
        ("copy_values", ctypes.c_uint8),
        ("copy_formulas", ctypes.c_uint8),
        ("copy_formats", ctypes.c_uint8),
        ("adjust_formulas", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_cmd_sheet_move_range(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("source", C_openxml_str),
        ("destination", C_openxml_str),
    ]

class C_openxml_cmd_sheet_set_hyperlink(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("cell", C_openxml_str),
        ("url", C_openxml_str),
        ("target_sheet_locator", C_openxml_str),
        ("target_ref", C_openxml_str),
        ("display_text", C_openxml_str),
        ("tooltip", C_openxml_str),
    ]

class C_openxml_cmd_sheet_read_range(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("range", C_openxml_str),
        ("resolve", C_openxml_str),
        ("calculated", ctypes.c_uint8),
        ("include_style_id", ctypes.c_uint8),
        ("include_styles", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 5),
    ]

class C_openxml_cmd_sheet_fill_template(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("data", ctypes.c_uint64),
        ("tables", ctypes.c_uint64),
    ]

class C_openxml_cmd_sheet_replace_text(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("old", C_openxml_str),
        ("replacement", C_openxml_str),
        ("sheet_locator", C_openxml_str),
        ("range", C_openxml_str),
        ("max_replacements", ctypes.c_uint32),
        ("match_case", ctypes.c_uint8),
        ("match_entire_cell", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 2),
    ]

class C_openxml_cmd_sheet_stream_write(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("path", C_openxml_str),
        ("string_storage", C_openxml_str),
        ("styles", ctypes.c_uint64),
        ("sheets", ctypes.c_uint64),
        ("overwrite", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_sheet_stream_read(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("path", C_openxml_str),
        ("sheet_locator", C_openxml_str),
        ("max_archive_bytes", ctypes.c_uint64),
        ("max_part_bytes", ctypes.c_uint64),
        ("max_row_bytes", ctypes.c_uint64),
        ("max_shared_string_bytes", ctypes.c_uint64),
        ("start_row0", ctypes.c_uint32),
        ("max_rows", ctypes.c_uint32),
        ("limit", ctypes.c_uint32),
        ("max_cols", ctypes.c_uint32),
        ("action", ctypes.c_uint8),
        ("include_empty", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]

class C_openxml_cmd_sheet_set_formula(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("range", C_openxml_str),
        ("cell", C_openxml_str),
        ("formula", C_openxml_str),
        ("cached_value", ctypes.c_uint64),
        ("formula_type", C_openxml_str),
        ("spill_range", C_openxml_str),
        ("cached_values", ctypes.c_uint64),
        ("array", ctypes.c_uint8),
        ("dynamic_array", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]

class C_openxml_cmd_sheet_fill_formula_down(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("source", C_openxml_str),
        ("count", ctypes.c_uint32),
        ("until_row0", ctypes.c_uint32),
    ]

class C_openxml_cmd_sheet_calculate(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("cells", ctypes.c_uint64),
        ("max_formula_count", ctypes.c_uint32),
        ("max_evaluation_steps", ctypes.c_uint32),
    ]

class C_openxml_cmd_sheet_manage_defined_names(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("name", C_openxml_str),
        ("formula", C_openxml_str),
        ("sheet_scope", C_openxml_str),
        ("action", ctypes.c_uint8),
        ("hidden", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]

class C_openxml_cmd_sheet_inspect_formula(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("cell", C_openxml_str),
        ("formula", C_openxml_str),
        ("action", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_sheet_insert_rows(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("copy_format_from", C_openxml_str),
        ("index_row0", ctypes.c_uint32),
        ("count", ctypes.c_uint32),
    ]

class C_openxml_cmd_sheet_delete_rows(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("index_row0", ctypes.c_uint32),
        ("count", ctypes.c_uint32),
    ]

class C_openxml_cmd_sheet_set_row_col_state(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("axis", C_openxml_str),
        ("start", ctypes.c_uint32),
        ("end", ctypes.c_uint32),
        ("outline_level", ctypes.c_uint32),
        ("hidden", ctypes.c_uint8),
        ("collapsed", ctypes.c_uint8),
        ("summary_below", ctypes.c_uint8),
        ("summary_right", ctypes.c_uint8),
    ]

class C_openxml_cmd_sheet_insert_columns(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("index_col0", ctypes.c_uint32),
        ("count", ctypes.c_uint32),
    ]

class C_openxml_cmd_sheet_delete_columns(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("index_col0", ctypes.c_uint32),
        ("count", ctypes.c_uint32),
    ]

class C_openxml_cmd_sheet_set_dimensions(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("row_heights_emu", C_openxml_slice),
        ("column_widths_emu", C_openxml_slice),
        ("auto_fit_columns", ctypes.c_uint64),
    ]

class C_openxml_cmd_sheet_freeze_panes(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("rows", ctypes.c_uint32),
        ("columns", ctypes.c_uint32),
    ]

class C_openxml_cmd_sheet_inspect_layout(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("row_range", C_openxml_slice),
        ("col_range", C_openxml_slice),
        ("include_print", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_sheet_add_table(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("range", C_openxml_str),
        ("name", C_openxml_str),
        ("style", C_openxml_str),
        ("totals_row", ctypes.c_uint64),
        ("has_header", ctypes.c_uint8),
        ("show_row_stripes", ctypes.c_uint8),
        ("show_column_stripes", ctypes.c_uint8),
        ("show_first_column", ctypes.c_uint8),
        ("show_last_column", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 3),
    ]

class C_openxml_cmd_sheet_resize_table(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("name", C_openxml_str),
        ("range", C_openxml_str),
    ]

class C_openxml_cmd_sheet_rename_table(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("name", C_openxml_str),
        ("new_name", C_openxml_str),
        ("new_display_name", C_openxml_str),
    ]

class C_openxml_cmd_sheet_bind_table_data(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("name", C_openxml_str),
        ("headers", C_openxml_slice),
        ("rows", ctypes.c_uint64),
        ("auto_resize", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_sheet_read_table_data(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("name", C_openxml_str),
    ]

class C_openxml_cmd_sheet_set_style(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("range", C_openxml_str),
        ("style", ctypes.c_uint64),
        ("clear_existing", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_sheet_set_number_format(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("range", C_openxml_str),
        ("format_code", C_openxml_str),
    ]

class C_openxml_cmd_sheet_inspect_styles(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("scope", C_openxml_str),
        ("sheet_locator", C_openxml_str),
        ("range", C_openxml_str),
        ("resolve", C_openxml_str),
        ("used_only", ctypes.c_uint8),
        ("sparse", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]

class C_openxml_cmd_sheet_set_autofilter(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("range", C_openxml_str),
        ("filter_values", ctypes.c_uint64),
        ("custom_rule", ctypes.c_uint64),
        ("clear", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_sheet_sort_range(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("range", C_openxml_str),
        ("keys", ctypes.c_uint64),
    ]

class C_openxml_cmd_sheet_add_data_validation(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("range", C_openxml_str),
        ("items", ctypes.c_uint64),
        ("list_range", C_openxml_str),
        ("formula1", C_openxml_str),
        ("formula2", C_openxml_str),
        ("comparison", C_openxml_str),
        ("input_title", C_openxml_str),
        ("input_message", C_openxml_str),
        ("error_title", C_openxml_str),
        ("error_message", C_openxml_str),
        ("kind", ctypes.c_uint8),
        ("audit", ctypes.c_uint8),
        ("allow_blank", ctypes.c_uint8),
        ("show_dropdown", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_cmd_sheet_add_conditional_format(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("range", C_openxml_str),
        ("kind", C_openxml_str),
        ("comparison", C_openxml_str),
        ("formula1", C_openxml_str),
        ("formula2", C_openxml_str),
        ("fill", C_openxml_str),
        ("icon_set", C_openxml_str),
        ("color_rgba8", ctypes.c_uint32),
        ("min_color_rgba8", ctypes.c_uint32),
        ("mid_color_rgba8", ctypes.c_uint32),
        ("max_color_rgba8", ctypes.c_uint32),
        ("bar_color_rgba8", ctypes.c_uint32),
        ("bold", ctypes.c_uint8),
        ("italic", ctypes.c_uint8),
        ("show_value", ctypes.c_uint8),
        ("reverse", ctypes.c_uint8),
    ]

class C_openxml_cmd_sheet_inspect_objects(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("categories", C_openxml_slice),
    ]

class C_openxml_cmd_sheet_protect_sheet(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("password", C_openxml_str),
        ("scope", ctypes.c_uint8),
        ("action", ctypes.c_uint8),
        ("lock_structure", ctypes.c_uint8),
        ("lock_windows", ctypes.c_uint8),
        ("select_locked_cells", ctypes.c_uint8),
        ("select_unlocked_cells", ctypes.c_uint8),
        ("format_cells", ctypes.c_uint8),
        ("sort", ctypes.c_uint8),
        ("autofilter", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_sheet_configure_print(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("paper_size", C_openxml_str),
        ("orientation", C_openxml_str),
        ("print_area", ctypes.c_uint64),
        ("print_title_rows", ctypes.c_uint64),
        ("print_title_cols", ctypes.c_uint64),
        ("header_footer", ctypes.c_uint64),
        ("print_options", ctypes.c_uint64),
        ("row_page_breaks", ctypes.c_uint64),
        ("col_page_breaks", ctypes.c_uint64),
        ("scale", ctypes.c_uint32),
        ("fit_to_width_pages", ctypes.c_uint32),
        ("fit_to_height_pages", ctypes.c_uint32),
        ("first_page_number", ctypes.c_uint32),
        ("black_and_white", ctypes.c_uint8),
        ("draft", ctypes.c_uint8),
        ("clear_page_breaks", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 5),
    ]

class C_openxml_cmd_sheet_manage_notes(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("cell", C_openxml_str),
        ("author", C_openxml_str),
        ("text", C_openxml_str),
        ("action", ctypes.c_uint8),
        ("visible", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]

class C_openxml_cmd_sheet_manage_threaded_comments(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("cell", C_openxml_str),
        ("comment_id", C_openxml_str),
        ("parent_comment_id", C_openxml_str),
        ("author", C_openxml_str),
        ("text", C_openxml_str),
        ("timestamp_utc", C_openxml_str),
        ("action", ctypes.c_uint8),
        ("done", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]

class C_openxml_cmd_sheet_add_chart(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("chart_type", C_openxml_str),
        ("secondary_chart_type", C_openxml_str),
        ("anchor", ctypes.c_uint64),
        ("title", C_openxml_str),
        ("legend", C_openxml_str),
        ("series", ctypes.c_uint64),
        ("secondary_series", ctypes.c_uint64),
        ("data_labels", ctypes.c_uint64),
        ("value_axis", ctypes.c_uint64),
        ("category_axis", ctypes.c_uint64),
        ("secondary_value_axis", ctypes.c_uint64),
    ]

class C_openxml_cmd_sheet_add_image(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("source_resource", C_openxml_str),
        ("fallback_source_resource", C_openxml_str),
        ("svg_source_resource", C_openxml_str),
        ("anchor", ctypes.c_uint64),
        ("name", C_openxml_str),
        ("alt_text", C_openxml_str),
    ]

class C_openxml_cmd_sheet_extract_images(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("image_id", C_openxml_str),
        ("action", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_sheet_inspect_chart(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("chart_locator", C_openxml_str),
    ]

class C_openxml_cmd_sheet_update_chart_data(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("chart_locator", C_openxml_str),
        ("chart_type", C_openxml_str),
        ("secondary_chart_type", C_openxml_str),
        ("title", C_openxml_str),
        ("legend", C_openxml_str),
        ("categories", C_openxml_slice),
        ("series", ctypes.c_uint64),
        ("secondary_series", ctypes.c_uint64),
        ("data_labels", ctypes.c_uint64),
        ("value_axis", ctypes.c_uint64),
        ("category_axis", ctypes.c_uint64),
        ("secondary_value_axis", ctypes.c_uint64),
    ]

class C_openxml_cmd_sheet_add_pivot_table(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("name", C_openxml_str),
        ("source_sheet", C_openxml_str),
        ("source_range", C_openxml_str),
        ("target_cell", C_openxml_str),
        ("rows", C_openxml_slice),
        ("columns", C_openxml_slice),
        ("values", ctypes.c_uint64),
        ("filters", C_openxml_slice),
        ("style", C_openxml_str),
        ("show_row_grand_totals", ctypes.c_uint8),
        ("show_col_grand_totals", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]

class C_openxml_cmd_sheet_inspect_pivot(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("name", C_openxml_str),
    ]

class C_openxml_cmd_sheet_refresh_pivot(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("sheet_locator", C_openxml_str),
        ("name", C_openxml_str),
        ("source_sheet", C_openxml_str),
        ("source_range", C_openxml_str),
    ]

class C_openxml_cmd_deck_add_slide(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("layout", C_openxml_str),
        ("position", ctypes.c_uint64),
        ("after", ctypes.c_uint64),
    ]

class C_openxml_cmd_deck_duplicate_slide(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("position", ctypes.c_uint64),
    ]

class C_openxml_cmd_deck_delete_slide(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
    ]

class C_openxml_cmd_deck_move_slide(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("after", ctypes.c_uint64),
        ("before", ctypes.c_uint64),
        ("to_index", ctypes.c_uint32),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_cmd_deck_import_slide(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("source_data", C_openxml_slice),
        ("source_path", C_openxml_str),
        ("source_slides", ctypes.c_uint64),
        ("source_slide_index", ctypes.c_uint32),
        ("insert_index", ctypes.c_uint32),
    ]

class C_openxml_cmd_deck_set_slide_size(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("preset", C_openxml_str),
        ("width_emu", ctypes.c_int64),
        ("height_emu", ctypes.c_int64),
    ]

class C_openxml_cmd_deck_set_slide_hidden(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("hidden", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_deck_set_slide_background(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("kind", C_openxml_str),
        ("start", C_openxml_str),
        ("end", C_openxml_str),
        ("angle_deg", ctypes.c_double),
        ("color_rgba8", ctypes.c_uint32),
        ("alpha_pct100k", ctypes.c_int32),
    ]

class C_openxml_cmd_deck_list_layouts(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
    ]

class C_openxml_cmd_deck_inspect_theme(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("include_placeholders", ctypes.c_uint8),
        ("include_text_styles", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]

class C_openxml_cmd_deck_inspect_slide(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("shape_ids", C_openxml_slice),
        ("include_background", ctypes.c_uint8),
        ("include_shapes", ctypes.c_uint8),
        ("include_text_runs", ctypes.c_uint8),
        ("include_notes", ctypes.c_uint8),
        ("include_comments", ctypes.c_uint8),
        ("include_transition", ctypes.c_uint8),
        ("include_animations", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 1),
    ]

class C_openxml_cmd_deck_set_theme_colors_fonts(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("master_locator", C_openxml_str),
        ("theme_locator", C_openxml_str),
        ("theme_name", C_openxml_str),
        ("colors", ctypes.c_uint64),
        ("major_latin_font", C_openxml_str),
        ("major_east_asia_font", C_openxml_str),
        ("major_complex_script_font", C_openxml_str),
        ("minor_latin_font", C_openxml_str),
        ("minor_east_asia_font", C_openxml_str),
        ("minor_complex_script_font", C_openxml_str),
    ]

class C_openxml_cmd_deck_edit_master_layout(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("master_locator", C_openxml_str),
        ("layout_locator", C_openxml_str),
        ("name", C_openxml_str),
        ("background_kind", C_openxml_str),
        ("background_start", C_openxml_str),
        ("background_end", C_openxml_str),
        ("background_angle_deg", ctypes.c_double),
        ("text_styles", ctypes.c_uint64),
        ("background_color_rgba8", ctypes.c_uint32),
        ("background_alpha_pct100k", ctypes.c_int32),
        ("show_master_shapes", ctypes.c_uint8),
        ("preserve", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]

class C_openxml_cmd_deck_clone_layout(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("source_layout_locator", C_openxml_str),
        ("name", C_openxml_str),
        ("target_master_locator", C_openxml_str),
        ("type_attr", C_openxml_str),
        ("preserve", ctypes.c_uint8),
        ("show_master_shapes", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]

class C_openxml_cmd_deck_set_placeholder_text(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("placeholder_locator", C_openxml_str),
        ("text", C_openxml_str),
        ("paragraphs", ctypes.c_uint64),
    ]

class C_openxml_cmd_deck_set_shape_text(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 3),
        ("shape_locator", C_openxml_str),
        ("slide_locator", C_openxml_str),
        ("text", C_openxml_str),
        ("paragraphs", ctypes.c_uint64),
        ("runs", ctypes.c_uint64),
        ("font", C_openxml_str),
        ("east_asia_font", C_openxml_str),
        ("complex_script_font", C_openxml_str),
        ("underline", C_openxml_str),
        ("alignment", C_openxml_str),
        ("vertical_alignment", C_openxml_str),
        ("word_wrap", C_openxml_str),
        ("auto_fit", C_openxml_str),
        ("insets", ctypes.c_uint64),
        ("bullet", ctypes.c_uint64),
        ("text_body", ctypes.c_uint64),
        ("body_pr", ctypes.c_uint64),
        ("style", ctypes.c_uint64),
        ("size_pt100", ctypes.c_int32),
        ("color_rgba8", ctypes.c_uint32),
        ("append", ctypes.c_uint8),
        ("bold", ctypes.c_uint8),
        ("italic", ctypes.c_uint8),
        ("strike", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_cmd_deck_read_text(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("query", C_openxml_str),
        ("match_case", ctypes.c_uint8),
        ("include_tables", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]

class C_openxml_cmd_deck_replace_text(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("old", C_openxml_str),
        ("replacement", C_openxml_str),
        ("shape_locator", C_openxml_str),
        ("slide_locator", C_openxml_str),
        ("expected_count", ctypes.c_uint32),
        ("match_case", ctypes.c_uint8),
        ("whole_word", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 2),
    ]

class C_openxml_cmd_deck_add_text_box(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 3),
        ("slide_locator", C_openxml_str),
        ("bounds", ctypes.c_uint64),
        ("name", C_openxml_str),
        ("text", C_openxml_str),
        ("paragraphs", ctypes.c_uint64),
        ("runs", ctypes.c_uint64),
        ("font", C_openxml_str),
        ("east_asia_font", C_openxml_str),
        ("complex_script_font", C_openxml_str),
        ("underline", C_openxml_str),
        ("alignment", C_openxml_str),
        ("vertical_alignment", C_openxml_str),
        ("word_wrap", C_openxml_str),
        ("auto_fit", C_openxml_str),
        ("insets", ctypes.c_uint64),
        ("bullet", ctypes.c_uint64),
        ("shadow", ctypes.c_uint64),
        ("text_body", ctypes.c_uint64),
        ("body_pr", ctypes.c_uint64),
        ("style", ctypes.c_uint64),
        ("size_pt100", ctypes.c_int32),
        ("color_rgba8", ctypes.c_uint32),
        ("bold", ctypes.c_uint8),
        ("italic", ctypes.c_uint8),
        ("strike", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 5),
    ]

class C_openxml_cmd_deck_fill_template(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("data", ctypes.c_uint64),
        ("slides", ctypes.c_uint64),
    ]

class C_openxml_cmd_deck_bind_slide_data(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slides", ctypes.c_uint64),
    ]

class C_openxml_cmd_deck_set_list_style(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("shape_locator", C_openxml_str),
        ("bullet", ctypes.c_uint64),
        ("paragraph_indices", ctypes.c_uint64),
        ("margin_left_emu", ctypes.c_int64),
        ("first_line_indent_emu", ctypes.c_int64),
        ("level", ctypes.c_uint32),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_cmd_deck_add_shape(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 3),
        ("slide_locator", C_openxml_str),
        ("preset", C_openxml_str),
        ("bounds", ctypes.c_uint64),
        ("name", C_openxml_str),
        ("fill", ctypes.c_uint64),
        ("line", ctypes.c_uint64),
        ("text", C_openxml_str),
        ("paragraphs", ctypes.c_uint64),
        ("runs", ctypes.c_uint64),
        ("font", C_openxml_str),
        ("east_asia_font", C_openxml_str),
        ("complex_script_font", C_openxml_str),
        ("underline", C_openxml_str),
        ("alignment", C_openxml_str),
        ("vertical_alignment", C_openxml_str),
        ("word_wrap", C_openxml_str),
        ("auto_fit", C_openxml_str),
        ("insets", ctypes.c_uint64),
        ("bullet", ctypes.c_uint64),
        ("shadow", ctypes.c_uint64),
        ("text_body", ctypes.c_uint64),
        ("body_pr", ctypes.c_uint64),
        ("style", ctypes.c_uint64),
        ("corner_radius", ctypes.c_double),
        ("corner_radius_emu", ctypes.c_int64),
        ("adjustments", ctypes.c_uint64),
        ("corner_radius_pt100", ctypes.c_int32),
        ("size_pt100", ctypes.c_int32),
        ("color_rgba8", ctypes.c_uint32),
        ("bold", ctypes.c_uint8),
        ("italic", ctypes.c_uint8),
        ("strike", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 1),
    ]

class C_openxml_cmd_deck_set_shape_fill(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("shape_locator", C_openxml_str),
        ("fill", ctypes.c_uint64),
    ]

class C_openxml_cmd_deck_set_shape_shadow(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("shape_locator", C_openxml_str),
        ("shadow", ctypes.c_uint64),
    ]

class C_openxml_cmd_deck_set_shape_geometry(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("shape_locator", C_openxml_str),
        ("bounds", ctypes.c_uint64),
        ("rotation", ctypes.c_double),
        ("flip_h", ctypes.c_uint8),
        ("flip_v", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]

class C_openxml_cmd_deck_delete_shape(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("shape_locator", C_openxml_str),
    ]

class C_openxml_cmd_deck_group_shapes(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("shapes", C_openxml_slice),
        ("name", C_openxml_str),
    ]

class C_openxml_cmd_deck_ungroup_shape(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("shape_locator", C_openxml_str),
    ]

class C_openxml_cmd_deck_add_connector(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("preset", C_openxml_str),
        ("name", C_openxml_str),
        ("start", ctypes.c_uint64),
        ("end", ctypes.c_uint64),
        ("line", ctypes.c_uint64),
        ("start_arrow", C_openxml_str),
        ("end_arrow", C_openxml_str),
    ]

class C_openxml_cmd_deck_bind_connector(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("start", ctypes.c_uint64),
        ("end", ctypes.c_uint64),
        ("connector_id", ctypes.c_uint32),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_cmd_deck_align_shapes(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("shapes", C_openxml_slice),
        ("kind", C_openxml_str),
        ("reference", C_openxml_str),
    ]

class C_openxml_cmd_deck_set_shape_hyperlink(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("shape_locator", C_openxml_str),
        ("slide_locator", C_openxml_str),
        ("kind", C_openxml_str),
        ("url", C_openxml_str),
        ("tooltip", C_openxml_str),
        ("target_slide_id", ctypes.c_uint32),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_cmd_deck_set_shape_zorder(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("shape_locator", C_openxml_str),
        ("slide_locator", C_openxml_str),
        ("action", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_deck_set_shape_metadata(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("shape_locator", C_openxml_str),
        ("slide_locator", C_openxml_str),
        ("alt_text", C_openxml_str),
        ("title", C_openxml_str),
        ("hidden", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_deck_add_table(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("bounds", ctypes.c_uint64),
        ("data", ctypes.c_uint64),
        ("style", C_openxml_str),
        ("header_row", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_deck_update_table_cells(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("shape_locator", C_openxml_str),
        ("data", ctypes.c_uint64),
        ("col_widths_emu", C_openxml_slice),
        ("row_heights_emu", C_openxml_slice),
        ("cell_styles", ctypes.c_uint64),
        ("start_row0", ctypes.c_uint32),
        ("start_col0", ctypes.c_uint32),
    ]

class C_openxml_cmd_deck_merge_table_cells(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("shape_locator", C_openxml_str),
        ("start_row0", ctypes.c_uint32),
        ("start_col0", ctypes.c_uint32),
        ("end_row0", ctypes.c_uint32),
        ("end_col0", ctypes.c_uint32),
        ("row_span", ctypes.c_uint32),
        ("col_span", ctypes.c_uint32),
    ]

class C_openxml_cmd_deck_insert_table_rows(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("shape_locator", C_openxml_str),
        ("slide_locator", C_openxml_str),
        ("rows", ctypes.c_uint64),
        ("height_emu", ctypes.c_int64),
        ("merge_policy", C_openxml_str),
        ("index_row0", ctypes.c_uint32),
        ("copy_style_from_row0", ctypes.c_uint32),
    ]

class C_openxml_cmd_deck_delete_table_rows(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("shape_locator", C_openxml_str),
        ("slide_locator", C_openxml_str),
        ("merge_policy", C_openxml_str),
        ("index_row0", ctypes.c_uint32),
        ("count", ctypes.c_uint32),
    ]

class C_openxml_cmd_deck_insert_table_columns(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("shape_locator", C_openxml_str),
        ("slide_locator", C_openxml_str),
        ("width_emu", ctypes.c_int64),
        ("values", ctypes.c_uint64),
        ("index_col0", ctypes.c_uint32),
        ("count", ctypes.c_uint32),
    ]

class C_openxml_cmd_deck_delete_table_columns(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("shape_locator", C_openxml_str),
        ("slide_locator", C_openxml_str),
        ("index_col0", ctypes.c_uint32),
        ("count", ctypes.c_uint32),
    ]

class C_openxml_cmd_deck_inspect_table(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("shape_locator", C_openxml_str),
    ]

class C_openxml_cmd_deck_add_image(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("source_resource", C_openxml_str),
        ("fallback_source_resource", C_openxml_str),
        ("svg_source_resource", C_openxml_str),
        ("bounds", ctypes.c_uint64),
        ("name", C_openxml_str),
        ("alt_text", C_openxml_str),
    ]

class C_openxml_cmd_deck_replace_image(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("shape_locator", C_openxml_str),
        ("source_resource", C_openxml_str),
        ("fit", C_openxml_str),
    ]

class C_openxml_cmd_deck_set_image_crop(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("shape_locator", C_openxml_str),
        ("slide_locator", C_openxml_str),
        ("left_pct100k", ctypes.c_int32),
        ("top_pct100k", ctypes.c_int32),
        ("right_pct100k", ctypes.c_int32),
        ("bottom_pct100k", ctypes.c_int32),
    ]

class C_openxml_cmd_deck_extract_images(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("image_id", C_openxml_str),
        ("action", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_deck_add_ole_object(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("data", C_openxml_slice),
        ("path", C_openxml_str),
        ("name", C_openxml_str),
        ("prog_id", C_openxml_str),
        ("extension", C_openxml_str),
        ("content_type", C_openxml_str),
        ("bounds", ctypes.c_uint64),
        ("icon_source", ctypes.c_uint64),
        ("show_as_icon", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_deck_add_chart(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("bounds", ctypes.c_uint64),
        ("chart_type", C_openxml_str),
        ("categories", C_openxml_slice),
        ("series", ctypes.c_uint64),
        ("title", C_openxml_str),
        ("legend", ctypes.c_uint64),
        ("data_labels", ctypes.c_uint64),
        ("value_axis", ctypes.c_uint64),
        ("category_axis", ctypes.c_uint64),
        ("title_overlay", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_deck_update_chart_data(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("shape_locator", C_openxml_str),
        ("categories", C_openxml_slice),
        ("series", ctypes.c_uint64),
        ("title", C_openxml_str),
        ("legend", ctypes.c_uint64),
        ("data_labels", ctypes.c_uint64),
        ("value_axis", ctypes.c_uint64),
        ("category_axis", ctypes.c_uint64),
        ("title_overlay", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_deck_inspect_chart(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("shape_locator", C_openxml_str),
    ]

class C_openxml_cmd_deck_inspect_smart_art(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("shape_locator", C_openxml_str),
    ]

class C_openxml_cmd_deck_edit_smart_art(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("shape_locator", C_openxml_str),
        ("node_id", C_openxml_str),
        ("parent_id", C_openxml_str),
        ("text", C_openxml_str),
        ("fill_hex", C_openxml_str),
        ("line_hex", C_openxml_str),
        ("text_hex", C_openxml_str),
        ("layout_kind", C_openxml_str),
        ("bounds", ctypes.c_uint64),
        ("insert_index", ctypes.c_int32),
        ("action", ctypes.c_uint8),
        ("delete_subtree", ctypes.c_uint8),
        ("reserved", ctypes.c_uint16),
    ]

class C_openxml_cmd_deck_add_av_media(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("data", C_openxml_slice),
        ("path", C_openxml_str),
        ("poster_source_resource", C_openxml_str),
        ("extension", C_openxml_str),
        ("content_type", C_openxml_str),
        ("name", C_openxml_str),
        ("alt_text", C_openxml_str),
        ("bounds", ctypes.c_uint64),
        ("volume_pct100k", ctypes.c_int32),
        ("reserved0", ctypes.c_uint32),
        ("media_kind", ctypes.c_uint8),
        ("auto_play", ctypes.c_uint8),
        ("loop", ctypes.c_uint8),
        ("muted", ctypes.c_uint8),
        ("full_screen", ctypes.c_uint8),
        ("show_when_stopped", ctypes.c_uint8),
        ("reserved", ctypes.c_uint16),
    ]

class C_openxml_cmd_deck_manage_slide_notes(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("text", C_openxml_str),
        ("action", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_deck_set_transition(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("kind", C_openxml_str),
        ("speed", C_openxml_str),
        ("direction", C_openxml_str),
        ("duration_ms", ctypes.c_uint32),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_cmd_deck_add_animation(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("shape_locator", C_openxml_str),
        ("category", C_openxml_str),
        ("effect", C_openxml_str),
        ("trigger", C_openxml_str),
        ("duration_ms", ctypes.c_uint32),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_cmd_deck_manage_comments(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("text", C_openxml_str),
        ("author", C_openxml_str),
        ("initials", C_openxml_str),
        ("timestamp_utc", C_openxml_str),
        ("parent_comment_id", C_openxml_str),
        ("comment_id", C_openxml_str),
        ("x", ctypes.c_uint32),
        ("y", ctypes.c_uint32),
        ("action", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_deck_inspect_animations(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("shape_locator", C_openxml_str),
    ]

class C_openxml_cmd_deck_remove_animation(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_locator", C_openxml_str),
        ("shape_locator", C_openxml_str),
        ("node_id", ctypes.c_uint32),
        ("clear_all", ctypes.c_uint8),
        ("remove_transition", ctypes.c_uint8),
        ("reserved", ctypes.c_uint16),
    ]

class C_openxml_cmd_package_open_flat_opc(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("xml", C_openxml_str),
        ("session", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_package_save_flat_opc(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
    ]

class C_openxml_cmd_word_replace_textbox_text(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("shape_locator", C_openxml_str),
        ("old", C_openxml_str),
        ("replacement", C_openxml_str),
        ("match_case", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_word_add_document_task(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("comment_id", C_openxml_str),
        ("assignee", C_openxml_str),
        ("due_utc", C_openxml_str),
    ]

class C_openxml_cmd_word_update_document_task(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("task_id", C_openxml_str),
        ("assignee", C_openxml_str),
        ("done", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]

class C_openxml_cmd_word_insert_drawing_tree(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("anchor_locator", C_openxml_str),
        ("drawing", ctypes.c_uint64),
        ("bounds", ctypes.c_uint64),
    ]

class C_openxml_cmd_word_format_drawing(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("shape_locator", C_openxml_str),
        ("dash", C_openxml_str),
        ("line_cap", C_openxml_str),
        ("start_arrow", C_openxml_str),
        ("end_arrow", C_openxml_str),
        ("alignment", C_openxml_str),
        ("opacity_pct100k", ctypes.c_int32),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_cmd_word_inspect_omml(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("anchor_locator", C_openxml_str),
    ]

class C_openxml_cmd_word_read_story(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("story", C_openxml_str),
        ("part_uri", C_openxml_str),
        ("offset", ctypes.c_uint64),
        ("limit", ctypes.c_uint32),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]

class C_openxml_cmd_deck_read_slide(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("slide_index0", ctypes.c_uint32),
        ("include_notes", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 3),
    ]

class C_openxml_cmd_package_patch_intent(ctypes.Structure):
    _fields_ = [
        ("hdr", C_openxml_hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("host_token", C_openxml_str),
        ("expected_revision", ctypes.c_uint64),
        ("selection_hash", C_openxml_str),
    ]

STRUCT_CLASSES: dict[str, type[ctypes.Structure]] = {
    "openxml_hdr_t": C_openxml_hdr,
    "openxml_str_t": C_openxml_str,
    "openxml_slice_t": C_openxml_slice,
    "openxml_operation_info_t": C_openxml_operation_info,
    "openxml_bounds_t": C_openxml_bounds,
    "openxml_value_node_t": C_openxml_value_node,
    "openxml_value_tree_t": C_openxml_value_tree,
    "openxml_result_view_t": C_openxml_result_view,
    "openxml_publish_key_t": C_openxml_publish_key,
    "openxml_publish_receipt_t": C_openxml_publish_receipt,
    "openxml_validation_report_t": C_openxml_validation_report,
    "openxml_validation_issue_t": C_openxml_validation_issue,
    "openxml_borrow_t": C_openxml_borrow,
    "openxml_view_pins_t": C_openxml_view_pins,
    "openxml_change_set_t": C_openxml_change_set,
    "openxml_part_change_t": C_openxml_part_change,
    "openxml_error_detail_t": C_openxml_error_detail,
    "openxml_durable_uid_t": C_openxml_durable_uid,
    "openxml_env_options_t": C_openxml_env_options,
    "openxml_open_options_t": C_openxml_open_options,
    "openxml_doc_info_t": C_openxml_doc_info,
    "openxml_word_writer_options_t": C_openxml_word_writer_options,
    "openxml_sheet_stream_writer_options_t": C_openxml_sheet_stream_writer_options,
    "openxml_sheet_stream_reader_options_t": C_openxml_sheet_stream_reader_options,
    "openxml_slide_reader_options_t": C_openxml_slide_reader_options,
    "openxml_slide_stream_shape_t": C_openxml_slide_stream_shape,
    "openxml_slide_stream_page_t": C_openxml_slide_stream_page,
    "openxml_slide_reader_stats_t": C_openxml_slide_reader_stats,
    "openxml_word_story_reader_options_t": C_openxml_word_story_reader_options,
    "openxml_word_story_paragraph_t": C_openxml_word_story_paragraph,
    "openxml_word_story_reader_stats_t": C_openxml_word_story_reader_stats,
    "openxml_sheet_stream_cell_t": C_openxml_sheet_stream_cell,
    "openxml_sheet_stream_row_t": C_openxml_sheet_stream_row,
    "openxml_sheet_stream_stats_t": C_openxml_sheet_stream_stats,
    "openxml_sheet_render_query_t": C_openxml_sheet_render_query,
    "openxml_sheet_render_row_metric_t": C_openxml_sheet_render_row_metric,
    "openxml_sheet_render_col_metric_t": C_openxml_sheet_render_col_metric,
    "openxml_sheet_render_merge_range_t": C_openxml_sheet_render_merge_range,
    "openxml_sheet_render_layout_view_t": C_openxml_sheet_render_layout_view,
    "openxml_sheet_render_theme_color_t": C_openxml_sheet_render_theme_color,
    "openxml_sheet_render_style_entry_t": C_openxml_sheet_render_style_entry,
    "openxml_sheet_render_styles_view_t": C_openxml_sheet_render_styles_view,
    "openxml_sheet_render_cell_t": C_openxml_sheet_render_cell,
    "openxml_sheet_render_resource_t": C_openxml_sheet_render_resource,
    "openxml_sheet_render_values_view_t": C_openxml_sheet_render_values_view,
    "openxml_deck_render_query_t": C_openxml_deck_render_query,
    "openxml_deck_render_theme_color_t": C_openxml_deck_render_theme_color,
    "openxml_deck_render_theme_t": C_openxml_deck_render_theme,
    "openxml_deck_render_master_t": C_openxml_deck_render_master,
    "openxml_deck_render_layout_t": C_openxml_deck_render_layout,
    "openxml_deck_render_slide_summary_t": C_openxml_deck_render_slide_summary,
    "openxml_deck_render_presentation_view_t": C_openxml_deck_render_presentation_view,
    "openxml_deck_render_shape_t": C_openxml_deck_render_shape,
    "openxml_deck_render_paragraph_t": C_openxml_deck_render_paragraph,
    "openxml_deck_render_run_t": C_openxml_deck_render_run,
    "openxml_deck_render_table_t": C_openxml_deck_render_table,
    "openxml_deck_render_table_cell_t": C_openxml_deck_render_table_cell,
    "openxml_deck_render_chart_t": C_openxml_deck_render_chart,
    "openxml_deck_render_chart_series_t": C_openxml_deck_render_chart_series,
    "openxml_deck_render_resource_t": C_openxml_deck_render_resource,
    "openxml_deck_render_slide_view_t": C_openxml_deck_render_slide_view,
    "openxml_word_render_query_t": C_openxml_word_render_query,
    "openxml_word_render_theme_color_t": C_openxml_word_render_theme_color,
    "openxml_word_render_style_entry_t": C_openxml_word_render_style_entry,
    "openxml_word_render_styles_view_t": C_openxml_word_render_styles_view,
    "openxml_word_render_numbering_level_t": C_openxml_word_render_numbering_level,
    "openxml_word_render_numbering_def_t": C_openxml_word_render_numbering_def,
    "openxml_word_render_numbering_item_t": C_openxml_word_render_numbering_item,
    "openxml_word_render_numbering_view_t": C_openxml_word_render_numbering_view,
    "openxml_word_render_header_footer_ref_t": C_openxml_word_render_header_footer_ref,
    "openxml_word_render_section_t": C_openxml_word_render_section,
    "openxml_word_render_layout_view_t": C_openxml_word_render_layout_view,
    "openxml_word_render_table_t": C_openxml_word_render_table,
    "openxml_word_render_table_row_t": C_openxml_word_render_table_row,
    "openxml_word_render_table_cell_t": C_openxml_word_render_table_cell,
    "openxml_word_render_tables_view_t": C_openxml_word_render_tables_view,
    "openxml_word_render_paragraph_t": C_openxml_word_render_paragraph,
    "openxml_word_render_run_t": C_openxml_word_render_run,
    "openxml_word_render_text_view_t": C_openxml_word_render_text_view,
    "openxml_word_render_field_t": C_openxml_word_render_field,
    "openxml_word_render_fields_view_t": C_openxml_word_render_fields_view,
    "openxml_word_render_bookmark_t": C_openxml_word_render_bookmark,
    "openxml_word_render_bookmarks_view_t": C_openxml_word_render_bookmarks_view,
    "openxml_word_render_media_item_t": C_openxml_word_render_media_item,
    "openxml_word_render_media_view_t": C_openxml_word_render_media_view,
    "openxml_edit_receipt_t": C_openxml_edit_receipt,
    "openxml_matrix_write_receipt_t": C_openxml_matrix_write_receipt,
    "openxml_resolved_run_style_t": C_openxml_resolved_run_style,
    "openxml_omml_node_t": C_openxml_omml_node,
    "openxml_omml_props_t": C_openxml_omml_props,
    "openxml_omml_tree_t": C_openxml_omml_tree,
    "openxml_cell_value_t": C_openxml_cell_value,
    "openxml_session_options_t": C_openxml_session_options,
    "openxml_host_fence_t": C_openxml_host_fence,
    "openxml_session_info_t": C_openxml_session_info,
    "openxml_live_patch_info_t": C_openxml_live_patch_info,
    "openxml_cmd_word_insert_columns_t": C_openxml_cmd_word_insert_columns,
    "openxml_cmd_word_insert_omml_t": C_openxml_cmd_word_insert_omml,
    "openxml_sheet_matrix_write_req_t": C_openxml_sheet_matrix_write_req,
    "openxml_cmd_word_inspect_style_t": C_openxml_cmd_word_inspect_style,
    "openxml_cmd_package_get_core_properties_t": C_openxml_cmd_package_get_core_properties,
    "openxml_cmd_package_set_core_properties_t": C_openxml_cmd_package_set_core_properties,
    "openxml_cmd_package_remove_personal_info_t": C_openxml_cmd_package_remove_personal_info,
    "openxml_cmd_package_remove_comments_t": C_openxml_cmd_package_remove_comments,
    "openxml_cmd_package_copy_package_t": C_openxml_cmd_package_copy_package,
    "openxml_cmd_package_validate_t": C_openxml_cmd_package_validate,
    "openxml_cmd_package_scan_placeholders_t": C_openxml_cmd_package_scan_placeholders,
    "openxml_cmd_package_list_parts_t": C_openxml_cmd_package_list_parts,
    "openxml_cmd_package_read_part_xml_t": C_openxml_cmd_package_read_part_xml,
    "openxml_cmd_package_write_part_xml_t": C_openxml_cmd_package_write_part_xml,
    "openxml_cmd_package_add_image_resource_t": C_openxml_cmd_package_add_image_resource,
    "openxml_cmd_word_add_paragraph_t": C_openxml_cmd_word_add_paragraph,
    "openxml_cmd_word_add_heading_t": C_openxml_cmd_word_add_heading,
    "openxml_cmd_word_set_text_t": C_openxml_cmd_word_set_text,
    "openxml_cmd_word_replace_text_t": C_openxml_cmd_word_replace_text,
    "openxml_cmd_word_format_text_range_t": C_openxml_cmd_word_format_text_range,
    "openxml_cmd_word_apply_style_t": C_openxml_cmd_word_apply_style,
    "openxml_cmd_word_add_list_t": C_openxml_cmd_word_add_list,
    "openxml_cmd_word_add_markdown_t": C_openxml_cmd_word_add_markdown,
    "openxml_cmd_word_inspect_text_t": C_openxml_cmd_word_inspect_text,
    "openxml_cmd_word_manage_hyperlinks_t": C_openxml_cmd_word_manage_hyperlinks,
    "openxml_cmd_word_delete_block_t": C_openxml_cmd_word_delete_block,
    "openxml_cmd_word_move_block_t": C_openxml_cmd_word_move_block,
    "openxml_cmd_word_split_paragraph_t": C_openxml_cmd_word_split_paragraph,
    "openxml_cmd_word_list_bookmarks_t": C_openxml_cmd_word_list_bookmarks,
    "openxml_cmd_word_replace_bookmark_text_t": C_openxml_cmd_word_replace_bookmark_text,
    "openxml_cmd_word_set_custom_property_t": C_openxml_cmd_word_set_custom_property,
    "openxml_cmd_word_merge_documents_t": C_openxml_cmd_word_merge_documents,
    "openxml_cmd_word_set_header_footer_t": C_openxml_cmd_word_set_header_footer,
    "openxml_cmd_word_configure_section_t": C_openxml_cmd_word_configure_section,
    "openxml_cmd_word_add_page_break_t": C_openxml_cmd_word_add_page_break,
    "openxml_cmd_word_add_watermark_t": C_openxml_cmd_word_add_watermark,
    "openxml_cmd_word_inspect_layout_t": C_openxml_cmd_word_inspect_layout,
    "openxml_cmd_word_define_style_t": C_openxml_cmd_word_define_style,
    "openxml_cmd_word_inspect_numbering_t": C_openxml_cmd_word_inspect_numbering,
    "openxml_cmd_word_set_paragraph_numbering_t": C_openxml_cmd_word_set_paragraph_numbering,
    "openxml_cmd_word_list_fields_t": C_openxml_cmd_word_list_fields,
    "openxml_cmd_word_move_field_t": C_openxml_cmd_word_move_field,
    "openxml_cmd_word_update_field_t": C_openxml_cmd_word_update_field,
    "openxml_cmd_word_validate_references_t": C_openxml_cmd_word_validate_references,
    "openxml_cmd_word_add_toc_t": C_openxml_cmd_word_add_toc,
    "openxml_cmd_word_add_footnote_t": C_openxml_cmd_word_add_footnote,
    "openxml_cmd_word_add_caption_t": C_openxml_cmd_word_add_caption,
    "openxml_cmd_word_inspect_notes_t": C_openxml_cmd_word_inspect_notes,
    "openxml_cmd_word_manage_notes_t": C_openxml_cmd_word_manage_notes,
    "openxml_cmd_word_add_table_t": C_openxml_cmd_word_add_table,
    "openxml_cmd_word_inspect_table_t": C_openxml_cmd_word_inspect_table,
    "openxml_cmd_word_update_table_cells_t": C_openxml_cmd_word_update_table_cells,
    "openxml_cmd_word_insert_table_rows_t": C_openxml_cmd_word_insert_table_rows,
    "openxml_cmd_word_delete_table_rows_t": C_openxml_cmd_word_delete_table_rows,
    "openxml_cmd_word_delete_table_columns_t": C_openxml_cmd_word_delete_table_columns,
    "openxml_cmd_word_merge_table_cells_t": C_openxml_cmd_word_merge_table_cells,
    "openxml_cmd_word_split_table_cell_t": C_openxml_cmd_word_split_table_cell,
    "openxml_cmd_word_add_comment_t": C_openxml_cmd_word_add_comment,
    "openxml_cmd_word_manage_comments_t": C_openxml_cmd_word_manage_comments,
    "openxml_cmd_word_set_track_revisions_t": C_openxml_cmd_word_set_track_revisions,
    "openxml_cmd_word_manage_revisions_t": C_openxml_cmd_word_manage_revisions,
    "openxml_cmd_word_protect_document_t": C_openxml_cmd_word_protect_document,
    "openxml_cmd_word_fill_content_control_t": C_openxml_cmd_word_fill_content_control,
    "openxml_cmd_word_add_content_control_t": C_openxml_cmd_word_add_content_control,
    "openxml_cmd_word_fill_template_t": C_openxml_cmd_word_fill_template,
    "openxml_cmd_word_mail_merge_t": C_openxml_cmd_word_mail_merge,
    "openxml_cmd_word_manage_custom_xml_t": C_openxml_cmd_word_manage_custom_xml,
    "openxml_cmd_word_add_image_t": C_openxml_cmd_word_add_image,
    "openxml_cmd_word_extract_images_t": C_openxml_cmd_word_extract_images,
    "openxml_cmd_word_add_drawing_t": C_openxml_cmd_word_add_drawing,
    "openxml_cmd_word_add_chart_t": C_openxml_cmd_word_add_chart,
    "openxml_cmd_word_add_equation_t": C_openxml_cmd_word_add_equation,
    "openxml_cmd_word_add_ole_object_t": C_openxml_cmd_word_add_ole_object,
    "openxml_cmd_sheet_add_sheet_t": C_openxml_cmd_sheet_add_sheet,
    "openxml_cmd_sheet_rename_sheet_t": C_openxml_cmd_sheet_rename_sheet,
    "openxml_cmd_sheet_delete_sheet_t": C_openxml_cmd_sheet_delete_sheet,
    "openxml_cmd_sheet_set_sheet_properties_t": C_openxml_cmd_sheet_set_sheet_properties,
    "openxml_cmd_sheet_set_workbook_view_t": C_openxml_cmd_sheet_set_workbook_view,
    "openxml_cmd_sheet_move_sheet_t": C_openxml_cmd_sheet_move_sheet,
    "openxml_cmd_sheet_copy_sheet_t": C_openxml_cmd_sheet_copy_sheet,
    "openxml_cmd_sheet_append_rows_t": C_openxml_cmd_sheet_append_rows,
    "openxml_cmd_sheet_clear_range_t": C_openxml_cmd_sheet_clear_range,
    "openxml_cmd_sheet_unmerge_cells_t": C_openxml_cmd_sheet_unmerge_cells,
    "openxml_cmd_sheet_merge_cells_t": C_openxml_cmd_sheet_merge_cells,
    "openxml_cmd_sheet_copy_range_t": C_openxml_cmd_sheet_copy_range,
    "openxml_cmd_sheet_move_range_t": C_openxml_cmd_sheet_move_range,
    "openxml_cmd_sheet_set_hyperlink_t": C_openxml_cmd_sheet_set_hyperlink,
    "openxml_cmd_sheet_read_range_t": C_openxml_cmd_sheet_read_range,
    "openxml_cmd_sheet_fill_template_t": C_openxml_cmd_sheet_fill_template,
    "openxml_cmd_sheet_replace_text_t": C_openxml_cmd_sheet_replace_text,
    "openxml_cmd_sheet_stream_write_t": C_openxml_cmd_sheet_stream_write,
    "openxml_cmd_sheet_stream_read_t": C_openxml_cmd_sheet_stream_read,
    "openxml_cmd_sheet_set_formula_t": C_openxml_cmd_sheet_set_formula,
    "openxml_cmd_sheet_fill_formula_down_t": C_openxml_cmd_sheet_fill_formula_down,
    "openxml_cmd_sheet_calculate_t": C_openxml_cmd_sheet_calculate,
    "openxml_cmd_sheet_manage_defined_names_t": C_openxml_cmd_sheet_manage_defined_names,
    "openxml_cmd_sheet_inspect_formula_t": C_openxml_cmd_sheet_inspect_formula,
    "openxml_cmd_sheet_insert_rows_t": C_openxml_cmd_sheet_insert_rows,
    "openxml_cmd_sheet_delete_rows_t": C_openxml_cmd_sheet_delete_rows,
    "openxml_cmd_sheet_set_row_col_state_t": C_openxml_cmd_sheet_set_row_col_state,
    "openxml_cmd_sheet_insert_columns_t": C_openxml_cmd_sheet_insert_columns,
    "openxml_cmd_sheet_delete_columns_t": C_openxml_cmd_sheet_delete_columns,
    "openxml_cmd_sheet_set_dimensions_t": C_openxml_cmd_sheet_set_dimensions,
    "openxml_cmd_sheet_freeze_panes_t": C_openxml_cmd_sheet_freeze_panes,
    "openxml_cmd_sheet_inspect_layout_t": C_openxml_cmd_sheet_inspect_layout,
    "openxml_cmd_sheet_add_table_t": C_openxml_cmd_sheet_add_table,
    "openxml_cmd_sheet_resize_table_t": C_openxml_cmd_sheet_resize_table,
    "openxml_cmd_sheet_rename_table_t": C_openxml_cmd_sheet_rename_table,
    "openxml_cmd_sheet_bind_table_data_t": C_openxml_cmd_sheet_bind_table_data,
    "openxml_cmd_sheet_read_table_data_t": C_openxml_cmd_sheet_read_table_data,
    "openxml_cmd_sheet_set_style_t": C_openxml_cmd_sheet_set_style,
    "openxml_cmd_sheet_set_number_format_t": C_openxml_cmd_sheet_set_number_format,
    "openxml_cmd_sheet_inspect_styles_t": C_openxml_cmd_sheet_inspect_styles,
    "openxml_cmd_sheet_set_autofilter_t": C_openxml_cmd_sheet_set_autofilter,
    "openxml_cmd_sheet_sort_range_t": C_openxml_cmd_sheet_sort_range,
    "openxml_cmd_sheet_add_data_validation_t": C_openxml_cmd_sheet_add_data_validation,
    "openxml_cmd_sheet_add_conditional_format_t": C_openxml_cmd_sheet_add_conditional_format,
    "openxml_cmd_sheet_inspect_objects_t": C_openxml_cmd_sheet_inspect_objects,
    "openxml_cmd_sheet_protect_sheet_t": C_openxml_cmd_sheet_protect_sheet,
    "openxml_cmd_sheet_configure_print_t": C_openxml_cmd_sheet_configure_print,
    "openxml_cmd_sheet_manage_notes_t": C_openxml_cmd_sheet_manage_notes,
    "openxml_cmd_sheet_manage_threaded_comments_t": C_openxml_cmd_sheet_manage_threaded_comments,
    "openxml_cmd_sheet_add_chart_t": C_openxml_cmd_sheet_add_chart,
    "openxml_cmd_sheet_add_image_t": C_openxml_cmd_sheet_add_image,
    "openxml_cmd_sheet_extract_images_t": C_openxml_cmd_sheet_extract_images,
    "openxml_cmd_sheet_inspect_chart_t": C_openxml_cmd_sheet_inspect_chart,
    "openxml_cmd_sheet_update_chart_data_t": C_openxml_cmd_sheet_update_chart_data,
    "openxml_cmd_sheet_add_pivot_table_t": C_openxml_cmd_sheet_add_pivot_table,
    "openxml_cmd_sheet_inspect_pivot_t": C_openxml_cmd_sheet_inspect_pivot,
    "openxml_cmd_sheet_refresh_pivot_t": C_openxml_cmd_sheet_refresh_pivot,
    "openxml_cmd_deck_add_slide_t": C_openxml_cmd_deck_add_slide,
    "openxml_cmd_deck_duplicate_slide_t": C_openxml_cmd_deck_duplicate_slide,
    "openxml_cmd_deck_delete_slide_t": C_openxml_cmd_deck_delete_slide,
    "openxml_cmd_deck_move_slide_t": C_openxml_cmd_deck_move_slide,
    "openxml_cmd_deck_import_slide_t": C_openxml_cmd_deck_import_slide,
    "openxml_cmd_deck_set_slide_size_t": C_openxml_cmd_deck_set_slide_size,
    "openxml_cmd_deck_set_slide_hidden_t": C_openxml_cmd_deck_set_slide_hidden,
    "openxml_cmd_deck_set_slide_background_t": C_openxml_cmd_deck_set_slide_background,
    "openxml_cmd_deck_list_layouts_t": C_openxml_cmd_deck_list_layouts,
    "openxml_cmd_deck_inspect_theme_t": C_openxml_cmd_deck_inspect_theme,
    "openxml_cmd_deck_inspect_slide_t": C_openxml_cmd_deck_inspect_slide,
    "openxml_cmd_deck_set_theme_colors_fonts_t": C_openxml_cmd_deck_set_theme_colors_fonts,
    "openxml_cmd_deck_edit_master_layout_t": C_openxml_cmd_deck_edit_master_layout,
    "openxml_cmd_deck_clone_layout_t": C_openxml_cmd_deck_clone_layout,
    "openxml_cmd_deck_set_placeholder_text_t": C_openxml_cmd_deck_set_placeholder_text,
    "openxml_cmd_deck_set_shape_text_t": C_openxml_cmd_deck_set_shape_text,
    "openxml_cmd_deck_read_text_t": C_openxml_cmd_deck_read_text,
    "openxml_cmd_deck_replace_text_t": C_openxml_cmd_deck_replace_text,
    "openxml_cmd_deck_add_text_box_t": C_openxml_cmd_deck_add_text_box,
    "openxml_cmd_deck_fill_template_t": C_openxml_cmd_deck_fill_template,
    "openxml_cmd_deck_bind_slide_data_t": C_openxml_cmd_deck_bind_slide_data,
    "openxml_cmd_deck_set_list_style_t": C_openxml_cmd_deck_set_list_style,
    "openxml_cmd_deck_add_shape_t": C_openxml_cmd_deck_add_shape,
    "openxml_cmd_deck_set_shape_fill_t": C_openxml_cmd_deck_set_shape_fill,
    "openxml_cmd_deck_set_shape_shadow_t": C_openxml_cmd_deck_set_shape_shadow,
    "openxml_cmd_deck_set_shape_geometry_t": C_openxml_cmd_deck_set_shape_geometry,
    "openxml_cmd_deck_delete_shape_t": C_openxml_cmd_deck_delete_shape,
    "openxml_cmd_deck_group_shapes_t": C_openxml_cmd_deck_group_shapes,
    "openxml_cmd_deck_ungroup_shape_t": C_openxml_cmd_deck_ungroup_shape,
    "openxml_cmd_deck_add_connector_t": C_openxml_cmd_deck_add_connector,
    "openxml_cmd_deck_bind_connector_t": C_openxml_cmd_deck_bind_connector,
    "openxml_cmd_deck_align_shapes_t": C_openxml_cmd_deck_align_shapes,
    "openxml_cmd_deck_set_shape_hyperlink_t": C_openxml_cmd_deck_set_shape_hyperlink,
    "openxml_cmd_deck_set_shape_zorder_t": C_openxml_cmd_deck_set_shape_zorder,
    "openxml_cmd_deck_set_shape_metadata_t": C_openxml_cmd_deck_set_shape_metadata,
    "openxml_cmd_deck_add_table_t": C_openxml_cmd_deck_add_table,
    "openxml_cmd_deck_update_table_cells_t": C_openxml_cmd_deck_update_table_cells,
    "openxml_cmd_deck_merge_table_cells_t": C_openxml_cmd_deck_merge_table_cells,
    "openxml_cmd_deck_insert_table_rows_t": C_openxml_cmd_deck_insert_table_rows,
    "openxml_cmd_deck_delete_table_rows_t": C_openxml_cmd_deck_delete_table_rows,
    "openxml_cmd_deck_insert_table_columns_t": C_openxml_cmd_deck_insert_table_columns,
    "openxml_cmd_deck_delete_table_columns_t": C_openxml_cmd_deck_delete_table_columns,
    "openxml_cmd_deck_inspect_table_t": C_openxml_cmd_deck_inspect_table,
    "openxml_cmd_deck_add_image_t": C_openxml_cmd_deck_add_image,
    "openxml_cmd_deck_replace_image_t": C_openxml_cmd_deck_replace_image,
    "openxml_cmd_deck_set_image_crop_t": C_openxml_cmd_deck_set_image_crop,
    "openxml_cmd_deck_extract_images_t": C_openxml_cmd_deck_extract_images,
    "openxml_cmd_deck_add_ole_object_t": C_openxml_cmd_deck_add_ole_object,
    "openxml_cmd_deck_add_chart_t": C_openxml_cmd_deck_add_chart,
    "openxml_cmd_deck_update_chart_data_t": C_openxml_cmd_deck_update_chart_data,
    "openxml_cmd_deck_inspect_chart_t": C_openxml_cmd_deck_inspect_chart,
    "openxml_cmd_deck_inspect_smart_art_t": C_openxml_cmd_deck_inspect_smart_art,
    "openxml_cmd_deck_edit_smart_art_t": C_openxml_cmd_deck_edit_smart_art,
    "openxml_cmd_deck_add_av_media_t": C_openxml_cmd_deck_add_av_media,
    "openxml_cmd_deck_manage_slide_notes_t": C_openxml_cmd_deck_manage_slide_notes,
    "openxml_cmd_deck_set_transition_t": C_openxml_cmd_deck_set_transition,
    "openxml_cmd_deck_add_animation_t": C_openxml_cmd_deck_add_animation,
    "openxml_cmd_deck_manage_comments_t": C_openxml_cmd_deck_manage_comments,
    "openxml_cmd_deck_inspect_animations_t": C_openxml_cmd_deck_inspect_animations,
    "openxml_cmd_deck_remove_animation_t": C_openxml_cmd_deck_remove_animation,
    "openxml_cmd_package_open_flat_opc_t": C_openxml_cmd_package_open_flat_opc,
    "openxml_cmd_package_save_flat_opc_t": C_openxml_cmd_package_save_flat_opc,
    "openxml_cmd_word_replace_textbox_text_t": C_openxml_cmd_word_replace_textbox_text,
    "openxml_cmd_word_add_document_task_t": C_openxml_cmd_word_add_document_task,
    "openxml_cmd_word_update_document_task_t": C_openxml_cmd_word_update_document_task,
    "openxml_cmd_word_insert_drawing_tree_t": C_openxml_cmd_word_insert_drawing_tree,
    "openxml_cmd_word_format_drawing_t": C_openxml_cmd_word_format_drawing,
    "openxml_cmd_word_inspect_omml_t": C_openxml_cmd_word_inspect_omml,
    "openxml_cmd_word_read_story_t": C_openxml_cmd_word_read_story,
    "openxml_cmd_deck_read_slide_t": C_openxml_cmd_deck_read_slide,
    "openxml_cmd_package_patch_intent_t": C_openxml_cmd_package_patch_intent,
}

RECORDS: dict[str, dict[str, Any]] = {
    "OperationInfo": {'c_type': 'openxml_operation_info_t', 'kind': 'pod_record', 'extensible': False, 'size': 96, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 96, 'fields': [{'name': 'op_key', 'wire': 'op_key', 'type': 'str', 'offset': 0}, {'name': 'partition', 'wire': 'partition', 'type': 'str', 'offset': 16}, {'name': 'legacy_name', 'wire': 'legacy_name', 'type': 'str', 'offset': 32}, {'name': 'wire_name', 'wire': 'wire_name', 'type': 'str', 'offset': 48}, {'name': 'request_type', 'wire': 'request_type', 'type': 'str', 'offset': 64}, {'name': 'op_id', 'wire': 'op_id', 'type': 'uint32', 'offset': 80}, {'name': 'request_size', 'wire': 'request_size', 'type': 'uint32', 'offset': 84}, {'name': 'payload_class', 'wire': 'payload_class', 'type': 'uint8', 'offset': 88, 'enum': 'PayloadClass'}, {'name': 'mutates', 'wire': 'mutates', 'type': 'uint8', 'offset': 89}, {'name': 'available', 'wire': 'available', 'type': 'uint8', 'offset': 90}, {'name': 'min_abi_minor', 'wire': 'min_abi_minor', 'type': 'uint8', 'offset': 91}, {'name': 'request_min_size', 'wire': 'request_min_size', 'type': 'uint32', 'offset': 92}]},
    "Bounds": {'c_type': 'openxml_bounds_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'left_emu', 'wire': 'left_emu', 'type': 'int64', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'top_emu', 'wire': 'top_emu', 'type': 'int64', 'offset': 32, 'optional': True, 'bit': 1}, {'name': 'width_emu', 'wire': 'width_emu', 'type': 'int64', 'offset': 40, 'optional': True, 'bit': 2, 'range': [1, 9223372036854775807]}, {'name': 'height_emu', 'wire': 'height_emu', 'type': 'int64', 'offset': 48, 'optional': True, 'bit': 3, 'range': [1, 9223372036854775807]}]},
    "ValueNode": {'c_type': 'openxml_value_node_t', 'kind': 'pod_record', 'extensible': False, 'size': 40, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 40, 'fields': [{'name': 'integer_value', 'wire': 'integer_value', 'type': 'int64', 'offset': 0}, {'name': 'number_value', 'wire': 'number_value', 'type': 'f64', 'offset': 8}, {'name': 'parent_idx', 'wire': 'parent_idx', 'type': 'uint32', 'offset': 16}, {'name': 'key_offset', 'wire': 'key_offset', 'type': 'uint32', 'offset': 20}, {'name': 'key_len', 'wire': 'key_len', 'type': 'uint32', 'offset': 24}, {'name': 'text_offset', 'wire': 'text_offset', 'type': 'uint32', 'offset': 28}, {'name': 'text_len', 'wire': 'text_len', 'type': 'uint32', 'offset': 32}, {'name': 'kind', 'wire': 'kind', 'type': 'uint8', 'offset': 36, 'enum': 'ValueKind'}, {'name': 'reserved', 'wire': 'reserved', 'type': 'uint8', 'offset': 37, 'must_be_zero': True}, {'name': 'flags', 'wire': 'flags', 'type': 'uint16', 'offset': 38, 'must_be_zero': True}]},
    "ValueTree": {'c_type': 'openxml_value_tree_t', 'kind': 'flat_node_pool', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'nodes', 'wire': 'nodes', 'type': 'slice<ValueNode>', 'offset': 24, 'required': True}, {'name': 'utf8_pool', 'wire': 'utf8_pool', 'type': 'str', 'offset': 40, 'required': True}]},
    "ResultView": {'c_type': 'openxml_result_view_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 64, 'fields': [{'name': 'revision', 'wire': 'revision', 'type': 'uint64', 'offset': 24, 'required': True}, {'name': 'nodes', 'wire': 'nodes', 'type': 'slice<ValueNode>', 'offset': 32, 'required': True}, {'name': 'utf8_pool', 'wire': 'utf8_pool', 'type': 'str', 'offset': 48, 'required': True}]},
    "PublishKey": {'c_type': 'openxml_publish_key_t', 'kind': 'pod_record', 'extensible': False, 'size': 40, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 40, 'fields': [{'name': 'principal_id', 'wire': 'principal_id', 'type': 'str', 'offset': 0}, {'name': 'session_epoch', 'wire': 'session_epoch', 'type': 'uint64', 'offset': 16}, {'name': 'client_idempotency_key', 'wire': 'client_idempotency_key', 'type': 'str', 'offset': 24}]},
    "PublishReceipt": {'c_type': 'openxml_publish_receipt_t', 'kind': 'pod_record', 'extensible': False, 'size': 24, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 24, 'fields': [{'name': 'revision', 'wire': 'revision', 'type': 'uint64', 'offset': 0}, {'name': 'written', 'wire': 'written', 'type': 'uint64', 'offset': 8}, {'name': 'outcome', 'wire': 'outcome', 'type': 'uint32', 'offset': 16, 'enum': 'PublishOutcome'}, {'name': 'replayed', 'wire': 'replayed', 'type': 'uint32', 'offset': 20}]},
    "ValidationReport": {'c_type': 'openxml_validation_report_t', 'kind': 'pod_record', 'extensible': False, 'size': 32, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 32, 'fields': [{'name': 'historical', 'wire': 'historical', 'type': 'uint64', 'offset': 0}, {'name': 'current', 'wire': 'current', 'type': 'uint64', 'offset': 8}, {'name': 'introduced', 'wire': 'introduced', 'type': 'uint64', 'offset': 16}, {'name': 'reported', 'wire': 'reported', 'type': 'uint32', 'offset': 24}, {'name': 'truncated', 'wire': 'truncated', 'type': 'uint32', 'offset': 28}]},
    "ValidationIssue": {'c_type': 'openxml_validation_issue_t', 'kind': 'pod_record', 'extensible': False, 'size': 24, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 24, 'fields': [{'name': 'path_id', 'wire': 'path_id', 'type': 'uint64', 'offset': 0}, {'name': 'code', 'wire': 'code', 'type': 'uint32', 'offset': 8, 'enum': 'ValidationCode'}, {'name': 'part_index', 'wire': 'part_index', 'type': 'uint32', 'offset': 12}, {'name': 'occurrence', 'wire': 'occurrence', 'type': 'uint32', 'offset': 16}, {'name': 'introduced', 'wire': 'introduced', 'type': 'uint32', 'offset': 20}]},
    "Borrow": {'c_type': 'openxml_borrow_t', 'kind': 'pod_record', 'extensible': False, 'size': 16, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 16, 'fields': [{'name': 'root', 'wire': 'root', 'type': 'uint64', 'offset': 0}, {'name': 'revision', 'wire': 'revision', 'type': 'uint64', 'offset': 8}]},
    "ViewPins": {'c_type': 'openxml_view_pins_t', 'kind': 'pod_record', 'extensible': False, 'size': 32, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 32, 'fields': [{'name': 'count', 'wire': 'count', 'type': 'uint64', 'offset': 0}, {'name': 'oldest_active_view_id', 'wire': 'oldest_active_view_id', 'type': 'uint64', 'offset': 8}, {'name': 'oldest_revision', 'wire': 'oldest_revision', 'type': 'uint64', 'offset': 16}, {'name': 'revision_lag', 'wire': 'revision_lag', 'type': 'uint64', 'offset': 24}]},
    "ChangeSet": {'c_type': 'openxml_change_set_t', 'kind': 'pod_record', 'extensible': False, 'size': 40, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 40, 'fields': [{'name': 'root', 'wire': 'root', 'type': 'uint64', 'offset': 0}, {'name': 'base_revision', 'wire': 'base_revision', 'type': 'uint64', 'offset': 8}, {'name': 'revision', 'wire': 'revision', 'type': 'uint64', 'offset': 16}, {'name': 'scope', 'wire': 'scope', 'type': 'uint32', 'offset': 24, 'enum': 'ChangeScope'}, {'name': 'count', 'wire': 'count', 'type': 'uint32', 'offset': 28}, {'name': 'reported', 'wire': 'reported', 'type': 'uint32', 'offset': 32}, {'name': 'truncated', 'wire': 'truncated', 'type': 'uint32', 'offset': 36}]},
    "PartChange": {'c_type': 'openxml_part_change_t', 'kind': 'pod_record', 'extensible': False, 'size': 32, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 32, 'fields': [{'name': 'uri', 'wire': 'uri', 'type': 'str', 'offset': 0}, {'name': 'generation', 'wire': 'generation', 'type': 'uint64', 'offset': 16}, {'name': 'kind', 'wire': 'kind', 'type': 'uint32', 'offset': 24, 'enum': 'ChangeKind'}, {'name': 'reserved', 'wire': 'reserved', 'type': 'uint32', 'offset': 28, 'must_be_zero': True}]},
    "ErrorDetail": {'c_type': 'openxml_error_detail_t', 'kind': 'pod_record', 'extensible': False, 'size': 32, 'align': 8, 'tail': 2, 'bitmap_words': 0, 'abi_min_size': 32, 'fields': [{'name': 'path', 'wire': 'path', 'type': 'str', 'offset': 0}, {'name': 'code', 'wire': 'code', 'type': 'int32', 'offset': 16}, {'name': 'op_id', 'wire': 'op_id', 'type': 'uint32', 'offset': 20}, {'name': 'category', 'wire': 'category', 'type': 'uint32', 'offset': 24}, {'name': 'phase', 'wire': 'phase', 'type': 'uint8', 'offset': 28, 'enum': 'ErrorPhase'}, {'name': 'retryable', 'wire': 'retryable', 'type': 'uint8', 'offset': 29}]},
    "DurableUid": {'c_type': 'openxml_durable_uid_t', 'kind': 'pod_record', 'extensible': False, 'size': 24, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 24, 'fields': [{'name': 'lo', 'wire': 'lo', 'type': 'uint64', 'offset': 0}, {'name': 'hi', 'wire': 'hi', 'type': 'uint64', 'offset': 8}, {'name': 'scheme', 'wire': 'scheme', 'type': 'uint32', 'offset': 16, 'enum': 'DurableUidScheme'}, {'name': 'reserved', 'wire': 'reserved', 'type': 'uint32', 'offset': 20, 'must_be_zero': True}]},
    "EnvOptions": {'c_type': 'openxml_env_options_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 96, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 24, 'fields': [{'name': 'shared_baseline', 'wire': 'shared_baseline', 'type': 'uint64', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'private_chunks', 'wire': 'private_chunks', 'type': 'uint64', 'offset': 32, 'optional': True, 'bit': 1}, {'name': 'undo', 'wire': 'undo', 'type': 'uint64', 'offset': 40, 'optional': True, 'bit': 2}, {'name': 'staging', 'wire': 'staging', 'type': 'uint64', 'offset': 48, 'optional': True, 'bit': 3}, {'name': 'decompress', 'wire': 'decompress', 'type': 'uint64', 'offset': 56, 'optional': True, 'bit': 4}, {'name': 'pinned_views', 'wire': 'pinned_views', 'type': 'uint64', 'offset': 64, 'optional': True, 'bit': 5}, {'name': 'blob_leases', 'wire': 'blob_leases', 'type': 'uint64', 'offset': 72, 'optional': True, 'bit': 6}, {'name': 'flight_recorder_hook', 'wire': 'flight_recorder_hook', 'type': 'openxml_flight_recorder_hook_fn', 'offset': 80, 'optional': True, 'bit': 7}, {'name': 'flight_recorder_context', 'wire': 'flight_recorder_context', 'type': 'opaque_ptr', 'offset': 88, 'optional': True, 'bit': 8}]},
    "OpenOptions": {'c_type': 'openxml_open_options_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 48, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 24, 'fields': [{'name': 'session', 'wire': 'session', 'type': 'uint32', 'offset': 24, 'optional': True, 'bit': 0, 'enum': 'Session'}, {'name': 'reserved', 'wire': 'reserved', 'type': 'uint32', 'offset': 28, 'must_be_zero': True}, {'name': 'password_provider', 'wire': 'password_provider', 'type': 'openxml_password_provider_fn', 'offset': 32, 'optional': True, 'bit': 1}, {'name': 'password_context', 'wire': 'password_context', 'type': 'opaque_ptr', 'offset': 40, 'optional': True, 'bit': 2}]},
    "DocInfo": {'c_type': 'openxml_doc_info_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 72, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 24, 'fields': [{'name': 'revision', 'wire': 'revision', 'type': 'uint64', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'part_count', 'wire': 'part_count', 'type': 'uint32', 'offset': 32, 'optional': True, 'bit': 1}, {'name': 'session', 'wire': 'session', 'type': 'uint32', 'offset': 36, 'optional': True, 'bit': 2, 'enum': 'Session'}, {'name': 'has_digital_signatures', 'wire': 'has_digital_signatures', 'type': 'uint8', 'offset': 40, 'optional': True, 'bit': 3}, {'name': 'encrypted', 'wire': 'encrypted', 'type': 'uint8', 'offset': 41, 'optional': True, 'bit': 4}, {'name': 'reserved_flags', 'wire': 'reserved_flags', 'type': 'uint16', 'offset': 42, 'must_be_zero': True}, {'name': 'reserved', 'wire': 'reserved', 'type': 'uint32', 'offset': 44, 'must_be_zero': True}, {'name': 'document_uid', 'wire': 'document_uid', 'type': 'DurableUid', 'offset': 48, 'optional': True, 'bit': 5}]},
    "WordWriterOptions": {'c_type': 'openxml_word_writer_options_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 32, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 24, 'fields': [{'name': 'flags_reserved', 'wire': 'flags_reserved', 'type': 'uint64', 'offset': 24, 'must_be_zero': True}]},
    "SheetStreamWriterOptions": {'c_type': 'openxml_sheet_stream_writer_options_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 112, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 24, 'fields': [{'name': 'string_mode', 'wire': 'string_mode', 'type': 'uint32', 'offset': 24, 'optional': True, 'bit': 0, 'enum': 'SheetStreamStringMode'}, {'name': 'compression_level', 'wire': 'compression_level', 'type': 'int32', 'offset': 28, 'optional': True, 'bit': 1, 'range': [-1, 9]}, {'name': 'shared_column_col0', 'wire': 'shared_column_col0', 'type': 'uint32', 'offset': 32, 'optional': True, 'bit': 2, 'range': [0, 16383]}, {'name': 'reserved_flags', 'wire': 'reserved_flags', 'type': 'uint32', 'offset': 36, 'must_be_zero': True}, {'name': 'temp_dir', 'wire': 'temp_dir', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 3}, {'name': 'max_zip_bytes', 'wire': 'max_zip_bytes', 'type': 'uint64', 'offset': 56, 'optional': True, 'bit': 4}, {'name': 'max_part_bytes', 'wire': 'max_part_bytes', 'type': 'uint64', 'offset': 64, 'optional': True, 'bit': 5}, {'name': 'max_shared_string_bytes', 'wire': 'max_shared_string_bytes', 'type': 'uint64', 'offset': 72, 'optional': True, 'bit': 6}, {'name': 'max_shared_string_count', 'wire': 'max_shared_string_count', 'type': 'uint64', 'offset': 80, 'optional': True, 'bit': 7}, {'name': 'max_temp_bytes', 'wire': 'max_temp_bytes', 'type': 'uint64', 'offset': 88, 'optional': True, 'bit': 8}, {'name': 'max_row_bytes', 'wire': 'max_row_bytes', 'type': 'uint64', 'offset': 96, 'optional': True, 'bit': 9}, {'name': 'max_cells_per_row', 'wire': 'max_cells_per_row', 'type': 'uint32', 'offset': 104, 'optional': True, 'bit': 10, 'range': [1, 16384]}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint32', 'offset': 108, 'must_be_zero': True}]},
    "SheetStreamReaderOptions": {'c_type': 'openxml_sheet_stream_reader_options_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 112, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 24, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet_locator', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'temp_dir', 'wire': 'temp_dir', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'max_zip_bytes', 'wire': 'max_zip_bytes', 'type': 'uint64', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'max_part_bytes', 'wire': 'max_part_bytes', 'type': 'uint64', 'offset': 64, 'optional': True, 'bit': 3}, {'name': 'max_row_bytes', 'wire': 'max_row_bytes', 'type': 'uint64', 'offset': 72, 'optional': True, 'bit': 4}, {'name': 'max_shared_string_bytes', 'wire': 'max_shared_string_bytes', 'type': 'uint64', 'offset': 80, 'optional': True, 'bit': 5}, {'name': 'max_shared_string_count', 'wire': 'max_shared_string_count', 'type': 'uint64', 'offset': 88, 'optional': True, 'bit': 6}, {'name': 'max_cells_per_row', 'wire': 'max_cells_per_row', 'type': 'uint32', 'offset': 96, 'optional': True, 'bit': 7, 'range': [1, 16384]}, {'name': 'start_row0', 'wire': 'start_row0', 'type': 'uint32', 'offset': 100, 'optional': True, 'bit': 8, 'range': [0, 1048575]}, {'name': 'max_rows', 'wire': 'max_rows', 'type': 'uint32', 'offset': 104, 'optional': True, 'bit': 9, 'range': [1, 1048576]}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint32', 'offset': 108, 'must_be_zero': True}]},
    "SlideReaderOptions": {'c_type': 'openxml_slide_reader_options_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 24, 'fields': [{'name': 'max_zip_bytes', 'wire': 'max_zip_bytes', 'type': 'uint64', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'max_slide_index_bytes', 'wire': 'max_slide_index_bytes', 'type': 'uint64', 'offset': 32, 'optional': True, 'bit': 1}, {'name': 'max_relationship_bytes', 'wire': 'max_relationship_bytes', 'type': 'uint64', 'offset': 40, 'optional': True, 'bit': 2}, {'name': 'max_slide_bytes', 'wire': 'max_slide_bytes', 'type': 'uint64', 'offset': 48, 'optional': True, 'bit': 3}, {'name': 'max_notes_bytes', 'wire': 'max_notes_bytes', 'type': 'uint64', 'offset': 56, 'optional': True, 'bit': 4}, {'name': 'start_slide0', 'wire': 'start_slide0', 'type': 'uint32', 'offset': 64, 'optional': True, 'bit': 5}, {'name': 'max_slides', 'wire': 'max_slides', 'type': 'uint32', 'offset': 68, 'optional': True, 'bit': 6}, {'name': 'include_notes', 'wire': 'include_notes', 'type': 'tribool', 'offset': 72, 'optional': True, 'bit': 7}, {'name': 'reserved_flags', 'wire': 'reserved_flags', 'type': 'uint8', 'offset': 73, 'must_be_zero': True}, {'name': 'reserved_pad', 'wire': 'reserved_pad', 'type': 'uint16', 'offset': 74, 'must_be_zero': True}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint32', 'offset': 76, 'must_be_zero': True}]},
    "SlideStreamShape": {'c_type': 'openxml_slide_stream_shape_t', 'kind': 'pod_record', 'extensible': False, 'size': 40, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 40, 'fields': [{'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 0}, {'name': 'id', 'wire': 'id', 'type': 'uint32', 'offset': 16}, {'name': 'kind', 'wire': 'kind', 'type': 'uint32', 'offset': 20, 'enum': 'SlideStreamShapeKind'}, {'name': 'group_depth', 'wire': 'group_depth', 'type': 'uint32', 'offset': 24}, {'name': 'first_paragraph', 'wire': 'first_paragraph', 'type': 'uint32', 'offset': 28}, {'name': 'paragraph_count', 'wire': 'paragraph_count', 'type': 'uint32', 'offset': 32}, {'name': 'reserved', 'wire': 'reserved', 'type': 'uint32', 'offset': 36, 'must_be_zero': True}]},
    "SlideStreamPage": {'c_type': 'openxml_slide_stream_page_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 120, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 24, 'fields': [{'name': 'part_uri', 'wire': 'part_uri', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 2}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 3}, {'name': 'notes', 'wire': 'notes', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 4}, {'name': 'shapes', 'wire': 'shapes', 'type': 'slice<SlideStreamShape>', 'offset': 72, 'optional': True, 'bit': 5}, {'name': 'paragraphs', 'wire': 'paragraphs', 'type': 'slice<str>', 'offset': 88, 'optional': True, 'bit': 6}, {'name': 'slide_index0', 'wire': 'slide_index0', 'type': 'uint32', 'offset': 104, 'optional': True, 'bit': 0}, {'name': 'slide_id', 'wire': 'slide_id', 'type': 'uint32', 'offset': 108, 'optional': True, 'bit': 1}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint64', 'offset': 112, 'must_be_zero': True}]},
    "SlideReaderStats": {'c_type': 'openxml_slide_reader_stats_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 24, 'fields': [{'name': 'slides_read', 'wire': 'slides_read', 'type': 'uint64', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'slides_total', 'wire': 'slides_total', 'type': 'uint64', 'offset': 32, 'optional': True, 'bit': 1}, {'name': 'shapes_read', 'wire': 'shapes_read', 'type': 'uint64', 'offset': 40, 'optional': True, 'bit': 2}, {'name': 'zip_bytes', 'wire': 'zip_bytes', 'type': 'uint64', 'offset': 48, 'optional': True, 'bit': 3}, {'name': 'uncompressed_bytes', 'wire': 'uncompressed_bytes', 'type': 'uint64', 'offset': 56, 'optional': True, 'bit': 4}, {'name': 'peak_slide_bytes', 'wire': 'peak_slide_bytes', 'type': 'uint64', 'offset': 64, 'optional': True, 'bit': 5}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint64', 'offset': 72, 'must_be_zero': True}]},
    "WordStoryReaderOptions": {'c_type': 'openxml_word_story_reader_options_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 96, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 24, 'fields': [{'name': 'part_uri', 'wire': 'part_uri', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'max_zip_bytes', 'wire': 'max_zip_bytes', 'type': 'uint64', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'max_relationship_bytes', 'wire': 'max_relationship_bytes', 'type': 'uint64', 'offset': 48, 'optional': True, 'bit': 2}, {'name': 'max_part_bytes', 'wire': 'max_part_bytes', 'type': 'uint64', 'offset': 56, 'optional': True, 'bit': 3}, {'name': 'max_paragraph_group_bytes', 'wire': 'max_paragraph_group_bytes', 'type': 'uint64', 'offset': 64, 'optional': True, 'bit': 4}, {'name': 'offset', 'wire': 'offset', 'type': 'uint64', 'offset': 72, 'optional': True, 'bit': 5}, {'name': 'limit', 'wire': 'limit', 'type': 'uint32', 'offset': 80, 'optional': True, 'bit': 6}, {'name': 'part_index', 'wire': 'part_index', 'type': 'uint32', 'offset': 84, 'optional': True, 'bit': 7}, {'name': 'scope', 'wire': 'scope', 'type': 'uint32', 'offset': 88, 'optional': True, 'bit': 8, 'enum': 'WordStoryScope'}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint32', 'offset': 92, 'must_be_zero': True}]},
    "WordStoryParagraph": {'c_type': 'openxml_word_story_paragraph_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 112, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 24, 'fields': [{'name': 'part_uri', 'wire': 'part_uri', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'paragraph_id', 'wire': 'paragraph_id', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'record_id', 'wire': 'record_id', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 3}, {'name': 'ordinal', 'wire': 'ordinal', 'type': 'uint64', 'offset': 88, 'optional': True, 'bit': 4}, {'name': 'table_depth', 'wire': 'table_depth', 'type': 'uint32', 'offset': 96, 'optional': True, 'bit': 5}, {'name': 'textbox_depth', 'wire': 'textbox_depth', 'type': 'uint32', 'offset': 100, 'optional': True, 'bit': 6}, {'name': 'scope', 'wire': 'scope', 'type': 'uint32', 'offset': 104, 'optional': True, 'bit': 7, 'enum': 'WordStoryScope'}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint32', 'offset': 108, 'must_be_zero': True}]},
    "WordStoryReaderStats": {'c_type': 'openxml_word_story_reader_stats_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 96, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 24, 'fields': [{'name': 'paragraphs_read', 'wire': 'paragraphs_read', 'type': 'uint64', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'paragraphs_scanned', 'wire': 'paragraphs_scanned', 'type': 'uint64', 'offset': 32, 'optional': True, 'bit': 1}, {'name': 'zip_bytes', 'wire': 'zip_bytes', 'type': 'uint64', 'offset': 40, 'optional': True, 'bit': 2}, {'name': 'declared_bytes', 'wire': 'declared_bytes', 'type': 'uint64', 'offset': 48, 'optional': True, 'bit': 3}, {'name': 'inflated_bytes', 'wire': 'inflated_bytes', 'type': 'uint64', 'offset': 56, 'optional': True, 'bit': 4}, {'name': 'peak_parser_bytes', 'wire': 'peak_parser_bytes', 'type': 'uint64', 'offset': 64, 'optional': True, 'bit': 5}, {'name': 'part_uri', 'wire': 'part_uri', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 6}, {'name': 'scope', 'wire': 'scope', 'type': 'uint32', 'offset': 88, 'optional': True, 'bit': 7, 'enum': 'WordStoryScope'}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint32', 'offset': 92, 'must_be_zero': True}]},
    "SheetStreamCell": {'c_type': 'openxml_sheet_stream_cell_t', 'kind': 'pod_record', 'extensible': False, 'size': 32, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 32, 'fields': [{'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 0}, {'name': 'number_value', 'wire': 'number_value', 'type': 'f64', 'offset': 16}, {'name': 'cell_col0', 'wire': 'cell_col0', 'type': 'uint32', 'offset': 24}, {'name': 'kind', 'wire': 'kind', 'type': 'uint8', 'offset': 28, 'enum': 'CellValueKind'}, {'name': 'bool_value', 'wire': 'bool_value', 'type': 'uint8', 'offset': 29}, {'name': 'error_code', 'wire': 'error_code', 'type': 'uint8', 'offset': 30, 'enum': 'SheetErrorCode'}, {'name': 'reserved', 'wire': 'reserved', 'type': 'uint8', 'offset': 31, 'must_be_zero': True}]},
    "SheetStreamRow": {'c_type': 'openxml_sheet_stream_row_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 48, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 24, 'fields': [{'name': 'cells', 'wire': 'cells', 'type': 'slice<SheetStreamCell>', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'index_row0', 'wire': 'index_row0', 'type': 'uint32', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'reserved', 'wire': 'reserved', 'type': 'uint32', 'offset': 44, 'must_be_zero': True}]},
    "SheetStreamStats": {'c_type': 'openxml_sheet_stream_stats_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 88, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 24, 'fields': [{'name': 'rows_processed', 'wire': 'rows_processed', 'type': 'uint64', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'cells_processed', 'wire': 'cells_processed', 'type': 'uint64', 'offset': 32, 'optional': True, 'bit': 1}, {'name': 'zip_bytes', 'wire': 'zip_bytes', 'type': 'uint64', 'offset': 40, 'optional': True, 'bit': 2}, {'name': 'uncompressed_bytes', 'wire': 'uncompressed_bytes', 'type': 'uint64', 'offset': 48, 'optional': True, 'bit': 3}, {'name': 'shared_string_count', 'wire': 'shared_string_count', 'type': 'uint64', 'offset': 56, 'optional': True, 'bit': 4}, {'name': 'shared_string_bytes', 'wire': 'shared_string_bytes', 'type': 'uint64', 'offset': 64, 'optional': True, 'bit': 5}, {'name': 'temp_spill_bytes', 'wire': 'temp_spill_bytes', 'type': 'uint64', 'offset': 72, 'optional': True, 'bit': 6}, {'name': 'sheet_count', 'wire': 'sheet_count', 'type': 'uint32', 'offset': 80, 'optional': True, 'bit': 7}, {'name': 'spilled_to_disk', 'wire': 'spilled_to_disk', 'type': 'uint8', 'offset': 84, 'optional': True, 'bit': 8}, {'name': 'reserved_pad', 'wire': 'reserved_pad', 'type': 'uint8', 'offset': 85, 'must_be_zero': True}, {'name': 'reserved_pad2', 'wire': 'reserved_pad2', 'type': 'uint16', 'offset': 86, 'must_be_zero': True}]},
    "SheetRenderQuery": {'c_type': 'openxml_sheet_render_query_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 24, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet_locator', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'start_row0', 'wire': 'start_row0', 'type': 'uint32', 'offset': 40, 'optional': True, 'bit': 1, 'range': [0, 1048575]}, {'name': 'max_rows', 'wire': 'max_rows', 'type': 'uint32', 'offset': 44, 'optional': True, 'bit': 2, 'range': [1, 1048576]}, {'name': 'start_col0', 'wire': 'start_col0', 'type': 'uint32', 'offset': 48, 'optional': True, 'bit': 3, 'range': [0, 16383]}, {'name': 'max_cols', 'wire': 'max_cols', 'type': 'uint32', 'offset': 52, 'optional': True, 'bit': 4, 'range': [1, 16384]}, {'name': 'include_print', 'wire': 'include_print', 'type': 'uint8', 'offset': 56, 'optional': True, 'bit': 5}, {'name': 'include_resources', 'wire': 'include_resources', 'type': 'uint8', 'offset': 57, 'optional': True, 'bit': 6}, {'name': 'reserved_pad', 'wire': 'reserved_pad', 'type': 'uint16', 'offset': 58, 'must_be_zero': True}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint32', 'offset': 60, 'must_be_zero': True}]},
    "SheetRenderRowMetric": {'c_type': 'openxml_sheet_render_row_metric_t', 'kind': 'pod_record', 'extensible': False, 'size': 16, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 16, 'fields': [{'name': 'index_row0', 'wire': 'index_row0', 'type': 'uint32', 'offset': 0}, {'name': 'height_pt100', 'wire': 'height_pt100', 'type': 'int32', 'offset': 4}, {'name': 'style_xf_id', 'wire': 'style_xf_id', 'type': 'uint32', 'offset': 8}, {'name': 'hidden', 'wire': 'hidden', 'type': 'uint8', 'offset': 12}, {'name': 'collapsed', 'wire': 'collapsed', 'type': 'uint8', 'offset': 13}, {'name': 'custom_metric', 'wire': 'custom_metric', 'type': 'uint8', 'offset': 14}, {'name': 'outline_level', 'wire': 'outline_level', 'type': 'uint8', 'offset': 15}]},
    "SheetRenderColMetric": {'c_type': 'openxml_sheet_render_col_metric_t', 'kind': 'pod_record', 'extensible': False, 'size': 24, 'align': 8, 'tail': 4, 'bitmap_words': 0, 'abi_min_size': 24, 'fields': [{'name': 'min_col0', 'wire': 'min_col0', 'type': 'uint32', 'offset': 0}, {'name': 'max_col0', 'wire': 'max_col0', 'type': 'uint32', 'offset': 4}, {'name': 'width_pt100', 'wire': 'width_pt100', 'type': 'int32', 'offset': 8}, {'name': 'style_xf_id', 'wire': 'style_xf_id', 'type': 'uint32', 'offset': 12}, {'name': 'hidden', 'wire': 'hidden', 'type': 'uint8', 'offset': 16}, {'name': 'collapsed', 'wire': 'collapsed', 'type': 'uint8', 'offset': 17}, {'name': 'custom_metric', 'wire': 'custom_metric', 'type': 'uint8', 'offset': 18}, {'name': 'outline_level', 'wire': 'outline_level', 'type': 'uint8', 'offset': 19}]},
    "SheetRenderMergeRange": {'c_type': 'openxml_sheet_render_merge_range_t', 'kind': 'pod_record', 'extensible': False, 'size': 16, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 16, 'fields': [{'name': 'start_row0', 'wire': 'start_row0', 'type': 'uint32', 'offset': 0}, {'name': 'start_col0', 'wire': 'start_col0', 'type': 'uint32', 'offset': 4}, {'name': 'row_count', 'wire': 'row_count', 'type': 'uint32', 'offset': 8}, {'name': 'col_count', 'wire': 'col_count', 'type': 'uint32', 'offset': 12}]},
    "SheetRenderLayoutView": {'c_type': 'openxml_sheet_render_layout_view_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 168, 'align': 8, 'tail': 0, 'bitmap_words': 3, 'abi_min_size': 168, 'fields': [{'name': 'sheet_name', 'wire': 'sheet_name', 'type': 'str', 'offset': 32, 'required': True}, {'name': 'sheet_uri', 'wire': 'sheet_uri', 'type': 'str', 'offset': 48, 'required': True}, {'name': 'rows', 'wire': 'rows', 'type': 'slice<SheetRenderRowMetric>', 'offset': 64, 'required': True}, {'name': 'cols', 'wire': 'cols', 'type': 'slice<SheetRenderColMetric>', 'offset': 80, 'required': True}, {'name': 'merges', 'wire': 'merges', 'type': 'slice<SheetRenderMergeRange>', 'offset': 96, 'required': True}, {'name': 'revision', 'wire': 'revision', 'type': 'uint64', 'offset': 112, 'required': True}, {'name': 'row_count', 'wire': 'row_count', 'type': 'uint32', 'offset': 120, 'required': True}, {'name': 'col_count', 'wire': 'col_count', 'type': 'uint32', 'offset': 124, 'required': True}, {'name': 'frozen_rows', 'wire': 'frozen_rows', 'type': 'uint32', 'offset': 128, 'required': True}, {'name': 'frozen_cols', 'wire': 'frozen_cols', 'type': 'uint32', 'offset': 132, 'required': True}, {'name': 'default_row_height_pt100', 'wire': 'default_row_height_pt100', 'type': 'int32', 'offset': 136, 'required': True}, {'name': 'default_col_width_pt100', 'wire': 'default_col_width_pt100', 'type': 'int32', 'offset': 140, 'required': True}, {'name': 'scale_pct100k', 'wire': 'scale_pct100k', 'type': 'int32', 'offset': 144, 'required': True}, {'name': 'fit_pages_wide', 'wire': 'fit_pages_wide', 'type': 'uint32', 'offset': 148, 'required': True}, {'name': 'fit_pages_tall', 'wire': 'fit_pages_tall', 'type': 'uint32', 'offset': 152, 'required': True}, {'name': 'sheet_index', 'wire': 'sheet_index', 'type': 'uint32', 'offset': 156, 'required': True}, {'name': 'show_gridlines', 'wire': 'show_gridlines', 'type': 'uint8', 'offset': 160, 'required': True}, {'name': 'right_to_left', 'wire': 'right_to_left', 'type': 'uint8', 'offset': 161, 'required': True}, {'name': 'landscape', 'wire': 'landscape', 'type': 'uint8', 'offset': 162, 'required': True}, {'name': 'fit_to_page', 'wire': 'fit_to_page', 'type': 'uint8', 'offset': 163, 'required': True}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint32', 'offset': 164, 'must_be_zero': True}]},
    "SheetRenderThemeColor": {'c_type': 'openxml_sheet_render_theme_color_t', 'kind': 'pod_record', 'extensible': False, 'size': 24, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 24, 'fields': [{'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 0}, {'name': 'slot_index', 'wire': 'slot_index', 'type': 'uint32', 'offset': 16}, {'name': 'base_rgba8', 'wire': 'base_rgba8', 'type': 'uint32', 'offset': 20}]},
    "SheetRenderStyleEntry": {'c_type': 'openxml_sheet_render_style_entry_t', 'kind': 'pod_record', 'extensible': False, 'size': 104, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 104, 'fields': [{'name': 'font_name', 'wire': 'font_name', 'type': 'str', 'offset': 0}, {'name': 'num_fmt_code', 'wire': 'num_fmt_code', 'type': 'str', 'offset': 16}, {'name': 'xf_id', 'wire': 'xf_id', 'type': 'uint32', 'offset': 32}, {'name': 'font_id', 'wire': 'font_id', 'type': 'uint32', 'offset': 36}, {'name': 'fill_id', 'wire': 'fill_id', 'type': 'uint32', 'offset': 40}, {'name': 'border_id', 'wire': 'border_id', 'type': 'uint32', 'offset': 44}, {'name': 'num_fmt_id', 'wire': 'num_fmt_id', 'type': 'uint32', 'offset': 48}, {'name': 'cell_style_xf_id', 'wire': 'cell_style_xf_id', 'type': 'uint32', 'offset': 52}, {'name': 'source_layer', 'wire': 'source_layer', 'type': 'uint32', 'offset': 56, 'enum': 'SheetRenderSourceLayer'}, {'name': 'font_size_pt100', 'wire': 'font_size_pt100', 'type': 'int32', 'offset': 60}, {'name': 'font_rgba8', 'wire': 'font_rgba8', 'type': 'uint32', 'offset': 64}, {'name': 'fill_rgba8', 'wire': 'fill_rgba8', 'type': 'uint32', 'offset': 68}, {'name': 'border_rgba8', 'wire': 'border_rgba8', 'type': 'uint32', 'offset': 72}, {'name': 'font_theme_index', 'wire': 'font_theme_index', 'type': 'int32', 'offset': 76}, {'name': 'fill_theme_index', 'wire': 'fill_theme_index', 'type': 'int32', 'offset': 80}, {'name': 'font_tint_pct100k', 'wire': 'font_tint_pct100k', 'type': 'int32', 'offset': 84}, {'name': 'fill_tint_pct100k', 'wire': 'fill_tint_pct100k', 'type': 'int32', 'offset': 88}, {'name': 'bold', 'wire': 'bold', 'type': 'uint8', 'offset': 92}, {'name': 'italic', 'wire': 'italic', 'type': 'uint8', 'offset': 93}, {'name': 'underline', 'wire': 'underline', 'type': 'uint8', 'offset': 94}, {'name': 'strike', 'wire': 'strike', 'type': 'uint8', 'offset': 95}, {'name': 'wrap_text', 'wire': 'wrap_text', 'type': 'uint8', 'offset': 96}, {'name': 'horizontal', 'wire': 'horizontal', 'type': 'uint8', 'offset': 97, 'enum': 'SheetRenderAlignH'}, {'name': 'vertical', 'wire': 'vertical', 'type': 'uint8', 'offset': 98, 'enum': 'SheetRenderAlignV'}, {'name': 'has_fill', 'wire': 'has_fill', 'type': 'uint8', 'offset': 99}, {'name': 'has_border', 'wire': 'has_border', 'type': 'uint8', 'offset': 100}, {'name': 'reserved_pad0', 'wire': 'reserved_pad0', 'type': 'uint8', 'offset': 101, 'must_be_zero': True}, {'name': 'reserved_pad1', 'wire': 'reserved_pad1', 'type': 'uint16', 'offset': 102, 'must_be_zero': True}]},
    "SheetRenderStylesView": {'c_type': 'openxml_sheet_render_styles_view_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 104, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 104, 'fields': [{'name': 'theme_name', 'wire': 'theme_name', 'type': 'str', 'offset': 24, 'required': True}, {'name': 'theme_uri', 'wire': 'theme_uri', 'type': 'str', 'offset': 40, 'required': True}, {'name': 'theme_colors', 'wire': 'theme_colors', 'type': 'slice<SheetRenderThemeColor>', 'offset': 56, 'required': True}, {'name': 'styles', 'wire': 'styles', 'type': 'slice<SheetRenderStyleEntry>', 'offset': 72, 'required': True}, {'name': 'revision', 'wire': 'revision', 'type': 'uint64', 'offset': 88, 'required': True}, {'name': 'theme_color_count', 'wire': 'theme_color_count', 'type': 'uint32', 'offset': 96, 'required': True}, {'name': 'style_count', 'wire': 'style_count', 'type': 'uint32', 'offset': 100, 'required': True}]},
    "SheetRenderCell": {'c_type': 'openxml_sheet_render_cell_t', 'kind': 'pod_record', 'extensible': False, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 56, 'fields': [{'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 0}, {'name': 'formula', 'wire': 'formula', 'type': 'str', 'offset': 16}, {'name': 'number_value', 'wire': 'number_value', 'type': 'f64', 'offset': 32}, {'name': 'cell_row0', 'wire': 'cell_row0', 'type': 'uint32', 'offset': 40}, {'name': 'cell_col0', 'wire': 'cell_col0', 'type': 'uint32', 'offset': 44}, {'name': 'style_xf_id', 'wire': 'style_xf_id', 'type': 'uint32', 'offset': 48}, {'name': 'kind', 'wire': 'kind', 'type': 'uint8', 'offset': 52, 'enum': 'CellValueKind'}, {'name': 'bool_value', 'wire': 'bool_value', 'type': 'uint8', 'offset': 53}, {'name': 'error_code', 'wire': 'error_code', 'type': 'uint8', 'offset': 54, 'enum': 'SheetErrorCode'}, {'name': 'reserved', 'wire': 'reserved', 'type': 'uint8', 'offset': 55, 'must_be_zero': True}]},
    "SheetRenderResource": {'c_type': 'openxml_sheet_render_resource_t', 'kind': 'pod_record', 'extensible': False, 'size': 96, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 96, 'fields': [{'name': 'rel_id', 'wire': 'rel_id', 'type': 'str', 'offset': 0}, {'name': 'part_uri', 'wire': 'part_uri', 'type': 'str', 'offset': 16}, {'name': 'content_type', 'wire': 'content_type', 'type': 'str', 'offset': 32}, {'name': 'anchor_ref', 'wire': 'anchor_ref', 'type': 'str', 'offset': 48}, {'name': 'title', 'wire': 'title', 'type': 'str', 'offset': 64}, {'name': 'byte_size', 'wire': 'byte_size', 'type': 'uint64', 'offset': 80}, {'name': 'kind', 'wire': 'kind', 'type': 'uint32', 'offset': 88, 'enum': 'SheetRenderResourceKind'}, {'name': 'reserved', 'wire': 'reserved', 'type': 'uint32', 'offset': 92, 'must_be_zero': True}]},
    "SheetRenderValuesView": {'c_type': 'openxml_sheet_render_values_view_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 112, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 112, 'fields': [{'name': 'sheet_name', 'wire': 'sheet_name', 'type': 'str', 'offset': 24, 'required': True}, {'name': 'sheet_uri', 'wire': 'sheet_uri', 'type': 'str', 'offset': 40, 'required': True}, {'name': 'cells', 'wire': 'cells', 'type': 'slice<SheetRenderCell>', 'offset': 56, 'required': True}, {'name': 'resources', 'wire': 'resources', 'type': 'slice<SheetRenderResource>', 'offset': 72, 'required': True}, {'name': 'revision', 'wire': 'revision', 'type': 'uint64', 'offset': 88, 'required': True}, {'name': 'window_start_row0', 'wire': 'window_start_row0', 'type': 'uint32', 'offset': 96, 'required': True}, {'name': 'window_start_col0', 'wire': 'window_start_col0', 'type': 'uint32', 'offset': 100, 'required': True}, {'name': 'total_cells_in_sheet', 'wire': 'total_cells_in_sheet', 'type': 'uint32', 'offset': 104, 'required': True}, {'name': 'truncated', 'wire': 'truncated', 'type': 'uint8', 'offset': 108, 'required': True}, {'name': 'reserved_pad0', 'wire': 'reserved_pad0', 'type': 'uint8', 'offset': 109, 'must_be_zero': True}, {'name': 'reserved_pad1', 'wire': 'reserved_pad1', 'type': 'uint16', 'offset': 110, 'must_be_zero': True}]},
    "DeckRenderQuery": {'c_type': 'openxml_deck_render_query_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 24, 'fields': [{'name': 'slide_locator', 'wire': 'slide_locator', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'slide_index0', 'wire': 'slide_index0', 'type': 'uint32', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'include_tables', 'wire': 'include_tables', 'type': 'uint8', 'offset': 44, 'optional': True, 'bit': 2}, {'name': 'include_charts', 'wire': 'include_charts', 'type': 'uint8', 'offset': 45, 'optional': True, 'bit': 3}, {'name': 'include_resources', 'wire': 'include_resources', 'type': 'uint8', 'offset': 46, 'optional': True, 'bit': 4}, {'name': 'include_notes', 'wire': 'include_notes', 'type': 'uint8', 'offset': 47, 'optional': True, 'bit': 5}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint64', 'offset': 48, 'must_be_zero': True}]},
    "DeckRenderThemeColor": {'c_type': 'openxml_deck_render_theme_color_t', 'kind': 'pod_record', 'extensible': False, 'size': 24, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 24, 'fields': [{'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 0}, {'name': 'slot_index', 'wire': 'slot_index', 'type': 'uint32', 'offset': 16}, {'name': 'base_rgba8', 'wire': 'base_rgba8', 'type': 'uint32', 'offset': 20}]},
    "DeckRenderTheme": {'c_type': 'openxml_deck_render_theme_t', 'kind': 'pod_record', 'extensible': False, 'size': 104, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 104, 'fields': [{'name': 'theme_uri', 'wire': 'theme_uri', 'type': 'str', 'offset': 0}, {'name': 'theme_name', 'wire': 'theme_name', 'type': 'str', 'offset': 16}, {'name': 'major_latin_font', 'wire': 'major_latin_font', 'type': 'str', 'offset': 32}, {'name': 'major_ea_font', 'wire': 'major_ea_font', 'type': 'str', 'offset': 48}, {'name': 'minor_latin_font', 'wire': 'minor_latin_font', 'type': 'str', 'offset': 64}, {'name': 'minor_ea_font', 'wire': 'minor_ea_font', 'type': 'str', 'offset': 80}, {'name': 'color_start', 'wire': 'color_start', 'type': 'uint32', 'offset': 96}, {'name': 'color_count', 'wire': 'color_count', 'type': 'uint32', 'offset': 100}]},
    "DeckRenderMaster": {'c_type': 'openxml_deck_render_master_t', 'kind': 'pod_record', 'extensible': False, 'size': 72, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 72, 'fields': [{'name': 'master_uri', 'wire': 'master_uri', 'type': 'str', 'offset': 0}, {'name': 'theme_uri', 'wire': 'theme_uri', 'type': 'str', 'offset': 16}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 32}, {'name': 'master_id', 'wire': 'master_id', 'type': 'uint32', 'offset': 48}, {'name': 'theme_index', 'wire': 'theme_index', 'type': 'uint32', 'offset': 52}, {'name': 'bg_rgba8', 'wire': 'bg_rgba8', 'type': 'uint32', 'offset': 56}, {'name': 'layout_count', 'wire': 'layout_count', 'type': 'uint32', 'offset': 60}, {'name': 'has_bg_fill', 'wire': 'has_bg_fill', 'type': 'uint8', 'offset': 64}, {'name': 'reserved_pad0', 'wire': 'reserved_pad0', 'type': 'uint8', 'offset': 65, 'must_be_zero': True}, {'name': 'reserved_pad1', 'wire': 'reserved_pad1', 'type': 'uint16', 'offset': 66, 'must_be_zero': True}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint32', 'offset': 68, 'must_be_zero': True}]},
    "DeckRenderLayout": {'c_type': 'openxml_deck_render_layout_t', 'kind': 'pod_record', 'extensible': False, 'size': 80, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 80, 'fields': [{'name': 'layout_uri', 'wire': 'layout_uri', 'type': 'str', 'offset': 0}, {'name': 'master_uri', 'wire': 'master_uri', 'type': 'str', 'offset': 16}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 32}, {'name': 'type_name', 'wire': 'type_name', 'type': 'str', 'offset': 48}, {'name': 'master_index', 'wire': 'master_index', 'type': 'uint32', 'offset': 64}, {'name': 'bg_rgba8', 'wire': 'bg_rgba8', 'type': 'uint32', 'offset': 68}, {'name': 'used_by_slides', 'wire': 'used_by_slides', 'type': 'uint32', 'offset': 72}, {'name': 'has_bg_fill', 'wire': 'has_bg_fill', 'type': 'uint8', 'offset': 76}, {'name': 'reserved_pad0', 'wire': 'reserved_pad0', 'type': 'uint8', 'offset': 77, 'must_be_zero': True}, {'name': 'reserved_pad1', 'wire': 'reserved_pad1', 'type': 'uint16', 'offset': 78, 'must_be_zero': True}]},
    "DeckRenderSlideSummary": {'c_type': 'openxml_deck_render_slide_summary_t', 'kind': 'pod_record', 'extensible': False, 'size': 104, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 104, 'fields': [{'name': 'slide_uri', 'wire': 'slide_uri', 'type': 'str', 'offset': 0}, {'name': 'layout_uri', 'wire': 'layout_uri', 'type': 'str', 'offset': 16}, {'name': 'master_uri', 'wire': 'master_uri', 'type': 'str', 'offset': 32}, {'name': 'theme_uri', 'wire': 'theme_uri', 'type': 'str', 'offset': 48}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 64}, {'name': 'slide_index0', 'wire': 'slide_index0', 'type': 'uint32', 'offset': 80}, {'name': 'slide_id', 'wire': 'slide_id', 'type': 'uint32', 'offset': 84}, {'name': 'layout_index', 'wire': 'layout_index', 'type': 'uint32', 'offset': 88}, {'name': 'master_index', 'wire': 'master_index', 'type': 'uint32', 'offset': 92}, {'name': 'theme_index', 'wire': 'theme_index', 'type': 'uint32', 'offset': 96}, {'name': 'hidden', 'wire': 'hidden', 'type': 'uint8', 'offset': 100}, {'name': 'has_notes', 'wire': 'has_notes', 'type': 'uint8', 'offset': 101}, {'name': 'reserved_pad', 'wire': 'reserved_pad', 'type': 'uint16', 'offset': 102, 'must_be_zero': True}]},
    "DeckRenderPresentationView": {'c_type': 'openxml_deck_render_presentation_view_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 144, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 144, 'fields': [{'name': 'themes', 'wire': 'themes', 'type': 'slice<DeckRenderTheme>', 'offset': 24, 'required': True}, {'name': 'theme_colors', 'wire': 'theme_colors', 'type': 'slice<DeckRenderThemeColor>', 'offset': 40, 'required': True}, {'name': 'masters', 'wire': 'masters', 'type': 'slice<DeckRenderMaster>', 'offset': 56, 'required': True}, {'name': 'layouts', 'wire': 'layouts', 'type': 'slice<DeckRenderLayout>', 'offset': 72, 'required': True}, {'name': 'slides', 'wire': 'slides', 'type': 'slice<DeckRenderSlideSummary>', 'offset': 88, 'required': True}, {'name': 'revision', 'wire': 'revision', 'type': 'uint64', 'offset': 104, 'required': True}, {'name': 'slide_width_emu', 'wire': 'slide_width_emu', 'type': 'int64', 'offset': 112, 'required': True}, {'name': 'slide_height_emu', 'wire': 'slide_height_emu', 'type': 'int64', 'offset': 120, 'required': True}, {'name': 'slide_count', 'wire': 'slide_count', 'type': 'uint32', 'offset': 128, 'required': True}, {'name': 'master_count', 'wire': 'master_count', 'type': 'uint32', 'offset': 132, 'required': True}, {'name': 'layout_count', 'wire': 'layout_count', 'type': 'uint32', 'offset': 136, 'required': True}, {'name': 'theme_count', 'wire': 'theme_count', 'type': 'uint32', 'offset': 140, 'required': True}]},
    "DeckRenderShape": {'c_type': 'openxml_deck_render_shape_t', 'kind': 'pod_record', 'extensible': False, 'size': 168, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 168, 'fields': [{'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 0}, {'name': 'preset_geom', 'wire': 'preset_geom', 'type': 'str', 'offset': 16}, {'name': 'placeholder_type', 'wire': 'placeholder_type', 'type': 'str', 'offset': 32}, {'name': 'x_emu', 'wire': 'x_emu', 'type': 'int64', 'offset': 48}, {'name': 'y_emu', 'wire': 'y_emu', 'type': 'int64', 'offset': 56}, {'name': 'cx_emu', 'wire': 'cx_emu', 'type': 'int64', 'offset': 64}, {'name': 'cy_emu', 'wire': 'cy_emu', 'type': 'int64', 'offset': 72}, {'name': 'line_width_emu', 'wire': 'line_width_emu', 'type': 'int64', 'offset': 80}, {'name': 'id', 'wire': 'id', 'type': 'uint32', 'offset': 88}, {'name': 'parent_shape_id', 'wire': 'parent_shape_id', 'type': 'uint32', 'offset': 92}, {'name': 'kind', 'wire': 'kind', 'type': 'uint32', 'offset': 96, 'enum': 'DeckRenderShapeKind'}, {'name': 'group_depth', 'wire': 'group_depth', 'type': 'uint32', 'offset': 100}, {'name': 'placeholder_idx', 'wire': 'placeholder_idx', 'type': 'int32', 'offset': 104}, {'name': 'rotation_60k', 'wire': 'rotation_60k', 'type': 'int32', 'offset': 108}, {'name': 'fill_rgba8', 'wire': 'fill_rgba8', 'type': 'uint32', 'offset': 112}, {'name': 'fill_source_layer', 'wire': 'fill_source_layer', 'type': 'uint32', 'offset': 116, 'enum': 'DeckRenderSourceLayer'}, {'name': 'line_rgba8', 'wire': 'line_rgba8', 'type': 'uint32', 'offset': 120}, {'name': 'first_paragraph', 'wire': 'first_paragraph', 'type': 'uint32', 'offset': 124}, {'name': 'paragraph_count', 'wire': 'paragraph_count', 'type': 'uint32', 'offset': 128}, {'name': 'table_index', 'wire': 'table_index', 'type': 'uint32', 'offset': 132}, {'name': 'chart_index', 'wire': 'chart_index', 'type': 'uint32', 'offset': 136}, {'name': 'resource_index', 'wire': 'resource_index', 'type': 'uint32', 'offset': 140}, {'name': 'crop_l_pct100k', 'wire': 'crop_l_pct100k', 'type': 'int32', 'offset': 144}, {'name': 'crop_t_pct100k', 'wire': 'crop_t_pct100k', 'type': 'int32', 'offset': 148}, {'name': 'crop_r_pct100k', 'wire': 'crop_r_pct100k', 'type': 'int32', 'offset': 152}, {'name': 'crop_b_pct100k', 'wire': 'crop_b_pct100k', 'type': 'int32', 'offset': 156}, {'name': 'has_fill', 'wire': 'has_fill', 'type': 'uint8', 'offset': 160}, {'name': 'has_line', 'wire': 'has_line', 'type': 'uint8', 'offset': 161}, {'name': 'flip_h', 'wire': 'flip_h', 'type': 'uint8', 'offset': 162}, {'name': 'flip_v', 'wire': 'flip_v', 'type': 'uint8', 'offset': 163}, {'name': 'hidden', 'wire': 'hidden', 'type': 'uint8', 'offset': 164}, {'name': 'reserved_pad0', 'wire': 'reserved_pad0', 'type': 'uint8', 'offset': 165, 'must_be_zero': True}, {'name': 'reserved_pad1', 'wire': 'reserved_pad1', 'type': 'uint16', 'offset': 166, 'must_be_zero': True}]},
    "DeckRenderParagraph": {'c_type': 'openxml_deck_render_paragraph_t', 'kind': 'pod_record', 'extensible': False, 'size': 48, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 48, 'fields': [{'name': 'bullet_char', 'wire': 'bullet_char', 'type': 'str', 'offset': 0}, {'name': 'align', 'wire': 'align', 'type': 'str', 'offset': 16}, {'name': 'level', 'wire': 'level', 'type': 'uint32', 'offset': 32}, {'name': 'first_run', 'wire': 'first_run', 'type': 'uint32', 'offset': 36}, {'name': 'run_count', 'wire': 'run_count', 'type': 'uint32', 'offset': 40}, {'name': 'reserved', 'wire': 'reserved', 'type': 'uint32', 'offset': 44, 'must_be_zero': True}]},
    "DeckRenderRun": {'c_type': 'openxml_deck_render_run_t', 'kind': 'pod_record', 'extensible': False, 'size': 48, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 48, 'fields': [{'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 0}, {'name': 'font_name', 'wire': 'font_name', 'type': 'str', 'offset': 16}, {'name': 'font_size_pt100', 'wire': 'font_size_pt100', 'type': 'int32', 'offset': 32}, {'name': 'color_rgba8', 'wire': 'color_rgba8', 'type': 'uint32', 'offset': 36}, {'name': 'color_source_layer', 'wire': 'color_source_layer', 'type': 'uint32', 'offset': 40, 'enum': 'DeckRenderSourceLayer'}, {'name': 'bold', 'wire': 'bold', 'type': 'uint8', 'offset': 44}, {'name': 'italic', 'wire': 'italic', 'type': 'uint8', 'offset': 45}, {'name': 'underline', 'wire': 'underline', 'type': 'uint8', 'offset': 46}, {'name': 'strike', 'wire': 'strike', 'type': 'uint8', 'offset': 47}]},
    "DeckRenderTable": {'c_type': 'openxml_deck_render_table_t', 'kind': 'pod_record', 'extensible': False, 'size': 24, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 24, 'fields': [{'name': 'shape_id', 'wire': 'shape_id', 'type': 'uint32', 'offset': 0}, {'name': 'row_count', 'wire': 'row_count', 'type': 'uint32', 'offset': 4}, {'name': 'col_count', 'wire': 'col_count', 'type': 'uint32', 'offset': 8}, {'name': 'first_cell', 'wire': 'first_cell', 'type': 'uint32', 'offset': 12}, {'name': 'cell_count', 'wire': 'cell_count', 'type': 'uint32', 'offset': 16}, {'name': 'reserved', 'wire': 'reserved', 'type': 'uint32', 'offset': 20, 'must_be_zero': True}]},
    "DeckRenderTableCell": {'c_type': 'openxml_deck_render_table_cell_t', 'kind': 'pod_record', 'extensible': False, 'size': 48, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 48, 'fields': [{'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 0}, {'name': 'row0', 'wire': 'row0', 'type': 'uint32', 'offset': 16}, {'name': 'col0', 'wire': 'col0', 'type': 'uint32', 'offset': 20}, {'name': 'row_span', 'wire': 'row_span', 'type': 'uint32', 'offset': 24}, {'name': 'col_span', 'wire': 'col_span', 'type': 'uint32', 'offset': 28}, {'name': 'fill_rgba8', 'wire': 'fill_rgba8', 'type': 'uint32', 'offset': 32}, {'name': 'text_rgba8', 'wire': 'text_rgba8', 'type': 'uint32', 'offset': 36}, {'name': 'has_fill', 'wire': 'has_fill', 'type': 'uint8', 'offset': 40}, {'name': 'bold', 'wire': 'bold', 'type': 'uint8', 'offset': 41}, {'name': 'v_merged', 'wire': 'v_merged', 'type': 'uint8', 'offset': 42}, {'name': 'h_merged', 'wire': 'h_merged', 'type': 'uint8', 'offset': 43}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint32', 'offset': 44, 'must_be_zero': True}]},
    "DeckRenderChart": {'c_type': 'openxml_deck_render_chart_t', 'kind': 'pod_record', 'extensible': False, 'size': 104, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 104, 'fields': [{'name': 'chart_uri', 'wire': 'chart_uri', 'type': 'str', 'offset': 0}, {'name': 'chart_type', 'wire': 'chart_type', 'type': 'str', 'offset': 16}, {'name': 'title', 'wire': 'title', 'type': 'str', 'offset': 32}, {'name': 'legend', 'wire': 'legend', 'type': 'str', 'offset': 48}, {'name': 'value_axis_format', 'wire': 'value_axis_format', 'type': 'str', 'offset': 64}, {'name': 'shape_id', 'wire': 'shape_id', 'type': 'uint32', 'offset': 80}, {'name': 'first_category', 'wire': 'first_category', 'type': 'uint32', 'offset': 84}, {'name': 'category_count', 'wire': 'category_count', 'type': 'uint32', 'offset': 88}, {'name': 'first_series', 'wire': 'first_series', 'type': 'uint32', 'offset': 92}, {'name': 'series_count', 'wire': 'series_count', 'type': 'uint32', 'offset': 96}, {'name': 'show_value_labels', 'wire': 'show_value_labels', 'type': 'uint8', 'offset': 100}, {'name': 'reserved_pad0', 'wire': 'reserved_pad0', 'type': 'uint8', 'offset': 101, 'must_be_zero': True}, {'name': 'reserved_pad1', 'wire': 'reserved_pad1', 'type': 'uint16', 'offset': 102, 'must_be_zero': True}]},
    "DeckRenderChartSeries": {'c_type': 'openxml_deck_render_chart_series_t', 'kind': 'pod_record', 'extensible': False, 'size': 24, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 24, 'fields': [{'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 0}, {'name': 'first_value', 'wire': 'first_value', 'type': 'uint32', 'offset': 16}, {'name': 'value_count', 'wire': 'value_count', 'type': 'uint32', 'offset': 20}]},
    "DeckRenderResource": {'c_type': 'openxml_deck_render_resource_t', 'kind': 'pod_record', 'extensible': False, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 56, 'fields': [{'name': 'part_uri', 'wire': 'part_uri', 'type': 'str', 'offset': 0}, {'name': 'rel_id', 'wire': 'rel_id', 'type': 'str', 'offset': 16}, {'name': 'svg_part_uri', 'wire': 'svg_part_uri', 'type': 'str', 'offset': 32}, {'name': 'shape_id', 'wire': 'shape_id', 'type': 'uint32', 'offset': 48}, {'name': 'kind', 'wire': 'kind', 'type': 'uint32', 'offset': 52, 'enum': 'DeckRenderResourceKind'}]},
    "DeckRenderSlideView": {'c_type': 'openxml_deck_render_slide_view_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 352, 'align': 8, 'tail': 0, 'bitmap_words': 3, 'abi_min_size': 352, 'fields': [{'name': 'slide_uri', 'wire': 'slide_uri', 'type': 'str', 'offset': 32, 'required': True}, {'name': 'layout_uri', 'wire': 'layout_uri', 'type': 'str', 'offset': 48, 'required': True}, {'name': 'master_uri', 'wire': 'master_uri', 'type': 'str', 'offset': 64, 'required': True}, {'name': 'theme_uri', 'wire': 'theme_uri', 'type': 'str', 'offset': 80, 'required': True}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 96, 'required': True}, {'name': 'notes', 'wire': 'notes', 'type': 'str', 'offset': 112, 'required': True}, {'name': 'bg_image_uri', 'wire': 'bg_image_uri', 'type': 'str', 'offset': 128, 'required': True}, {'name': 'shapes', 'wire': 'shapes', 'type': 'slice<DeckRenderShape>', 'offset': 144, 'required': True}, {'name': 'paragraphs', 'wire': 'paragraphs', 'type': 'slice<DeckRenderParagraph>', 'offset': 160, 'required': True}, {'name': 'runs', 'wire': 'runs', 'type': 'slice<DeckRenderRun>', 'offset': 176, 'required': True}, {'name': 'tables', 'wire': 'tables', 'type': 'slice<DeckRenderTable>', 'offset': 192, 'required': True}, {'name': 'table_cells', 'wire': 'table_cells', 'type': 'slice<DeckRenderTableCell>', 'offset': 208, 'required': True}, {'name': 'charts', 'wire': 'charts', 'type': 'slice<DeckRenderChart>', 'offset': 224, 'required': True}, {'name': 'chart_series', 'wire': 'chart_series', 'type': 'slice<DeckRenderChartSeries>', 'offset': 240, 'required': True}, {'name': 'chart_categories', 'wire': 'chart_categories', 'type': 'slice<str>', 'offset': 256, 'required': True}, {'name': 'chart_values', 'wire': 'chart_values', 'type': 'slice<f64>', 'offset': 272, 'required': True}, {'name': 'resources', 'wire': 'resources', 'type': 'slice<DeckRenderResource>', 'offset': 288, 'required': True}, {'name': 'revision', 'wire': 'revision', 'type': 'uint64', 'offset': 304, 'required': True}, {'name': 'slide_width_emu', 'wire': 'slide_width_emu', 'type': 'int64', 'offset': 312, 'required': True}, {'name': 'slide_height_emu', 'wire': 'slide_height_emu', 'type': 'int64', 'offset': 320, 'required': True}, {'name': 'slide_index0', 'wire': 'slide_index0', 'type': 'uint32', 'offset': 328, 'required': True}, {'name': 'slide_id', 'wire': 'slide_id', 'type': 'uint32', 'offset': 332, 'required': True}, {'name': 'bg_rgba8', 'wire': 'bg_rgba8', 'type': 'uint32', 'offset': 336, 'required': True}, {'name': 'bg_source_layer', 'wire': 'bg_source_layer', 'type': 'uint32', 'offset': 340, 'required': True, 'enum': 'DeckRenderSourceLayer'}, {'name': 'hidden', 'wire': 'hidden', 'type': 'uint8', 'offset': 344, 'required': True}, {'name': 'has_bg_fill', 'wire': 'has_bg_fill', 'type': 'uint8', 'offset': 345, 'required': True}, {'name': 'reserved_pad', 'wire': 'reserved_pad', 'type': 'uint16', 'offset': 346, 'must_be_zero': True}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint32', 'offset': 348, 'must_be_zero': True}]},
    "WordRenderQuery": {'c_type': 'openxml_word_render_query_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 24, 'fields': [{'name': 'part_uri', 'wire': 'part_uri', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'start_block0', 'wire': 'start_block0', 'type': 'uint32', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'max_blocks', 'wire': 'max_blocks', 'type': 'uint32', 'offset': 44, 'optional': True, 'bit': 2}, {'name': 'section_index0', 'wire': 'section_index0', 'type': 'uint32', 'offset': 48, 'optional': True, 'bit': 3}, {'name': 'story_scope', 'wire': 'story_scope', 'type': 'uint32', 'offset': 52, 'optional': True, 'bit': 4, 'enum': 'WordStoryScope'}, {'name': 'include_headers_footers', 'wire': 'include_headers_footers', 'type': 'uint8', 'offset': 56, 'optional': True, 'bit': 5}, {'name': 'include_theme', 'wire': 'include_theme', 'type': 'uint8', 'offset': 57, 'optional': True, 'bit': 6}, {'name': 'resolve_theme_rgba', 'wire': 'resolve_theme_rgba', 'type': 'uint8', 'offset': 58, 'optional': True, 'bit': 7}, {'name': 'include_table_paragraphs', 'wire': 'include_table_paragraphs', 'type': 'uint8', 'offset': 59, 'optional': True, 'bit': 8}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint32', 'offset': 60, 'must_be_zero': True}]},
    "WordRenderThemeColor": {'c_type': 'openxml_word_render_theme_color_t', 'kind': 'pod_record', 'extensible': False, 'size': 24, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 24, 'fields': [{'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 0}, {'name': 'slot_index', 'wire': 'slot_index', 'type': 'uint32', 'offset': 16}, {'name': 'base_rgba8', 'wire': 'base_rgba8', 'type': 'uint32', 'offset': 20}]},
    "WordRenderStyleEntry": {'c_type': 'openxml_word_render_style_entry_t', 'kind': 'pod_record', 'extensible': False, 'size': 192, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 192, 'fields': [{'name': 'style_id', 'wire': 'style_id', 'type': 'str', 'offset': 0}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 16}, {'name': 'based_on', 'wire': 'based_on', 'type': 'str', 'offset': 32}, {'name': 'next_style', 'wire': 'next_style', 'type': 'str', 'offset': 48}, {'name': 'source_style_id', 'wire': 'source_style_id', 'type': 'str', 'offset': 64}, {'name': 'font_family', 'wire': 'font_family', 'type': 'str', 'offset': 80}, {'name': 'east_asia_font', 'wire': 'east_asia_font', 'type': 'str', 'offset': 96}, {'name': 'kind', 'wire': 'kind', 'type': 'uint32', 'offset': 112, 'enum': 'WordRenderStyleKind'}, {'name': 'source_layer', 'wire': 'source_layer', 'type': 'uint32', 'offset': 116, 'enum': 'WordRenderSourceLayer'}, {'name': 'font_size_pt100', 'wire': 'font_size_pt100', 'type': 'int32', 'offset': 120}, {'name': 'foreground_rgba8', 'wire': 'foreground_rgba8', 'type': 'uint32', 'offset': 124}, {'name': 'shading_rgba8', 'wire': 'shading_rgba8', 'type': 'uint32', 'offset': 128}, {'name': 'alignment', 'wire': 'alignment', 'type': 'uint32', 'offset': 132, 'enum': 'WordRenderAlign'}, {'name': 'space_before_pt100', 'wire': 'space_before_pt100', 'type': 'int32', 'offset': 136}, {'name': 'space_after_pt100', 'wire': 'space_after_pt100', 'type': 'int32', 'offset': 140}, {'name': 'line_spacing_pt100', 'wire': 'line_spacing_pt100', 'type': 'int32', 'offset': 144}, {'name': 'indent_left_pt100', 'wire': 'indent_left_pt100', 'type': 'int32', 'offset': 148}, {'name': 'indent_right_pt100', 'wire': 'indent_right_pt100', 'type': 'int32', 'offset': 152}, {'name': 'first_line_pt100', 'wire': 'first_line_pt100', 'type': 'int32', 'offset': 156}, {'name': 'hanging_pt100', 'wire': 'hanging_pt100', 'type': 'int32', 'offset': 160}, {'name': 'num_id', 'wire': 'num_id', 'type': 'uint32', 'offset': 164}, {'name': 'ilvl', 'wire': 'ilvl', 'type': 'uint32', 'offset': 168}, {'name': 'outline_level', 'wire': 'outline_level', 'type': 'uint32', 'offset': 172}, {'name': 'is_default', 'wire': 'is_default', 'type': 'uint8', 'offset': 176}, {'name': 'is_custom', 'wire': 'is_custom', 'type': 'uint8', 'offset': 177}, {'name': 'bold', 'wire': 'bold', 'type': 'tribool', 'offset': 178}, {'name': 'italic', 'wire': 'italic', 'type': 'tribool', 'offset': 179}, {'name': 'strike', 'wire': 'strike', 'type': 'tribool', 'offset': 180}, {'name': 'caps', 'wire': 'caps', 'type': 'tribool', 'offset': 181}, {'name': 'small_caps', 'wire': 'small_caps', 'type': 'tribool', 'offset': 182}, {'name': 'vanish', 'wire': 'vanish', 'type': 'tribool', 'offset': 183}, {'name': 'has_foreground', 'wire': 'has_foreground', 'type': 'uint8', 'offset': 184}, {'name': 'has_shading', 'wire': 'has_shading', 'type': 'uint8', 'offset': 185}, {'name': 'has_numbering', 'wire': 'has_numbering', 'type': 'uint8', 'offset': 186}, {'name': 'keep_next', 'wire': 'keep_next', 'type': 'uint8', 'offset': 187}, {'name': 'keep_lines', 'wire': 'keep_lines', 'type': 'uint8', 'offset': 188}, {'name': 'page_break_before', 'wire': 'page_break_before', 'type': 'uint8', 'offset': 189}, {'name': 'cycle_detected', 'wire': 'cycle_detected', 'type': 'uint8', 'offset': 190}, {'name': 'chain_truncated', 'wire': 'chain_truncated', 'type': 'uint8', 'offset': 191}]},
    "WordRenderStylesView": {'c_type': 'openxml_word_render_styles_view_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 216, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 216, 'fields': [{'name': 'theme_name', 'wire': 'theme_name', 'type': 'str', 'offset': 24, 'required': True}, {'name': 'theme_uri', 'wire': 'theme_uri', 'type': 'str', 'offset': 40, 'required': True}, {'name': 'major_latin_font', 'wire': 'major_latin_font', 'type': 'str', 'offset': 56, 'required': True}, {'name': 'major_ea_font', 'wire': 'major_ea_font', 'type': 'str', 'offset': 72, 'required': True}, {'name': 'minor_latin_font', 'wire': 'minor_latin_font', 'type': 'str', 'offset': 88, 'required': True}, {'name': 'minor_ea_font', 'wire': 'minor_ea_font', 'type': 'str', 'offset': 104, 'required': True}, {'name': 'default_font_family', 'wire': 'default_font_family', 'type': 'str', 'offset': 120, 'required': True}, {'name': 'default_east_asia_font', 'wire': 'default_east_asia_font', 'type': 'str', 'offset': 136, 'required': True}, {'name': 'theme_colors', 'wire': 'theme_colors', 'type': 'slice<WordRenderThemeColor>', 'offset': 152, 'required': True}, {'name': 'styles', 'wire': 'styles', 'type': 'slice<WordRenderStyleEntry>', 'offset': 168, 'required': True}, {'name': 'revision', 'wire': 'revision', 'type': 'uint64', 'offset': 184, 'required': True}, {'name': 'default_font_size_pt100', 'wire': 'default_font_size_pt100', 'type': 'int32', 'offset': 192, 'required': True}, {'name': 'default_foreground_rgba8', 'wire': 'default_foreground_rgba8', 'type': 'uint32', 'offset': 196, 'required': True}, {'name': 'default_space_after_pt100', 'wire': 'default_space_after_pt100', 'type': 'int32', 'offset': 200, 'required': True}, {'name': 'default_line_spacing_pt100', 'wire': 'default_line_spacing_pt100', 'type': 'int32', 'offset': 204, 'required': True}, {'name': 'theme_color_count', 'wire': 'theme_color_count', 'type': 'uint32', 'offset': 208, 'required': True}, {'name': 'style_count', 'wire': 'style_count', 'type': 'uint32', 'offset': 212, 'required': True}]},
    "WordRenderNumberingLevel": {'c_type': 'openxml_word_render_numbering_level_t', 'kind': 'pod_record', 'extensible': False, 'size': 80, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 80, 'fields': [{'name': 'num_fmt', 'wire': 'num_fmt', 'type': 'str', 'offset': 0}, {'name': 'lvl_text', 'wire': 'lvl_text', 'type': 'str', 'offset': 16}, {'name': 'font_family', 'wire': 'font_family', 'type': 'str', 'offset': 32}, {'name': 'abstract_num_id', 'wire': 'abstract_num_id', 'type': 'uint32', 'offset': 48}, {'name': 'num_id', 'wire': 'num_id', 'type': 'uint32', 'offset': 52}, {'name': 'ilvl', 'wire': 'ilvl', 'type': 'uint32', 'offset': 56}, {'name': 'start', 'wire': 'start', 'type': 'uint32', 'offset': 60}, {'name': 'indent_left_pt100', 'wire': 'indent_left_pt100', 'type': 'int32', 'offset': 64}, {'name': 'hanging_pt100', 'wire': 'hanging_pt100', 'type': 'int32', 'offset': 68}, {'name': 'restart_level', 'wire': 'restart_level', 'type': 'uint32', 'offset': 72}, {'name': 'is_override', 'wire': 'is_override', 'type': 'uint8', 'offset': 76}, {'name': 'reserved_pad0', 'wire': 'reserved_pad0', 'type': 'uint8', 'offset': 77, 'must_be_zero': True}, {'name': 'reserved_pad1', 'wire': 'reserved_pad1', 'type': 'uint16', 'offset': 78, 'must_be_zero': True}]},
    "WordRenderNumberingDef": {'c_type': 'openxml_word_render_numbering_def_t', 'kind': 'pod_record', 'extensible': False, 'size': 16, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 16, 'fields': [{'name': 'num_id', 'wire': 'num_id', 'type': 'uint32', 'offset': 0}, {'name': 'abstract_num_id', 'wire': 'abstract_num_id', 'type': 'uint32', 'offset': 4}, {'name': 'first_level', 'wire': 'first_level', 'type': 'uint32', 'offset': 8}, {'name': 'level_count', 'wire': 'level_count', 'type': 'uint32', 'offset': 12}]},
    "WordRenderNumberingItem": {'c_type': 'openxml_word_render_numbering_item_t', 'kind': 'pod_record', 'extensible': False, 'size': 112, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 112, 'fields': [{'name': 'block_id', 'wire': 'block_id', 'type': 'str', 'offset': 0}, {'name': 'style_id', 'wire': 'style_id', 'type': 'str', 'offset': 16}, {'name': 'rendered_label', 'wire': 'rendered_label', 'type': 'str', 'offset': 32}, {'name': 'num_fmt', 'wire': 'num_fmt', 'type': 'str', 'offset': 48}, {'name': 'lvl_text', 'wire': 'lvl_text', 'type': 'str', 'offset': 64}, {'name': 'para_index', 'wire': 'para_index', 'type': 'uint32', 'offset': 80}, {'name': 'num_id', 'wire': 'num_id', 'type': 'uint32', 'offset': 84}, {'name': 'abstract_num_id', 'wire': 'abstract_num_id', 'type': 'uint32', 'offset': 88}, {'name': 'ilvl', 'wire': 'ilvl', 'type': 'uint32', 'offset': 92}, {'name': 'counter_value', 'wire': 'counter_value', 'type': 'uint32', 'offset': 96}, {'name': 'source_layer', 'wire': 'source_layer', 'type': 'uint32', 'offset': 100, 'enum': 'WordRenderSourceLayer'}, {'name': 'numbered', 'wire': 'numbered', 'type': 'uint8', 'offset': 104}, {'name': 'suppressed', 'wire': 'suppressed', 'type': 'uint8', 'offset': 105}, {'name': 'reserved_pad0', 'wire': 'reserved_pad0', 'type': 'uint16', 'offset': 106, 'must_be_zero': True}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint32', 'offset': 108, 'must_be_zero': True}]},
    "WordRenderNumberingView": {'c_type': 'openxml_word_render_numbering_view_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 88, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 88, 'fields': [{'name': 'definitions', 'wire': 'definitions', 'type': 'slice<WordRenderNumberingDef>', 'offset': 24, 'required': True}, {'name': 'levels', 'wire': 'levels', 'type': 'slice<WordRenderNumberingLevel>', 'offset': 40, 'required': True}, {'name': 'items', 'wire': 'items', 'type': 'slice<WordRenderNumberingItem>', 'offset': 56, 'required': True}, {'name': 'revision', 'wire': 'revision', 'type': 'uint64', 'offset': 72, 'required': True}, {'name': 'total_paragraphs', 'wire': 'total_paragraphs', 'type': 'uint32', 'offset': 80, 'required': True}, {'name': 'total_numbered', 'wire': 'total_numbered', 'type': 'uint32', 'offset': 84, 'required': True}]},
    "WordRenderHeaderFooterRef": {'c_type': 'openxml_word_render_header_footer_ref_t', 'kind': 'pod_record', 'extensible': False, 'size': 64, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 64, 'fields': [{'name': 'rel_id', 'wire': 'rel_id', 'type': 'str', 'offset': 0}, {'name': 'part_uri', 'wire': 'part_uri', 'type': 'str', 'offset': 16}, {'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 32}, {'name': 'section_index', 'wire': 'section_index', 'type': 'uint32', 'offset': 48}, {'name': 'slot', 'wire': 'slot', 'type': 'uint32', 'offset': 52, 'enum': 'WordRenderHeaderSlot'}, {'name': 'present', 'wire': 'present', 'type': 'uint8', 'offset': 56}, {'name': 'inherited', 'wire': 'inherited', 'type': 'uint8', 'offset': 57}, {'name': 'has_page_field', 'wire': 'has_page_field', 'type': 'uint8', 'offset': 58}, {'name': 'has_numpages_field', 'wire': 'has_numpages_field', 'type': 'uint8', 'offset': 59}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint32', 'offset': 60, 'must_be_zero': True}]},
    "WordRenderSection": {'c_type': 'openxml_word_render_section_t', 'kind': 'pod_record', 'extensible': False, 'size': 168, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 168, 'fields': [{'name': 'break_type', 'wire': 'break_type', 'type': 'str', 'offset': 0}, {'name': 'v_align', 'wire': 'v_align', 'type': 'str', 'offset': 16}, {'name': 'doc_grid_type', 'wire': 'doc_grid_type', 'type': 'str', 'offset': 32}, {'name': 'page_width_emu', 'wire': 'page_width_emu', 'type': 'int64', 'offset': 48}, {'name': 'page_height_emu', 'wire': 'page_height_emu', 'type': 'int64', 'offset': 56}, {'name': 'margin_top_emu', 'wire': 'margin_top_emu', 'type': 'int64', 'offset': 64}, {'name': 'margin_right_emu', 'wire': 'margin_right_emu', 'type': 'int64', 'offset': 72}, {'name': 'margin_bottom_emu', 'wire': 'margin_bottom_emu', 'type': 'int64', 'offset': 80}, {'name': 'margin_left_emu', 'wire': 'margin_left_emu', 'type': 'int64', 'offset': 88}, {'name': 'margin_header_emu', 'wire': 'margin_header_emu', 'type': 'int64', 'offset': 96}, {'name': 'margin_footer_emu', 'wire': 'margin_footer_emu', 'type': 'int64', 'offset': 104}, {'name': 'margin_gutter_emu', 'wire': 'margin_gutter_emu', 'type': 'int64', 'offset': 112}, {'name': 'column_space_emu', 'wire': 'column_space_emu', 'type': 'int64', 'offset': 120}, {'name': 'section_index', 'wire': 'section_index', 'type': 'uint32', 'offset': 128}, {'name': 'column_count', 'wire': 'column_count', 'type': 'uint32', 'offset': 132}, {'name': 'page_num_start', 'wire': 'page_num_start', 'type': 'uint32', 'offset': 136}, {'name': 'doc_grid_pitch_pt100', 'wire': 'doc_grid_pitch_pt100', 'type': 'int32', 'offset': 140}, {'name': 'first_block_index', 'wire': 'first_block_index', 'type': 'uint32', 'offset': 144}, {'name': 'block_count', 'wire': 'block_count', 'type': 'uint32', 'offset': 148}, {'name': 'first_story_ref', 'wire': 'first_story_ref', 'type': 'uint32', 'offset': 152}, {'name': 'story_ref_count', 'wire': 'story_ref_count', 'type': 'uint32', 'offset': 156}, {'name': 'landscape', 'wire': 'landscape', 'type': 'uint8', 'offset': 160}, {'name': 'different_first_page', 'wire': 'different_first_page', 'type': 'uint8', 'offset': 161}, {'name': 'has_page_num_start', 'wire': 'has_page_num_start', 'type': 'uint8', 'offset': 162}, {'name': 'has_margins', 'wire': 'has_margins', 'type': 'uint8', 'offset': 163}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint32', 'offset': 164, 'must_be_zero': True}]},
    "WordRenderLayoutView": {'c_type': 'openxml_word_render_layout_view_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 120, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 120, 'fields': [{'name': 'theme_name', 'wire': 'theme_name', 'type': 'str', 'offset': 24, 'required': True}, {'name': 'theme_uri', 'wire': 'theme_uri', 'type': 'str', 'offset': 40, 'required': True}, {'name': 'sections', 'wire': 'sections', 'type': 'slice<WordRenderSection>', 'offset': 56, 'required': True}, {'name': 'header_footer_refs', 'wire': 'header_footer_refs', 'type': 'slice<WordRenderHeaderFooterRef>', 'offset': 72, 'required': True}, {'name': 'revision', 'wire': 'revision', 'type': 'uint64', 'offset': 88, 'required': True}, {'name': 'section_count', 'wire': 'section_count', 'type': 'uint32', 'offset': 96, 'required': True}, {'name': 'paragraph_count', 'wire': 'paragraph_count', 'type': 'uint32', 'offset': 100, 'required': True}, {'name': 'table_count', 'wire': 'table_count', 'type': 'uint32', 'offset': 104, 'required': True}, {'name': 'default_tab_stop_pt100', 'wire': 'default_tab_stop_pt100', 'type': 'int32', 'offset': 108, 'required': True}, {'name': 'zoom_pct100k', 'wire': 'zoom_pct100k', 'type': 'int32', 'offset': 112, 'required': True}, {'name': 'even_odd_headers', 'wire': 'even_odd_headers', 'type': 'uint8', 'offset': 116, 'required': True}, {'name': 'track_revisions', 'wire': 'track_revisions', 'type': 'uint8', 'offset': 117, 'required': True}, {'name': 'reserved_pad', 'wire': 'reserved_pad', 'type': 'uint16', 'offset': 118, 'must_be_zero': True}]},
    "WordRenderTable": {'c_type': 'openxml_word_render_table_t', 'kind': 'pod_record', 'extensible': False, 'size': 88, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 88, 'fields': [{'name': 'block_id', 'wire': 'block_id', 'type': 'str', 'offset': 0}, {'name': 'tbl_style', 'wire': 'tbl_style', 'type': 'str', 'offset': 16}, {'name': 'width_emu', 'wire': 'width_emu', 'type': 'int64', 'offset': 32}, {'name': 'table_index', 'wire': 'table_index', 'type': 'uint32', 'offset': 40}, {'name': 'section_index', 'wire': 'section_index', 'type': 'uint32', 'offset': 44}, {'name': 'parent_table_index', 'wire': 'parent_table_index', 'type': 'uint32', 'offset': 48}, {'name': 'nesting_depth', 'wire': 'nesting_depth', 'type': 'uint32', 'offset': 52}, {'name': 'row_count', 'wire': 'row_count', 'type': 'uint32', 'offset': 56}, {'name': 'col_count', 'wire': 'col_count', 'type': 'uint32', 'offset': 60}, {'name': 'alignment', 'wire': 'alignment', 'type': 'uint32', 'offset': 64, 'enum': 'WordRenderAlign'}, {'name': 'first_grid_col', 'wire': 'first_grid_col', 'type': 'uint32', 'offset': 68}, {'name': 'grid_col_count', 'wire': 'grid_col_count', 'type': 'uint32', 'offset': 72}, {'name': 'first_row', 'wire': 'first_row', 'type': 'uint32', 'offset': 76}, {'name': 'first_cell', 'wire': 'first_cell', 'type': 'uint32', 'offset': 80}, {'name': 'cell_count', 'wire': 'cell_count', 'type': 'uint32', 'offset': 84}]},
    "WordRenderTableRow": {'c_type': 'openxml_word_render_table_row_t', 'kind': 'pod_record', 'extensible': False, 'size': 48, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 48, 'fields': [{'name': 'height_rule', 'wire': 'height_rule', 'type': 'str', 'offset': 0}, {'name': 'height_emu', 'wire': 'height_emu', 'type': 'int64', 'offset': 16}, {'name': 'table_index', 'wire': 'table_index', 'type': 'uint32', 'offset': 24}, {'name': 'row_index', 'wire': 'row_index', 'type': 'uint32', 'offset': 28}, {'name': 'first_cell', 'wire': 'first_cell', 'type': 'uint32', 'offset': 32}, {'name': 'cell_count', 'wire': 'cell_count', 'type': 'uint32', 'offset': 36}, {'name': 'is_header', 'wire': 'is_header', 'type': 'uint8', 'offset': 40}, {'name': 'cant_split', 'wire': 'cant_split', 'type': 'uint8', 'offset': 41}, {'name': 'reserved_pad0', 'wire': 'reserved_pad0', 'type': 'uint16', 'offset': 42, 'must_be_zero': True}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint32', 'offset': 44, 'must_be_zero': True}]},
    "WordRenderTableCell": {'c_type': 'openxml_word_render_table_cell_t', 'kind': 'pod_record', 'extensible': False, 'size': 80, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 80, 'fields': [{'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 0}, {'name': 'v_align', 'wire': 'v_align', 'type': 'str', 'offset': 16}, {'name': 'width_emu', 'wire': 'width_emu', 'type': 'int64', 'offset': 32}, {'name': 'table_index', 'wire': 'table_index', 'type': 'uint32', 'offset': 40}, {'name': 'cell_row0', 'wire': 'cell_row0', 'type': 'uint32', 'offset': 44}, {'name': 'cell_col0', 'wire': 'cell_col0', 'type': 'uint32', 'offset': 48}, {'name': 'grid_span', 'wire': 'grid_span', 'type': 'uint32', 'offset': 52}, {'name': 'fill_rgba8', 'wire': 'fill_rgba8', 'type': 'uint32', 'offset': 56}, {'name': 'border_rgba8', 'wire': 'border_rgba8', 'type': 'uint32', 'offset': 60}, {'name': 'first_paragraph_index', 'wire': 'first_paragraph_index', 'type': 'uint32', 'offset': 64}, {'name': 'paragraph_count', 'wire': 'paragraph_count', 'type': 'uint32', 'offset': 68}, {'name': 'v_merge', 'wire': 'v_merge', 'type': 'uint8', 'offset': 72}, {'name': 'has_fill', 'wire': 'has_fill', 'type': 'uint8', 'offset': 73}, {'name': 'has_border', 'wire': 'has_border', 'type': 'uint8', 'offset': 74}, {'name': 'reserved_pad0', 'wire': 'reserved_pad0', 'type': 'uint8', 'offset': 75, 'must_be_zero': True}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint32', 'offset': 76, 'must_be_zero': True}]},
    "WordRenderTablesView": {'c_type': 'openxml_word_render_tables_view_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 104, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 104, 'fields': [{'name': 'tables', 'wire': 'tables', 'type': 'slice<WordRenderTable>', 'offset': 24, 'required': True}, {'name': 'grid_col_widths_emu', 'wire': 'grid_col_widths_emu', 'type': 'slice<i64>', 'offset': 40, 'required': True}, {'name': 'rows', 'wire': 'rows', 'type': 'slice<WordRenderTableRow>', 'offset': 56, 'required': True}, {'name': 'cells', 'wire': 'cells', 'type': 'slice<WordRenderTableCell>', 'offset': 72, 'required': True}, {'name': 'revision', 'wire': 'revision', 'type': 'uint64', 'offset': 88, 'required': True}, {'name': 'table_count', 'wire': 'table_count', 'type': 'uint32', 'offset': 96, 'required': True}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint32', 'offset': 100, 'must_be_zero': True}]},
    "WordRenderParagraph": {'c_type': 'openxml_word_render_paragraph_t', 'kind': 'pod_record', 'extensible': False, 'size': 176, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 176, 'fields': [{'name': 'part_uri', 'wire': 'part_uri', 'type': 'str', 'offset': 0}, {'name': 'block_id', 'wire': 'block_id', 'type': 'str', 'offset': 16}, {'name': 'style_id', 'wire': 'style_id', 'type': 'str', 'offset': 32}, {'name': 'rendered_list_label', 'wire': 'rendered_list_label', 'type': 'str', 'offset': 48}, {'name': 'plain_text', 'wire': 'plain_text', 'type': 'str', 'offset': 64}, {'name': 'para_index', 'wire': 'para_index', 'type': 'uint32', 'offset': 80}, {'name': 'section_index', 'wire': 'section_index', 'type': 'uint32', 'offset': 84}, {'name': 'story_scope', 'wire': 'story_scope', 'type': 'uint32', 'offset': 88, 'enum': 'WordStoryScope'}, {'name': 'table_index', 'wire': 'table_index', 'type': 'uint32', 'offset': 92}, {'name': 'table_row0', 'wire': 'table_row0', 'type': 'uint32', 'offset': 96}, {'name': 'table_col0', 'wire': 'table_col0', 'type': 'uint32', 'offset': 100}, {'name': 'alignment', 'wire': 'alignment', 'type': 'uint32', 'offset': 104, 'enum': 'WordRenderAlign'}, {'name': 'outline_level', 'wire': 'outline_level', 'type': 'uint32', 'offset': 108}, {'name': 'space_before_pt100', 'wire': 'space_before_pt100', 'type': 'int32', 'offset': 112}, {'name': 'space_after_pt100', 'wire': 'space_after_pt100', 'type': 'int32', 'offset': 116}, {'name': 'line_spacing_pt100', 'wire': 'line_spacing_pt100', 'type': 'int32', 'offset': 120}, {'name': 'indent_left_pt100', 'wire': 'indent_left_pt100', 'type': 'int32', 'offset': 124}, {'name': 'indent_right_pt100', 'wire': 'indent_right_pt100', 'type': 'int32', 'offset': 128}, {'name': 'first_line_pt100', 'wire': 'first_line_pt100', 'type': 'int32', 'offset': 132}, {'name': 'hanging_pt100', 'wire': 'hanging_pt100', 'type': 'int32', 'offset': 136}, {'name': 'num_id', 'wire': 'num_id', 'type': 'uint32', 'offset': 140}, {'name': 'ilvl', 'wire': 'ilvl', 'type': 'uint32', 'offset': 144}, {'name': 'first_run', 'wire': 'first_run', 'type': 'uint32', 'offset': 148}, {'name': 'run_count', 'wire': 'run_count', 'type': 'uint32', 'offset': 152}, {'name': 'table_depth', 'wire': 'table_depth', 'type': 'uint32', 'offset': 156}, {'name': 'textbox_depth', 'wire': 'textbox_depth', 'type': 'uint32', 'offset': 160}, {'name': 'keep_next', 'wire': 'keep_next', 'type': 'uint8', 'offset': 164}, {'name': 'keep_lines', 'wire': 'keep_lines', 'type': 'uint8', 'offset': 165}, {'name': 'page_break_before', 'wire': 'page_break_before', 'type': 'uint8', 'offset': 166}, {'name': 'widow_control', 'wire': 'widow_control', 'type': 'uint8', 'offset': 167}, {'name': 'bidi', 'wire': 'bidi', 'type': 'uint8', 'offset': 168}, {'name': 'numbered', 'wire': 'numbered', 'type': 'uint8', 'offset': 169}, {'name': 'reserved_pad0', 'wire': 'reserved_pad0', 'type': 'uint16', 'offset': 170, 'must_be_zero': True}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint32', 'offset': 172, 'must_be_zero': True}]},
    "WordRenderRun": {'c_type': 'openxml_word_render_run_t', 'kind': 'pod_record', 'extensible': False, 'size': 192, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 192, 'fields': [{'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 0}, {'name': 'r_style_id', 'wire': 'r_style_id', 'type': 'str', 'offset': 16}, {'name': 'source_style_id', 'wire': 'source_style_id', 'type': 'str', 'offset': 32}, {'name': 'font_family', 'wire': 'font_family', 'type': 'str', 'offset': 48}, {'name': 'east_asia_font', 'wire': 'east_asia_font', 'type': 'str', 'offset': 64}, {'name': 'underline', 'wire': 'underline', 'type': 'str', 'offset': 80}, {'name': 'highlight', 'wire': 'highlight', 'type': 'str', 'offset': 96}, {'name': 'hyperlink_url', 'wire': 'hyperlink_url', 'type': 'str', 'offset': 112}, {'name': 'hyperlink_anchor', 'wire': 'hyperlink_anchor', 'type': 'str', 'offset': 128}, {'name': 'para_index', 'wire': 'para_index', 'type': 'uint32', 'offset': 144}, {'name': 'run_index', 'wire': 'run_index', 'type': 'uint32', 'offset': 148}, {'name': 'source_byte_offset', 'wire': 'source_byte_offset', 'type': 'uint32', 'offset': 152}, {'name': 'source_byte_len', 'wire': 'source_byte_len', 'type': 'uint32', 'offset': 156}, {'name': 'font_size_pt100', 'wire': 'font_size_pt100', 'type': 'int32', 'offset': 160}, {'name': 'foreground_rgba8', 'wire': 'foreground_rgba8', 'type': 'uint32', 'offset': 164}, {'name': 'shading_rgba8', 'wire': 'shading_rgba8', 'type': 'uint32', 'offset': 168}, {'name': 'source_layer', 'wire': 'source_layer', 'type': 'uint32', 'offset': 172, 'enum': 'WordRenderSourceLayer'}, {'name': 'resource_index', 'wire': 'resource_index', 'type': 'uint32', 'offset': 176}, {'name': 'bold', 'wire': 'bold', 'type': 'tribool', 'offset': 180}, {'name': 'italic', 'wire': 'italic', 'type': 'tribool', 'offset': 181}, {'name': 'strike', 'wire': 'strike', 'type': 'tribool', 'offset': 182}, {'name': 'caps', 'wire': 'caps', 'type': 'tribool', 'offset': 183}, {'name': 'small_caps', 'wire': 'small_caps', 'type': 'tribool', 'offset': 184}, {'name': 'vanish', 'wire': 'vanish', 'type': 'tribool', 'offset': 185}, {'name': 'has_foreground', 'wire': 'has_foreground', 'type': 'uint8', 'offset': 186}, {'name': 'has_shading', 'wire': 'has_shading', 'type': 'uint8', 'offset': 187}, {'name': 'is_tab', 'wire': 'is_tab', 'type': 'uint8', 'offset': 188}, {'name': 'is_break', 'wire': 'is_break', 'type': 'uint8', 'offset': 189}, {'name': 'cycle_detected', 'wire': 'cycle_detected', 'type': 'uint8', 'offset': 190}, {'name': 'chain_truncated', 'wire': 'chain_truncated', 'type': 'uint8', 'offset': 191}]},
    "WordRenderTextView": {'c_type': 'openxml_word_render_text_view_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 96, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 96, 'fields': [{'name': 'part_uri', 'wire': 'part_uri', 'type': 'str', 'offset': 24, 'required': True}, {'name': 'paragraphs', 'wire': 'paragraphs', 'type': 'slice<WordRenderParagraph>', 'offset': 40, 'required': True}, {'name': 'runs', 'wire': 'runs', 'type': 'slice<WordRenderRun>', 'offset': 56, 'required': True}, {'name': 'revision', 'wire': 'revision', 'type': 'uint64', 'offset': 72, 'required': True}, {'name': 'story_scope', 'wire': 'story_scope', 'type': 'uint32', 'offset': 80, 'required': True, 'enum': 'WordStoryScope'}, {'name': 'total_paragraphs', 'wire': 'total_paragraphs', 'type': 'uint32', 'offset': 84, 'required': True}, {'name': 'start_block0', 'wire': 'start_block0', 'type': 'uint32', 'offset': 88, 'required': True}, {'name': 'truncated', 'wire': 'truncated', 'type': 'uint8', 'offset': 92, 'required': True}, {'name': 'reserved_pad0', 'wire': 'reserved_pad0', 'type': 'uint8', 'offset': 93, 'must_be_zero': True}, {'name': 'reserved_pad1', 'wire': 'reserved_pad1', 'type': 'uint16', 'offset': 94, 'must_be_zero': True}]},
    "WordRenderField": {'c_type': 'openxml_word_render_field_t', 'kind': 'pod_record', 'extensible': False, 'size': 128, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 128, 'fields': [{'name': 'part_uri', 'wire': 'part_uri', 'type': 'str', 'offset': 0}, {'name': 'field_id', 'wire': 'field_id', 'type': 'str', 'offset': 16}, {'name': 'block_id', 'wire': 'block_id', 'type': 'str', 'offset': 32}, {'name': 'field_type', 'wire': 'field_type', 'type': 'str', 'offset': 48}, {'name': 'instruction', 'wire': 'instruction', 'type': 'str', 'offset': 64}, {'name': 'cached_text', 'wire': 'cached_text', 'type': 'str', 'offset': 80}, {'name': 'target_bookmark', 'wire': 'target_bookmark', 'type': 'str', 'offset': 96}, {'name': 'field_index', 'wire': 'field_index', 'type': 'uint32', 'offset': 112}, {'name': 'para_index', 'wire': 'para_index', 'type': 'uint32', 'offset': 116}, {'name': 'story_scope', 'wire': 'story_scope', 'type': 'uint32', 'offset': 120, 'enum': 'WordStoryScope'}, {'name': 'is_complex', 'wire': 'is_complex', 'type': 'uint8', 'offset': 124}, {'name': 'is_dirty', 'wire': 'is_dirty', 'type': 'uint8', 'offset': 125}, {'name': 'is_locked', 'wire': 'is_locked', 'type': 'uint8', 'offset': 126}, {'name': 'reserved_pad', 'wire': 'reserved_pad', 'type': 'uint8', 'offset': 127, 'must_be_zero': True}]},
    "WordRenderFieldsView": {'c_type': 'openxml_word_render_fields_view_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'fields', 'wire': 'fields', 'type': 'slice<WordRenderField>', 'offset': 24, 'required': True}, {'name': 'revision', 'wire': 'revision', 'type': 'uint64', 'offset': 40, 'required': True}, {'name': 'field_count', 'wire': 'field_count', 'type': 'uint32', 'offset': 48, 'required': True}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint32', 'offset': 52, 'must_be_zero': True}]},
    "WordRenderBookmark": {'c_type': 'openxml_word_render_bookmark_t', 'kind': 'pod_record', 'extensible': False, 'size': 144, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 144, 'fields': [{'name': 'id', 'wire': 'id', 'type': 'str', 'offset': 0}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 16}, {'name': 'scope', 'wire': 'scope', 'type': 'str', 'offset': 32}, {'name': 'part_uri', 'wire': 'part_uri', 'type': 'str', 'offset': 48}, {'name': 'start_block_id', 'wire': 'start_block_id', 'type': 'str', 'offset': 64}, {'name': 'end_block_id', 'wire': 'end_block_id', 'type': 'str', 'offset': 80}, {'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 96}, {'name': 'bookmark_index', 'wire': 'bookmark_index', 'type': 'uint32', 'offset': 112}, {'name': 'start_para_index', 'wire': 'start_para_index', 'type': 'uint32', 'offset': 116}, {'name': 'end_para_index', 'wire': 'end_para_index', 'type': 'uint32', 'offset': 120}, {'name': 'start_offset', 'wire': 'start_offset', 'type': 'uint32', 'offset': 124}, {'name': 'end_offset', 'wire': 'end_offset', 'type': 'uint32', 'offset': 128}, {'name': 'spans_blocks', 'wire': 'spans_blocks', 'type': 'uint8', 'offset': 132}, {'name': 'spans_cells', 'wire': 'spans_cells', 'type': 'uint8', 'offset': 133}, {'name': 'inside_field', 'wire': 'inside_field', 'type': 'uint8', 'offset': 134}, {'name': 'is_column', 'wire': 'is_column', 'type': 'uint8', 'offset': 135}, {'name': 'hidden', 'wire': 'hidden', 'type': 'uint8', 'offset': 136}, {'name': 'balanced', 'wire': 'balanced', 'type': 'uint8', 'offset': 137}, {'name': 'has_end', 'wire': 'has_end', 'type': 'uint8', 'offset': 138}, {'name': 'reserved_pad0', 'wire': 'reserved_pad0', 'type': 'uint8', 'offset': 139, 'must_be_zero': True}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint32', 'offset': 140, 'must_be_zero': True}]},
    "WordRenderBookmarksView": {'c_type': 'openxml_word_render_bookmarks_view_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'bookmarks', 'wire': 'bookmarks', 'type': 'slice<WordRenderBookmark>', 'offset': 24, 'required': True}, {'name': 'revision', 'wire': 'revision', 'type': 'uint64', 'offset': 40, 'required': True}, {'name': 'bookmark_count', 'wire': 'bookmark_count', 'type': 'uint32', 'offset': 48, 'required': True}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint32', 'offset': 52, 'must_be_zero': True}]},
    "WordRenderMediaItem": {'c_type': 'openxml_word_render_media_item_t', 'kind': 'pod_record', 'extensible': False, 'size': 232, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 232, 'fields': [{'name': 'part_uri', 'wire': 'part_uri', 'type': 'str', 'offset': 0}, {'name': 'svg_part_uri', 'wire': 'svg_part_uri', 'type': 'str', 'offset': 16}, {'name': 'rel_id', 'wire': 'rel_id', 'type': 'str', 'offset': 32}, {'name': 'owner_part_uri', 'wire': 'owner_part_uri', 'type': 'str', 'offset': 48}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 64}, {'name': 'alt_text', 'wire': 'alt_text', 'type': 'str', 'offset': 80}, {'name': 'content_type', 'wire': 'content_type', 'type': 'str', 'offset': 96}, {'name': 'wrap_mode', 'wire': 'wrap_mode', 'type': 'str', 'offset': 112}, {'name': 'byte_size', 'wire': 'byte_size', 'type': 'uint64', 'offset': 128}, {'name': 'svg_byte_size', 'wire': 'svg_byte_size', 'type': 'uint64', 'offset': 136}, {'name': 'cx_emu', 'wire': 'cx_emu', 'type': 'int64', 'offset': 144}, {'name': 'cy_emu', 'wire': 'cy_emu', 'type': 'int64', 'offset': 152}, {'name': 'x_emu', 'wire': 'x_emu', 'type': 'int64', 'offset': 160}, {'name': 'y_emu', 'wire': 'y_emu', 'type': 'int64', 'offset': 168}, {'name': 'resource_index', 'wire': 'resource_index', 'type': 'uint32', 'offset': 176}, {'name': 'para_index', 'wire': 'para_index', 'type': 'uint32', 'offset': 180}, {'name': 'run_index', 'wire': 'run_index', 'type': 'uint32', 'offset': 184}, {'name': 'drawing_id', 'wire': 'drawing_id', 'type': 'uint32', 'offset': 188}, {'name': 'kind', 'wire': 'kind', 'type': 'uint32', 'offset': 192, 'enum': 'WordRenderResourceKind'}, {'name': 'story_scope', 'wire': 'story_scope', 'type': 'uint32', 'offset': 196, 'enum': 'WordStoryScope'}, {'name': 'rotation_60k', 'wire': 'rotation_60k', 'type': 'int32', 'offset': 200}, {'name': 'opacity_pct100k', 'wire': 'opacity_pct100k', 'type': 'int32', 'offset': 204}, {'name': 'crop_l_pct100k', 'wire': 'crop_l_pct100k', 'type': 'int32', 'offset': 208}, {'name': 'crop_t_pct100k', 'wire': 'crop_t_pct100k', 'type': 'int32', 'offset': 212}, {'name': 'crop_r_pct100k', 'wire': 'crop_r_pct100k', 'type': 'int32', 'offset': 216}, {'name': 'crop_b_pct100k', 'wire': 'crop_b_pct100k', 'type': 'int32', 'offset': 220}, {'name': 'is_floating', 'wire': 'is_floating', 'type': 'uint8', 'offset': 224}, {'name': 'has_svg', 'wire': 'has_svg', 'type': 'uint8', 'offset': 225}, {'name': 'has_crop', 'wire': 'has_crop', 'type': 'uint8', 'offset': 226}, {'name': 'reserved_pad0', 'wire': 'reserved_pad0', 'type': 'uint8', 'offset': 227, 'must_be_zero': True}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint32', 'offset': 228, 'must_be_zero': True}]},
    "WordRenderMediaView": {'c_type': 'openxml_word_render_media_view_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'items', 'wire': 'items', 'type': 'slice<WordRenderMediaItem>', 'offset': 24, 'required': True}, {'name': 'revision', 'wire': 'revision', 'type': 'uint64', 'offset': 40, 'required': True}, {'name': 'item_count', 'wire': 'item_count', 'type': 'uint32', 'offset': 48, 'required': True}, {'name': 'reserved_tail', 'wire': 'reserved_tail', 'type': 'uint32', 'offset': 52, 'must_be_zero': True}]},
    "EditReceipt": {'c_type': 'openxml_edit_receipt_t', 'kind': 'pod_record', 'extensible': False, 'size': 16, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 16, 'fields': [{'name': 'revision', 'wire': 'revision', 'type': 'uint64', 'offset': 0}, {'name': 'changed', 'wire': 'changed', 'type': 'uint32', 'offset': 8}, {'name': 'reserved', 'wire': 'reserved', 'type': 'uint32', 'offset': 12, 'must_be_zero': True}]},
    "MatrixWriteReceipt": {'c_type': 'openxml_matrix_write_receipt_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'revision', 'wire': 'revision', 'type': 'uint64', 'offset': 24}, {'name': 'processed', 'wire': 'processed', 'type': 'uint64', 'offset': 32}, {'name': 'failed_index0', 'wire': 'failed_index0', 'type': 'uint64', 'offset': 40}, {'name': 'status', 'wire': 'status', 'type': 'int32', 'offset': 48}, {'name': 'reserved', 'wire': 'reserved', 'type': 'uint32', 'offset': 52, 'must_be_zero': True}]},
    "ResolvedRunStyle": {'c_type': 'openxml_resolved_run_style_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 104, 'align': 8, 'tail': 6, 'bitmap_words': 2, 'abi_min_size': 104, 'fields': [{'name': 'style_id', 'wire': 'style_id', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'font_family', 'wire': 'font_family', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'source_style_id', 'wire': 'source_style_id', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'revision', 'wire': 'revision', 'type': 'uint64', 'offset': 72, 'required': True}, {'name': 'font_size_pt100', 'wire': 'font_size_pt100', 'type': 'int32', 'offset': 80, 'optional': True, 'bit': 3}, {'name': 'foreground_rgba8', 'wire': 'foreground_rgba8', 'type': 'uint32', 'offset': 84, 'optional': True, 'bit': 4}, {'name': 'source_layer', 'wire': 'source_layer', 'type': 'uint32', 'offset': 88, 'required': True}, {'name': 'bold', 'wire': 'bold', 'type': 'tribool', 'offset': 92, 'optional': True, 'bit': 5}, {'name': 'italic', 'wire': 'italic', 'type': 'tribool', 'offset': 93, 'optional': True, 'bit': 6}, {'name': 'reserved', 'wire': 'reserved', 'type': 'uint16', 'offset': 94, 'must_be_zero': True}, {'name': 'cycle_detected', 'wire': 'cycle_detected', 'type': 'tribool', 'offset': 96, 'optional': True, 'bit': 7}, {'name': 'chain_truncated', 'wire': 'chain_truncated', 'type': 'tribool', 'offset': 97, 'optional': True, 'bit': 8}]},
    "OmmlNode": {'c_type': 'openxml_omml_node_t', 'kind': 'pod_record', 'extensible': False, 'size': 32, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 32, 'fields': [{'name': 'kind', 'wire': 'kind', 'type': 'uint16', 'offset': 0, 'enum': 'OmmlNodeKind'}, {'name': 'role', 'wire': 'role', 'type': 'uint16', 'offset': 2, 'enum': 'OmmlSlotRole'}, {'name': 'parent_idx', 'wire': 'parent_idx', 'type': 'uint32', 'offset': 4}, {'name': 'first_child_idx', 'wire': 'first_child_idx', 'type': 'uint32', 'offset': 8}, {'name': 'next_sibling_idx', 'wire': 'next_sibling_idx', 'type': 'uint32', 'offset': 12}, {'name': 'text_offset', 'wire': 'text_offset', 'type': 'uint32', 'offset': 16}, {'name': 'text_len', 'wire': 'text_len', 'type': 'uint32', 'offset': 20}, {'name': 'props_idx', 'wire': 'props_idx', 'type': 'uint32', 'offset': 24}, {'name': 'flags', 'wire': 'flags', 'type': 'uint32', 'offset': 28, 'must_be_zero': True}]},
    "OmmlProps": {'c_type': 'openxml_omml_props_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 40, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 40, 'fields': [{'name': 'begin_char_utf32', 'wire': 'begin_char_utf32', 'type': 'uint32', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'end_char_utf32', 'wire': 'end_char_utf32', 'type': 'uint32', 'offset': 28, 'optional': True, 'bit': 1}, {'name': 'matrix_rows', 'wire': 'matrix_rows', 'type': 'uint16', 'offset': 32, 'optional': True, 'bit': 2}, {'name': 'matrix_cols', 'wire': 'matrix_cols', 'type': 'uint16', 'offset': 34, 'optional': True, 'bit': 3}, {'name': 'frac_type', 'wire': 'frac_type', 'type': 'uint8', 'offset': 36, 'optional': True, 'bit': 4, 'enum': 'OmmlFracType'}, {'name': 'delim_grow', 'wire': 'delim_grow', 'type': 'tribool', 'offset': 37, 'optional': True, 'bit': 5}, {'name': 'rad_hide_deg', 'wire': 'rad_hide_deg', 'type': 'tribool', 'offset': 38, 'optional': True, 'bit': 6}, {'name': 'script_style', 'wire': 'script_style', 'type': 'uint8', 'offset': 39, 'optional': True, 'bit': 7, 'enum': 'OmmlScriptStyle'}]},
    "OmmlTree": {'c_type': 'openxml_omml_tree_t', 'kind': 'flat_node_pool', 'extensible': True, 'size': 80, 'align': 8, 'tail': 3, 'bitmap_words': 2, 'abi_min_size': 80, 'fields': [{'name': 'nodes', 'wire': 'nodes', 'type': 'slice<OmmlNode>', 'offset': 24, 'required': True}, {'name': 'utf8_pool', 'wire': 'utf8_pool', 'type': 'str', 'offset': 40, 'required': True}, {'name': 'props_pool', 'wire': 'props_pool', 'type': 'slice<OmmlProps>', 'offset': 56, 'optional': True, 'bit': 0}, {'name': 'max_depth_limit', 'wire': 'max_depth_limit', 'type': 'uint32', 'offset': 72, 'optional': True, 'bit': 1}, {'name': 'display_mode', 'wire': 'display_mode', 'type': 'uint8', 'offset': 76, 'optional': True, 'bit': 2, 'enum': 'OmmlDisplayMode'}]},
    "CellValue": {'c_type': 'openxml_cell_value_t', 'kind': 'pod_record', 'extensible': False, 'size': 32, 'align': 8, 'tail': 0, 'bitmap_words': 0, 'abi_min_size': 32, 'fields': [{'name': 'number_val', 'wire': 'number_val', 'type': 'f64', 'offset': 0}, {'name': 'text_or_formula', 'wire': 'text_or_formula', 'type': 'str', 'offset': 8}, {'name': 'style_xf_id', 'wire': 'style_xf_id', 'type': 'uint32', 'offset': 24}, {'name': 'kind', 'wire': 'kind', 'type': 'uint8', 'offset': 28, 'enum': 'CellValueKind'}, {'name': 'bool_val', 'wire': 'bool_val', 'type': 'uint8', 'offset': 29}, {'name': 'error_code', 'wire': 'error_code', 'type': 'uint8', 'offset': 30, 'enum': 'SheetErrorCode'}, {'name': 'apply_style_xf', 'wire': 'apply_style_xf', 'type': 'tribool', 'offset': 31}]},
    "SessionOptions": {'c_type': 'openxml_session_options_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 88, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 24, 'fields': [{'name': 'host_revision_token', 'wire': 'host_revision_token', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'target_part_uri', 'wire': 'target_part_uri', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'event_callback', 'wire': 'event_callback', 'type': 'openxml_live_event_fn', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'event_context', 'wire': 'event_context', 'type': 'opaque_ptr', 'offset': 64, 'optional': True, 'bit': 3}, {'name': 'host_kind', 'wire': 'host_kind', 'type': 'uint32', 'offset': 72, 'optional': True, 'bit': 4, 'enum': 'LiveHostKind'}, {'name': 'session_perms', 'wire': 'session_perms', 'type': 'uint32', 'offset': 76, 'optional': True, 'bit': 5}, {'name': 'host_perms', 'wire': 'host_perms', 'type': 'uint32', 'offset': 80, 'optional': True, 'bit': 6}, {'name': 'reserved', 'wire': 'reserved', 'type': 'uint32', 'offset': 84, 'must_be_zero': True}]},
    "HostFence": {'c_type': 'openxml_host_fence_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 72, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 40, 'fields': [{'name': 'canonical_range_sha256', 'wire': 'canonical_range_sha256', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'host_revision_token', 'wire': 'host_revision_token', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'expected_revision', 'wire': 'expected_revision', 'type': 'uint64', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'host_perms', 'wire': 'host_perms', 'type': 'uint32', 'offset': 64, 'optional': True, 'bit': 2}, {'name': 'reserved', 'wire': 'reserved', 'type': 'uint32', 'offset': 68, 'must_be_zero': True}]},
    "SessionInfo": {'c_type': 'openxml_session_info_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 72, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 24, 'fields': [{'name': 'doc_revision', 'wire': 'doc_revision', 'type': 'uint64', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'base_revision', 'wire': 'base_revision', 'type': 'uint64', 'offset': 32, 'optional': True, 'bit': 1}, {'name': 'attach_mode', 'wire': 'attach_mode', 'type': 'uint32', 'offset': 40, 'optional': True, 'bit': 2, 'enum': 'SessionAttachMode'}, {'name': 'host_kind', 'wire': 'host_kind', 'type': 'uint32', 'offset': 44, 'optional': True, 'bit': 3, 'enum': 'LiveHostKind'}, {'name': 'doc_session', 'wire': 'doc_session', 'type': 'uint32', 'offset': 48, 'optional': True, 'bit': 4, 'enum': 'Session'}, {'name': 'doc_perms', 'wire': 'doc_perms', 'type': 'uint32', 'offset': 52, 'optional': True, 'bit': 5}, {'name': 'session_perms', 'wire': 'session_perms', 'type': 'uint32', 'offset': 56, 'optional': True, 'bit': 6}, {'name': 'host_perms', 'wire': 'host_perms', 'type': 'uint32', 'offset': 60, 'optional': True, 'bit': 7}, {'name': 'effective_perms', 'wire': 'effective_perms', 'type': 'uint32', 'offset': 64, 'optional': True, 'bit': 8}, {'name': 'detached', 'wire': 'detached', 'type': 'uint8', 'offset': 68, 'optional': True, 'bit': 9}, {'name': 'has_host_token', 'wire': 'has_host_token', 'type': 'uint8', 'offset': 69, 'optional': True, 'bit': 10}, {'name': 'reserved_flags', 'wire': 'reserved_flags', 'type': 'uint16', 'offset': 70, 'must_be_zero': True}]},
    "LivePatchInfo": {'c_type': 'openxml_live_patch_info_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 24, 'fields': [{'name': 'base_revision', 'wire': 'base_revision', 'type': 'uint64', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'target_revision', 'wire': 'target_revision', 'type': 'uint64', 'offset': 32, 'optional': True, 'bit': 1}, {'name': 'payload_bytes', 'wire': 'payload_bytes', 'type': 'uint64', 'offset': 40, 'optional': True, 'bit': 2}, {'name': 'patch_kind', 'wire': 'patch_kind', 'type': 'uint32', 'offset': 48, 'optional': True, 'bit': 3, 'enum': 'LivePatchKind'}, {'name': 'change_scope', 'wire': 'change_scope', 'type': 'uint32', 'offset': 52, 'optional': True, 'bit': 4, 'enum': 'ChangeScope'}, {'name': 'changed_part_count', 'wire': 'changed_part_count', 'type': 'uint32', 'offset': 56, 'optional': True, 'bit': 5}, {'name': 'fence_verified', 'wire': 'fence_verified', 'type': 'uint32', 'offset': 60, 'optional': True, 'bit': 6}]},
    "CmdWordInsertColumns": {'c_type': 'openxml_cmd_word_insert_columns_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 96, 'align': 8, 'tail': 5, 'bitmap_words': 2, 'abi_min_size': 96, 'fields': [{'name': 'table_locator', 'wire': 'table_locator', 'type': 'str', 'offset': 24, 'required': True}, {'name': 'col_widths_emu', 'wire': 'col_widths_emu', 'type': 'slice<i64>', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'initial_cell_texts', 'wire': 'initial_cell_texts', 'type': 'slice<str>', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'default_width_emu', 'wire': 'default_width_emu', 'type': 'int64', 'offset': 72, 'optional': True, 'bit': 2}, {'name': 'insert_at_col0', 'wire': 'insert_at_col0', 'type': 'uint32', 'offset': 80, 'required': True}, {'name': 'col_count', 'wire': 'col_count', 'type': 'uint32', 'offset': 84, 'required': True, 'range': [1, 63]}, {'name': 'copy_adjacent_style', 'wire': 'copy_adjacent_style', 'type': 'tribool', 'offset': 88, 'optional': True, 'bit': 3}, {'name': 'adjust_table_grid', 'wire': 'adjust_table_grid', 'type': 'tribool', 'offset': 89, 'optional': True, 'bit': 4}, {'name': 'merge_conflict_policy', 'wire': 'merge_conflict_policy', 'type': 'uint8', 'offset': 90, 'optional': True, 'bit': 5, 'enum': 'MergeConflictPolicy'}]},
    "CmdWordInsertOmml": {'c_type': 'openxml_cmd_word_insert_omml_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'anchor_locator', 'wire': 'anchor_locator', 'type': 'str', 'offset': 24, 'required': True}, {'name': 'tree', 'wire': 'tree', 'type': 'ptr<OmmlTree>', 'offset': 40, 'required': True}, {'name': 'insert_position', 'wire': 'insert_position', 'type': 'uint32', 'offset': 48, 'required': True, 'enum': 'InsertPos'}, {'name': 'char_offset_utf8', 'wire': 'char_offset_utf8', 'type': 'uint32', 'offset': 52, 'optional': True, 'bit': 0}]},
    "SheetMatrixWriteReq": {'c_type': 'openxml_sheet_matrix_write_req_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 4, 'bitmap_words': 2, 'abi_min_size': 80, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet_locator', 'type': 'str', 'offset': 24, 'required': True}, {'name': 'cells', 'wire': 'cells', 'type': 'slice<CellValue>', 'offset': 40, 'required': True}, {'name': 'start_row0', 'wire': 'start_row0', 'type': 'uint32', 'offset': 56, 'required': True}, {'name': 'start_col0', 'wire': 'start_col0', 'type': 'uint32', 'offset': 60, 'required': True}, {'name': 'row_count', 'wire': 'row_count', 'type': 'uint32', 'offset': 64, 'required': True}, {'name': 'col_count', 'wire': 'col_count', 'type': 'uint32', 'offset': 68, 'required': True}, {'name': 'exec_mode', 'wire': 'exec_mode', 'type': 'uint8', 'offset': 72, 'required': True, 'enum': 'MatrixExecMode'}, {'name': 'calc_trigger', 'wire': 'calc_trigger', 'type': 'uint8', 'offset': 73, 'optional': True, 'bit': 0, 'enum': 'CalcTrigger'}, {'name': 'preserve_existing_style', 'wire': 'preserve_existing_style', 'type': 'tribool', 'offset': 74, 'optional': True, 'bit': 1}, {'name': 'clear_spill_blockers', 'wire': 'clear_spill_blockers', 'type': 'tribool', 'offset': 75, 'optional': True, 'bit': 2}]},
    "CmdWordInspectStyle": {'c_type': 'openxml_cmd_word_inspect_style_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 48, 'align': 8, 'tail': 6, 'bitmap_words': 2, 'abi_min_size': 48, 'fields': [{'name': 'target_locator', 'wire': 'target_locator', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'include_chain', 'wire': 'include_chain', 'type': 'tribool', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'resolve_theme_rgba', 'wire': 'resolve_theme_rgba', 'type': 'tribool', 'offset': 41, 'optional': True, 'bit': 1}]},
    "CmdPackageGetCoreProperties": {'c_type': 'openxml_cmd_package_get_core_properties_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 24, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 24, 'fields': []},
    "CmdPackageSetCoreProperties": {'c_type': 'openxml_cmd_package_set_core_properties_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 136, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 136, 'fields': [{'name': 'title', 'wire': 'title', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'subject', 'wire': 'subject', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'creator', 'wire': 'creator', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'keywords', 'wire': 'keywords', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 3}, {'name': 'description', 'wire': 'description', 'type': 'str', 'offset': 88, 'optional': True, 'bit': 4}, {'name': 'category', 'wire': 'category', 'type': 'str', 'offset': 104, 'optional': True, 'bit': 5}, {'name': 'revision', 'wire': 'revision', 'type': 'str', 'offset': 120, 'optional': True, 'bit': 6}]},
    "CmdPackageRemovePersonalInfo": {'c_type': 'openxml_cmd_package_remove_personal_info_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 40, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 40, 'fields': [{'name': 'anonymized_author', 'wire': 'anonymized_author', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}]},
    "CmdPackageRemoveComments": {'c_type': 'openxml_cmd_package_remove_comments_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 24, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 24, 'fields': []},
    "CmdPackageCopyPackage": {'c_type': 'openxml_cmd_package_copy_package_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 48, 'align': 8, 'tail': 6, 'bitmap_words': 2, 'abi_min_size': 48, 'fields': [{'name': 'path', 'wire': 'path', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0, 'nonempty': True}, {'name': 'overwrite', 'wire': 'overwrite', 'type': 'tribool', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'output_memory', 'wire': 'output_base64', 'type': 'tribool', 'offset': 41, 'optional': True, 'bit': 2}], 'any_of': ['path', 'output_memory']},
    "CmdPackageValidate": {'c_type': 'openxml_cmd_package_validate_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 48, 'align': 8, 'tail': 3, 'bitmap_words': 2, 'abi_min_size': 48, 'fields': [{'name': 'scope', 'wire': 'scope', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'max_errors', 'wire': 'max_errors', 'type': 'uint32', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'fail_on_error', 'wire': 'fail_on_error', 'type': 'tribool', 'offset': 44, 'optional': True, 'bit': 2}]},
    "CmdPackageScanPlaceholders": {'c_type': 'openxml_cmd_package_scan_placeholders_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'open_delimiter', 'wire': 'open_delimiter', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0, 'nonempty': True}, {'name': 'close_delimiter', 'wire': 'close_delimiter', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1, 'nonempty': True}]},
    "CmdPackageListParts": {'c_type': 'openxml_cmd_package_list_parts_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'prefix', 'wire': 'prefix', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'content_type_contains', 'wire': 'content_type_contains', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}]},
    "CmdPackageReadPartXml": {'c_type': 'openxml_cmd_package_read_part_xml_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 48, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 48, 'fields': [{'name': 'part_uri', 'wire': 'part_uri', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'max_bytes', 'wire': 'max_bytes', 'type': 'uint64', 'offset': 40, 'optional': True, 'bit': 0}]},
    "CmdPackageWritePartXml": {'c_type': 'openxml_cmd_package_write_part_xml_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 6, 'bitmap_words': 2, 'abi_min_size': 80, 'fields': [{'name': 'part_uri', 'wire': 'part_uri', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'xml', 'wire': 'xml', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'expected_sha256', 'wire': 'expected_sha256', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 0}, {'name': 'allow_opc_metadata', 'wire': 'allow_opc_metadata', 'type': 'tribool', 'offset': 72, 'optional': True, 'bit': 1}, {'name': 'validate', 'wire': 'validate', 'type': 'tribool', 'offset': 73, 'optional': True, 'bit': 2}]},
    "CmdPackageAddImageResource": {'c_type': 'openxml_cmd_package_add_image_resource_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 88, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 88, 'fields': [{'name': 'data', 'wire': 'data_base64', 'type': 'slice<uint8>', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'path', 'wire': 'path', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1, 'nonempty': True}, {'name': 'mime_type', 'wire': 'mime_type', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 3}], 'one_of': ['data', 'path']},
    "CmdWordAddParagraph": {'c_type': 'openxml_cmd_word_add_paragraph_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 128, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 128, 'fields': [{'name': 'anchor', 'wire': 'anchor', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'position', 'wire': 'position', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'runs', 'wire': 'runs', 'type': 'ptr<ValueTree>', 'offset': 72, 'optional': True, 'bit': 3, 'root': 'ARRAY'}, {'name': 'style', 'wire': 'style', 'type': 'str', 'offset': 80, 'optional': True, 'bit': 4}, {'name': 'paragraph_format', 'wire': 'paragraph_format', 'type': 'ptr<ValueTree>', 'offset': 96, 'optional': True, 'bit': 5, 'root': 'OBJECT'}, {'name': 'author', 'wire': 'author', 'type': 'str', 'offset': 104, 'optional': True, 'bit': 6}, {'name': 'track_revisions', 'wire': 'track_revisions', 'type': 'tribool', 'offset': 120, 'optional': True, 'bit': 7}]},
    "CmdWordAddHeading": {'c_type': 'openxml_cmd_word_add_heading_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 88, 'align': 8, 'tail': 4, 'bitmap_words': 2, 'abi_min_size': 88, 'fields': [{'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'runs', 'wire': 'runs', 'type': 'ptr<ValueTree>', 'offset': 40, 'optional': True, 'bit': 1, 'root': 'ARRAY'}, {'name': 'anchor', 'wire': 'anchor', 'type': 'str', 'offset': 48, 'optional': True, 'bit': 2}, {'name': 'position', 'wire': 'position', 'type': 'str', 'offset': 64, 'optional': True, 'bit': 3}, {'name': 'level', 'wire': 'level', 'type': 'uint32', 'offset': 80, 'required': True, 'bit': 4}]},
    "CmdWordSetText": {'c_type': 'openxml_cmd_word_set_text_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 120, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 120, 'fields': [{'name': 'block_id', 'wire': 'block_id', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'expected_content_hash', 'wire': 'expected_content_hash', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'runs', 'wire': 'runs', 'type': 'ptr<ValueTree>', 'offset': 72, 'optional': True, 'bit': 2, 'root': 'ARRAY'}, {'name': 'prepend_runs', 'wire': 'prepend_runs', 'type': 'ptr<ValueTree>', 'offset': 80, 'optional': True, 'bit': 3, 'root': 'ARRAY'}, {'name': 'append_runs', 'wire': 'append_runs', 'type': 'ptr<ValueTree>', 'offset': 88, 'optional': True, 'bit': 4, 'root': 'ARRAY'}, {'name': 'author', 'wire': 'author', 'type': 'str', 'offset': 96, 'optional': True, 'bit': 5}, {'name': 'track_revisions', 'wire': 'track_revisions', 'type': 'tribool', 'offset': 112, 'optional': True, 'bit': 6}]},
    "CmdWordReplaceText": {'c_type': 'openxml_cmd_word_replace_text_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 128, 'align': 8, 'tail': 5, 'bitmap_words': 2, 'abi_min_size': 128, 'fields': [{'name': 'text_occurrence', 'wire': 'text_occurrence', 'type': 'ptr<ValueTree>', 'offset': 24, 'optional': True, 'bit': 0, 'root': 'OBJECT'}, {'name': 'block_id', 'wire': 'block_id', 'type': 'str', 'offset': 32, 'optional': True, 'bit': 1}, {'name': 'expected_content_hash', 'wire': 'expected_content_hash', 'type': 'str', 'offset': 48, 'optional': True, 'bit': 2}, {'name': 'old', 'wire': 'old', 'type': 'str', 'offset': 64, 'optional': True, 'bit': 3, 'nonempty': True}, {'name': 'replacement', 'wire': 'new', 'type': 'str', 'offset': 80, 'required': True}, {'name': 'author', 'wire': 'author', 'type': 'str', 'offset': 96, 'optional': True, 'bit': 4}, {'name': 'expected_count', 'wire': 'expected_count', 'type': 'uint32', 'offset': 112, 'optional': True, 'bit': 5}, {'name': 'max_replacements', 'wire': 'max_replacements', 'type': 'uint32', 'offset': 116, 'optional': True, 'bit': 6}, {'name': 'match_case', 'wire': 'match_case', 'type': 'tribool', 'offset': 120, 'optional': True, 'bit': 7}, {'name': 'interpret_escapes', 'wire': 'interpret_escapes', 'type': 'tribool', 'offset': 121, 'optional': True, 'bit': 8}, {'name': 'track_revisions', 'wire': 'track_revisions', 'type': 'tribool', 'offset': 122, 'optional': True, 'bit': 9}], 'any_of': ['old', 'text_occurrence']},
    "CmdWordFormatTextRange": {'c_type': 'openxml_cmd_word_format_text_range_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 232, 'align': 8, 'tail': 5, 'bitmap_words': 3, 'abi_min_size': 232, 'fields': [{'name': 'text_occurrence', 'wire': 'text_occurrence', 'type': 'ptr<ValueTree>', 'offset': 32, 'optional': True, 'bit': 0, 'root': 'OBJECT'}, {'name': 'block_id', 'wire': 'block_id', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'expected_content_hash', 'wire': 'expected_content_hash', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'format', 'wire': 'format', 'type': 'ptr<ValueTree>', 'offset': 72, 'required': True, 'root': 'OBJECT'}, {'name': 'paragraph_format', 'wire': 'paragraph_format', 'type': 'ptr<ValueTree>', 'offset': 80, 'optional': True, 'bit': 3, 'root': 'OBJECT'}, {'name': 'underline', 'wire': 'underline', 'type': 'str', 'offset': 88, 'optional': True, 'bit': 4}, {'name': 'font', 'wire': 'font', 'type': 'str', 'offset': 104, 'optional': True, 'bit': 5}, {'name': 'east_asia_font', 'wire': 'east_asia_font', 'type': 'str', 'offset': 120, 'optional': True, 'bit': 6}, {'name': 'complex_script_font', 'wire': 'complex_script_font', 'type': 'str', 'offset': 136, 'optional': True, 'bit': 7}, {'name': 'highlight', 'wire': 'highlight', 'type': 'str', 'offset': 152, 'optional': True, 'bit': 8}, {'name': 'vertical_alignment', 'wire': 'vertical_alignment', 'type': 'str', 'offset': 168, 'optional': True, 'bit': 9}, {'name': 'borders', 'wire': 'borders', 'type': 'str', 'offset': 184, 'optional': True, 'bit': 10}, {'name': 'color_rgba8', 'wire': 'color', 'type': 'uint32', 'offset': 200, 'optional': True, 'bit': 11}, {'name': 'size_pt100', 'wire': 'size_pt', 'type': 'int32', 'offset': 204, 'optional': True, 'bit': 12, 'wire_scale': 100}, {'name': 'character_spacing_pt100', 'wire': 'character_spacing_pt', 'type': 'int32', 'offset': 208, 'optional': True, 'bit': 13, 'wire_scale': 100}, {'name': 'num_id', 'wire': 'num_id', 'type': 'uint32', 'offset': 212, 'optional': True, 'bit': 14}, {'name': 'ilvl', 'wire': 'ilvl', 'type': 'uint32', 'offset': 216, 'optional': True, 'bit': 15}, {'name': 'match_case', 'wire': 'match_case', 'type': 'tribool', 'offset': 220, 'optional': True, 'bit': 16}, {'name': 'bold', 'wire': 'bold', 'type': 'tribool', 'offset': 221, 'optional': True, 'bit': 17}, {'name': 'italic', 'wire': 'italic', 'type': 'tribool', 'offset': 222, 'optional': True, 'bit': 18}, {'name': 'strike', 'wire': 'strike', 'type': 'tribool', 'offset': 223, 'optional': True, 'bit': 19}, {'name': 'hidden', 'wire': 'hidden', 'type': 'tribool', 'offset': 224, 'optional': True, 'bit': 20}, {'name': 'page_break_before', 'wire': 'page_break_before', 'type': 'tribool', 'offset': 225, 'optional': True, 'bit': 21}, {'name': 'suppress_numbering', 'wire': 'suppress_numbering', 'type': 'tribool', 'offset': 226, 'optional': True, 'bit': 22}]},
    "CmdWordApplyStyle": {'c_type': 'openxml_cmd_word_apply_style_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 80, 'fields': [{'name': 'block_id', 'wire': 'block_id', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'block_ids', 'wire': 'block_ids', 'type': 'slice<str>', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'style', 'wire': 'style', 'type': 'str', 'offset': 56, 'required': True, 'nonempty': True}, {'name': 'clear_direct_formatting', 'wire': 'clear_direct_formatting', 'type': 'tribool', 'offset': 72, 'optional': True, 'bit': 2}], 'any_of': ['block_id', 'block_ids']},
    "CmdWordAddList": {'c_type': 'openxml_cmd_word_add_list_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 104, 'align': 8, 'tail': 4, 'bitmap_words': 2, 'abi_min_size': 104, 'fields': [{'name': 'kind', 'wire': 'kind', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'items', 'wire': 'items', 'type': 'ptr<ValueTree>', 'offset': 40, 'required': True, 'root': 'ARRAY'}, {'name': 'number_format', 'wire': 'number_format', 'type': 'str', 'offset': 48, 'optional': True, 'bit': 1}, {'name': 'anchor', 'wire': 'anchor', 'type': 'str', 'offset': 64, 'optional': True, 'bit': 2}, {'name': 'position', 'wire': 'position', 'type': 'str', 'offset': 80, 'optional': True, 'bit': 3}, {'name': 'start', 'wire': 'start', 'type': 'uint32', 'offset': 96, 'optional': True, 'bit': 4}]},
    "CmdWordAddMarkdown": {'c_type': 'openxml_cmd_word_add_markdown_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 80, 'fields': [{'name': 'markdown', 'wire': 'markdown', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'style_map', 'wire': 'style_map', 'type': 'ptr<ValueTree>', 'offset': 40, 'optional': True, 'bit': 0, 'root': 'OBJECT'}, {'name': 'anchor', 'wire': 'anchor', 'type': 'str', 'offset': 48, 'optional': True, 'bit': 1}, {'name': 'position', 'wire': 'position', 'type': 'str', 'offset': 64, 'optional': True, 'bit': 2}]},
    "CmdWordInspectText": {'c_type': 'openxml_cmd_word_inspect_text_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 72, 'align': 8, 'tail': 6, 'bitmap_words': 2, 'abi_min_size': 72, 'fields': [{'name': 'block_id', 'wire': 'block_id', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'story', 'wire': 'story', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'offset', 'wire': 'offset', 'type': 'uint32', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'limit', 'wire': 'limit', 'type': 'uint32', 'offset': 60, 'optional': True, 'bit': 3}, {'name': 'action', 'wire': 'action', 'type': 'uint8', 'offset': 64, 'optional': True, 'bit': 4, 'enum': 'WordActionInspectText', 'wire_lower': True}, {'name': 'include_inline_tokens', 'wire': 'include_inline_tokens', 'type': 'tribool', 'offset': 65, 'optional': True, 'bit': 5}]},
    "CmdWordManageHyperlinks": {'c_type': 'openxml_cmd_word_manage_hyperlinks_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 112, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 112, 'fields': [{'name': 'block_id', 'wire': 'block_id', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'url', 'wire': 'url', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'anchor', 'wire': 'anchor', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 3}, {'name': 'new_anchor', 'wire': 'new_anchor', 'type': 'str', 'offset': 88, 'optional': True, 'bit': 5, 'nonempty': True}, {'name': 'action', 'wire': 'action', 'type': 'uint8', 'offset': 104, 'optional': True, 'bit': 4, 'enum': 'WordActionManageHyperlinks', 'wire_lower': True}]},
    "CmdWordDeleteBlock": {'c_type': 'openxml_cmd_word_delete_block_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 88, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 88, 'fields': [{'name': 'block_id', 'wire': 'block_id', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'block_ids', 'wire': 'block_ids', 'type': 'slice<str>', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'range', 'wire': 'range', 'type': 'ptr<ValueTree>', 'offset': 56, 'optional': True, 'bit': 2, 'root': 'OBJECT'}, {'name': 'author', 'wire': 'author', 'type': 'str', 'offset': 64, 'optional': True, 'bit': 3}, {'name': 'track_revisions', 'wire': 'track_revisions', 'type': 'tribool', 'offset': 80, 'optional': True, 'bit': 4}], 'any_of': ['block_id', 'block_ids', 'range']},
    "CmdWordMoveBlock": {'c_type': 'openxml_cmd_word_move_block_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 72, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 72, 'fields': [{'name': 'block_id', 'wire': 'block_id', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'anchor', 'wire': 'anchor', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'position', 'wire': 'position', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 0}]},
    "CmdWordSplitParagraph": {'c_type': 'openxml_cmd_word_split_paragraph_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 112, 'align': 8, 'tail': 4, 'bitmap_words': 2, 'abi_min_size': 112, 'fields': [{'name': 'block_id', 'wire': 'block_id', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'bookmark_split_policy', 'wire': 'bookmark_split_policy', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'second_style', 'wire': 'second_style', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'second_paragraph_format', 'wire': 'second_paragraph_format', 'type': 'ptr<ValueTree>', 'offset': 72, 'optional': True, 'bit': 2, 'root': 'OBJECT'}, {'name': 'second_prepend_runs', 'wire': 'second_prepend_runs', 'type': 'ptr<ValueTree>', 'offset': 80, 'optional': True, 'bit': 3, 'root': 'ARRAY'}, {'name': 'expected_content_hash', 'wire': 'expected_content_hash', 'type': 'str', 'offset': 88, 'optional': True, 'bit': 4}, {'name': 'break_index', 'wire': 'break_index', 'type': 'uint32', 'offset': 104, 'optional': True, 'bit': 5}]},
    "CmdWordListBookmarks": {'c_type': 'openxml_cmd_word_list_bookmarks_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 40, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 40, 'fields': [{'name': 'scope', 'wire': 'scope', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}]},
    "CmdWordReplaceBookmarkText": {'c_type': 'openxml_cmd_word_replace_bookmark_text_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 80, 'fields': [{'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 40, 'required': True}, {'name': 'match_case', 'wire': 'match_case', 'type': 'tribool', 'offset': 56, 'optional': True, 'bit': 0}, {'name': 'preserve_first_run_formatting', 'wire': 'preserve_first_run_formatting', 'type': 'tribool', 'offset': 57, 'optional': True, 'bit': 1}, {'name': 'allow_internal_bookmarks', 'wire': 'allow_internal_bookmarks', 'type': 'tribool', 'offset': 58, 'optional': True, 'bit': 2}, {'name': 'allow_inside_field', 'wire': 'allow_inside_field', 'type': 'tribool', 'offset': 59, 'optional': True, 'bit': 3}, {'name': 'allow_column_range', 'wire': 'allow_column_range', 'type': 'tribool', 'offset': 60, 'optional': True, 'bit': 4}, {'name': 'allow_duplicate_name', 'wire': 'allow_duplicate_name', 'type': 'tribool', 'offset': 61, 'optional': True, 'bit': 5}, {'name': 'keep_text', 'wire': 'keep_text', 'type': 'tribool', 'offset': 62, 'optional': True, 'bit': 7}, {'name': 'update_references', 'wire': 'update_references', 'type': 'tribool', 'offset': 63, 'optional': True, 'bit': 8}, {'name': 'new_name', 'wire': 'new_name', 'type': 'str', 'offset': 64, 'optional': True, 'bit': 6, 'nonempty': True}]},
    "CmdWordSetCustomProperty": {'c_type': 'openxml_cmd_word_set_custom_property_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'value', 'wire': 'value', 'type': 'ptr<ValueTree>', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'action', 'wire': 'action', 'type': 'uint8', 'offset': 48, 'optional': True, 'bit': 1, 'enum': 'WordActionSetCustomProperty', 'wire_lower': True}]},
    "CmdWordMergeDocuments": {'c_type': 'openxml_cmd_word_merge_documents_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 96, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 96, 'fields': [{'name': 'source_data', 'wire': 'source_base64', 'type': 'slice<uint8>', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'source_path', 'wire': 'source_path', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1, 'nonempty': True}, {'name': 'anchor', 'wire': 'anchor', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'position', 'wire': 'position', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 3}, {'name': 'insert_page_break', 'wire': 'insert_page_break', 'type': 'tribool', 'offset': 88, 'optional': True, 'bit': 4}], 'one_of': ['source_data', 'source_path']},
    "CmdWordSetHeaderFooter": {'c_type': 'openxml_cmd_word_set_header_footer_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 2, 'bitmap_words': 2, 'abi_min_size': 64, 'fields': [{'name': 'kind', 'wire': 'kind', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'header', 'wire': 'header', 'type': 'ptr<ValueTree>', 'offset': 40, 'optional': True, 'bit': 1, 'nonempty': True, 'root': 'OBJECT'}, {'name': 'footer', 'wire': 'footer', 'type': 'ptr<ValueTree>', 'offset': 48, 'optional': True, 'bit': 2, 'nonempty': True, 'root': 'OBJECT'}, {'name': 'section_index', 'wire': 'section_index', 'type': 'uint32', 'offset': 56, 'optional': True, 'bit': 3}, {'name': 'different_first_page', 'wire': 'different_first_page', 'type': 'tribool', 'offset': 60, 'optional': True, 'bit': 4}, {'name': 'clear_existing', 'wire': 'clear_existing', 'type': 'tribool', 'offset': 61, 'optional': True, 'bit': 5}], 'any_of': ['different_first_page', 'header', 'footer']},
    "CmdWordConfigureSection": {'c_type': 'openxml_cmd_word_configure_section_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 112, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 112, 'fields': [{'name': 'break_type', 'wire': 'break_type', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'page_size', 'wire': 'page_size', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'orientation', 'wire': 'orientation', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'margins', 'wire': 'margins', 'type': 'ptr<ValueTree>', 'offset': 72, 'optional': True, 'bit': 3, 'root': 'OBJECT'}, {'name': 'page_borders', 'wire': 'page_borders', 'type': 'ptr<ValueTree>', 'offset': 80, 'optional': True, 'bit': 4, 'root': 'OBJECT'}, {'name': 'width_pt100', 'wire': 'width_pt', 'type': 'int32', 'offset': 88, 'optional': True, 'bit': 5, 'wire_scale': 100}, {'name': 'height_pt100', 'wire': 'height_pt', 'type': 'int32', 'offset': 92, 'optional': True, 'bit': 6, 'wire_scale': 100}, {'name': 'columns', 'wire': 'columns', 'type': 'uint32', 'offset': 96, 'optional': True, 'bit': 7}, {'name': 'page_number_start', 'wire': 'page_number_start', 'type': 'uint32', 'offset': 100, 'optional': True, 'bit': 8}, {'name': 'action', 'wire': 'action', 'type': 'uint8', 'offset': 104, 'optional': True, 'bit': 9, 'enum': 'WordActionConfigureSection', 'wire_lower': True}]},
    "CmdWordAddPageBreak": {'c_type': 'openxml_cmd_word_add_page_break_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 72, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 72, 'fields': [{'name': 'kind', 'wire': 'kind', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'anchor', 'wire': 'anchor', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'position', 'wire': 'position', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2}]},
    "CmdWordAddWatermark": {'c_type': 'openxml_cmd_word_add_watermark_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 112, 'align': 8, 'tail': 6, 'bitmap_words': 2, 'abi_min_size': 112, 'fields': [{'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'font', 'wire': 'font', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'source_resource', 'wire': 'source', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'title', 'wire': 'title', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 3}, {'name': 'color_rgba8', 'wire': 'color', 'type': 'uint32', 'offset': 88, 'optional': True, 'bit': 4}, {'name': 'opacity_pct100k', 'wire': 'opacity', 'type': 'int32', 'offset': 92, 'optional': True, 'bit': 5, 'range': [0, 100000], 'wire_scale': 100000}, {'name': 'width_pt100', 'wire': 'width_pt', 'type': 'int32', 'offset': 96, 'optional': True, 'bit': 6, 'wire_scale': 100}, {'name': 'height_pt100', 'wire': 'height_pt', 'type': 'int32', 'offset': 100, 'optional': True, 'bit': 7, 'wire_scale': 100}, {'name': 'diagonal', 'wire': 'diagonal', 'type': 'tribool', 'offset': 104, 'optional': True, 'bit': 8}, {'name': 'washout', 'wire': 'washout', 'type': 'tribool', 'offset': 105, 'optional': True, 'bit': 9}], 'one_of': ['text', 'source_resource']},
    "CmdWordInspectLayout": {'c_type': 'openxml_cmd_word_inspect_layout_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 32, 'align': 8, 'tail': 2, 'bitmap_words': 2, 'abi_min_size': 32, 'fields': [{'name': 'section', 'wire': 'section', 'type': 'uint32', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'include_headers_footers', 'wire': 'include_headers_footers', 'type': 'tribool', 'offset': 28, 'optional': True, 'bit': 1}, {'name': 'include_theme', 'wire': 'include_theme', 'type': 'tribool', 'offset': 29, 'optional': True, 'bit': 2}]},
    "CmdWordDefineStyle": {'c_type': 'openxml_cmd_word_define_style_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 320, 'align': 8, 'tail': 5, 'bitmap_words': 3, 'abi_min_size': 320, 'fields': [{'name': 'kind', 'wire': 'kind', 'type': 'str', 'offset': 32, 'optional': True, 'bit': 0}, {'name': 'style_id', 'wire': 'style_id', 'type': 'str', 'offset': 48, 'required': True, 'nonempty': True}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 64, 'optional': True, 'bit': 1}, {'name': 'based_on', 'wire': 'based_on', 'type': 'str', 'offset': 80, 'optional': True, 'bit': 2}, {'name': 'next_style', 'wire': 'next_style', 'type': 'str', 'offset': 96, 'optional': True, 'bit': 3}, {'name': 'font', 'wire': 'font', 'type': 'str', 'offset': 112, 'optional': True, 'bit': 4}, {'name': 'east_asia_font', 'wire': 'east_asia_font', 'type': 'str', 'offset': 128, 'optional': True, 'bit': 5}, {'name': 'complex_script_font', 'wire': 'complex_script_font', 'type': 'str', 'offset': 144, 'optional': True, 'bit': 6}, {'name': 'alignment', 'wire': 'alignment', 'type': 'str', 'offset': 160, 'optional': True, 'bit': 7}, {'name': 'line_spacing', 'wire': 'line_spacing', 'type': 'f64', 'offset': 176, 'optional': True, 'bit': 8}, {'name': 'line_spacing_rule', 'wire': 'line_spacing_rule', 'type': 'str', 'offset': 184, 'optional': True, 'bit': 9}, {'name': 'tab_stops', 'wire': 'tab_stops', 'type': 'ptr<ValueTree>', 'offset': 200, 'optional': True, 'bit': 10, 'root': 'ARRAY'}, {'name': 'paragraph_format', 'wire': 'paragraph_format', 'type': 'ptr<ValueTree>', 'offset': 208, 'optional': True, 'bit': 11, 'root': 'OBJECT'}, {'name': 'borders', 'wire': 'borders', 'type': 'str', 'offset': 216, 'optional': True, 'bit': 12}, {'name': 'fill', 'wire': 'fill', 'type': 'str', 'offset': 232, 'optional': True, 'bit': 13}, {'name': 'vertical_alignment', 'wire': 'vertical_alignment', 'type': 'str', 'offset': 248, 'optional': True, 'bit': 14}, {'name': 'size_pt100', 'wire': 'size_pt', 'type': 'int32', 'offset': 264, 'optional': True, 'bit': 15, 'wire_scale': 100}, {'name': 'color_rgba8', 'wire': 'color', 'type': 'uint32', 'offset': 268, 'optional': True, 'bit': 16}, {'name': 'character_spacing_pt100', 'wire': 'character_spacing_pt', 'type': 'int32', 'offset': 272, 'optional': True, 'bit': 17, 'wire_scale': 100}, {'name': 'space_before_pt100', 'wire': 'space_before_pt', 'type': 'int32', 'offset': 276, 'optional': True, 'bit': 18, 'wire_scale': 100}, {'name': 'space_after_pt100', 'wire': 'space_after_pt', 'type': 'int32', 'offset': 280, 'optional': True, 'bit': 19, 'wire_scale': 100}, {'name': 'indent_left_pt100', 'wire': 'indent_left_pt', 'type': 'int32', 'offset': 284, 'optional': True, 'bit': 20, 'wire_scale': 100}, {'name': 'indent_right_pt100', 'wire': 'indent_right_pt', 'type': 'int32', 'offset': 288, 'optional': True, 'bit': 21, 'wire_scale': 100}, {'name': 'first_line_pt100', 'wire': 'first_line_pt', 'type': 'int32', 'offset': 292, 'optional': True, 'bit': 22, 'wire_scale': 100}, {'name': 'hanging_pt100', 'wire': 'hanging_pt', 'type': 'int32', 'offset': 296, 'optional': True, 'bit': 23, 'wire_scale': 100}, {'name': 'num_id', 'wire': 'num_id', 'type': 'uint32', 'offset': 300, 'optional': True, 'bit': 24}, {'name': 'ilvl', 'wire': 'ilvl', 'type': 'uint32', 'offset': 304, 'optional': True, 'bit': 25}, {'name': 'bold', 'wire': 'bold', 'type': 'tribool', 'offset': 308, 'optional': True, 'bit': 26}, {'name': 'italic', 'wire': 'italic', 'type': 'tribool', 'offset': 309, 'optional': True, 'bit': 27}, {'name': 'keep_next', 'wire': 'keep_next', 'type': 'tribool', 'offset': 310, 'optional': True, 'bit': 28}, {'name': 'keep_lines', 'wire': 'keep_lines', 'type': 'tribool', 'offset': 311, 'optional': True, 'bit': 29}, {'name': 'widow_control', 'wire': 'widow_control', 'type': 'tribool', 'offset': 312, 'optional': True, 'bit': 30}, {'name': 'page_break_before', 'wire': 'page_break_before', 'type': 'tribool', 'offset': 313, 'optional': True, 'bit': 31}, {'name': 'suppress_numbering', 'wire': 'suppress_numbering', 'type': 'tribool', 'offset': 314, 'optional': True, 'bit': 32}]},
    "CmdWordInspectNumbering": {'c_type': 'openxml_cmd_word_inspect_numbering_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 6, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'block_id', 'wire': 'block_id', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'offset', 'wire': 'offset', 'type': 'uint32', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'limit', 'wire': 'limit', 'type': 'uint32', 'offset': 44, 'optional': True, 'bit': 2}, {'name': 'include_definitions', 'wire': 'include_definitions', 'type': 'tribool', 'offset': 48, 'optional': True, 'bit': 3}, {'name': 'include_paragraphs', 'wire': 'include_paragraphs', 'type': 'tribool', 'offset': 49, 'optional': True, 'bit': 4}]},
    "CmdWordSetParagraphNumbering": {'c_type': 'openxml_cmd_word_set_paragraph_numbering_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 88, 'align': 8, 'tail': 3, 'bitmap_words': 2, 'abi_min_size': 88, 'fields': [{'name': 'block_id', 'wire': 'block_id', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'block_ids', 'wire': 'block_ids', 'type': 'slice<str>', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'expected_content_hash', 'wire': 'expected_content_hash', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'num_id', 'wire': 'num_id', 'type': 'uint32', 'offset': 72, 'optional': True, 'bit': 3}, {'name': 'ilvl', 'wire': 'ilvl', 'type': 'uint32', 'offset': 76, 'optional': True, 'bit': 4}, {'name': 'restart_at', 'wire': 'restart_at', 'type': 'uint32', 'offset': 80, 'optional': True, 'bit': 5}, {'name': 'suppress_numbering', 'wire': 'suppress_numbering', 'type': 'tribool', 'offset': 84, 'optional': True, 'bit': 6}], 'any_of': ['block_id', 'block_ids']},
    "CmdWordListFields": {'c_type': 'openxml_cmd_word_list_fields_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'block_id', 'wire': 'block_id', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'field_type', 'wire': 'field_type', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}]},
    "CmdWordMoveField": {'c_type': 'openxml_cmd_word_move_field_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 96, 'align': 8, 'tail': 4, 'bitmap_words': 2, 'abi_min_size': 96, 'fields': [{'name': 'field_id', 'wire': 'field_id', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'block_id', 'wire': 'block_id', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'position', 'wire': 'position', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'anchor_text', 'wire': 'anchor_text', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 2}, {'name': 'occurrence', 'wire': 'occurrence', 'type': 'uint32', 'offset': 88, 'optional': True, 'bit': 3}]},
    "CmdWordUpdateField": {'c_type': 'openxml_cmd_word_update_field_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 128, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 128, 'fields': [{'name': 'field_id', 'wire': 'field_id', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'target_bookmark', 'wire': 'target_bookmark', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'switches', 'wire': 'switches', 'type': 'slice<str>', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'instruction', 'wire': 'instruction', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 2}, {'name': 'cached_text', 'wire': 'cached_text', 'type': 'str', 'offset': 88, 'optional': True, 'bit': 3}, {'name': 'extract_trailing_text', 'wire': 'extract_trailing_text', 'type': 'str', 'offset': 104, 'optional': True, 'bit': 4}, {'name': 'evaluate', 'wire': 'evaluate', 'type': 'tribool', 'offset': 120, 'optional': True, 'bit': 5}]},
    "CmdWordValidateReferences": {'c_type': 'openxml_cmd_word_validate_references_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 32, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 32, 'fields': [{'name': 'check_stale_labels', 'wire': 'check_stale_labels', 'type': 'tribool', 'offset': 24, 'optional': True, 'bit': 0}]},
    "CmdWordAddToc": {'c_type': 'openxml_cmd_word_add_toc_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 136, 'align': 8, 'tail': 5, 'bitmap_words': 2, 'abi_min_size': 136, 'fields': [{'name': 'title_text', 'wire': 'title_text', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'title_style', 'wire': 'title_style', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'position', 'wire': 'position', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'anchor', 'wire': 'anchor', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 3}, {'name': 'before', 'wire': 'before', 'type': 'str', 'offset': 88, 'optional': True, 'bit': 4}, {'name': 'after', 'wire': 'after', 'type': 'str', 'offset': 104, 'optional': True, 'bit': 5}, {'name': 'min_level', 'wire': 'min_level', 'type': 'uint32', 'offset': 120, 'optional': True, 'bit': 6}, {'name': 'max_level', 'wire': 'max_level', 'type': 'uint32', 'offset': 124, 'optional': True, 'bit': 7}, {'name': 'hyperlinks', 'wire': 'hyperlinks', 'type': 'tribool', 'offset': 128, 'optional': True, 'bit': 8}, {'name': 'show_page_numbers', 'wire': 'show_page_numbers', 'type': 'tribool', 'offset': 129, 'optional': True, 'bit': 9}, {'name': 'update_fields_on_open', 'wire': 'update_fields_on_open', 'type': 'tribool', 'offset': 130, 'optional': True, 'bit': 10}]},
    "CmdWordAddFootnote": {'c_type': 'openxml_cmd_word_add_footnote_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 72, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 72, 'fields': [{'name': 'kind', 'wire': 'kind', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'body_text', 'wire': 'body_text', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 56, 'required': True}]},
    "CmdWordAddCaption": {'c_type': 'openxml_cmd_word_add_caption_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 96, 'align': 8, 'tail': 3, 'bitmap_words': 2, 'abi_min_size': 96, 'fields': [{'name': 'kind', 'wire': 'kind', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0, 'nonempty': True}, {'name': 'description', 'wire': 'description', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'cross_ref_target', 'wire': 'cross_ref_target', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2, 'nonempty': True}, {'name': 'cross_ref_prefix', 'wire': 'cross_ref_prefix', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 3}, {'name': 'chapter_number', 'wire': 'chapter_number', 'type': 'uint32', 'offset': 88, 'optional': True, 'bit': 4}, {'name': 'chapter_numbered', 'wire': 'chapter_numbered', 'type': 'tribool', 'offset': 92, 'optional': True, 'bit': 5}], 'any_of': ['cross_ref_target', 'kind']},
    "CmdWordInspectNotes": {'c_type': 'openxml_cmd_word_inspect_notes_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 48, 'align': 8, 'tail': 3, 'bitmap_words': 2, 'abi_min_size': 48, 'fields': [{'name': 'kind', 'wire': 'kind', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'note_id', 'wire': 'note_id', 'type': 'int32', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'include_separators', 'wire': 'include_separators', 'type': 'tribool', 'offset': 44, 'optional': True, 'bit': 2}]},
    "CmdWordManageNotes": {'c_type': 'openxml_cmd_word_manage_notes_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 96, 'align': 8, 'tail': 3, 'bitmap_words': 2, 'abi_min_size': 96, 'fields': [{'name': 'kind', 'wire': 'kind', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'body_text', 'wire': 'body_text', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'block_id', 'wire': 'block_id', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 3}, {'name': 'note_id', 'wire': 'note_id', 'type': 'int32', 'offset': 88, 'optional': True, 'bit': 4}, {'name': 'action', 'wire': 'action', 'type': 'uint8', 'offset': 92, 'required': True, 'bit': 5, 'enum': 'WordActionManageNotes', 'wire_lower': True}]},
    "CmdWordAddTable": {'c_type': 'openxml_cmd_word_add_table_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 200, 'align': 8, 'tail': 6, 'bitmap_words': 2, 'abi_min_size': 200, 'fields': [{'name': 'data', 'wire': 'data', 'type': 'ptr<ValueTree>', 'offset': 24, 'optional': True, 'bit': 0, 'root': 'ARRAY'}, {'name': 'style', 'wire': 'style', 'type': 'str', 'offset': 32, 'optional': True, 'bit': 1}, {'name': 'col_widths_emu', 'wire': 'col_widths_pt', 'type': 'slice<int64>', 'offset': 48, 'optional': True, 'bit': 2, 'wire_scale': 12700}, {'name': 'row_heights_emu', 'wire': 'row_heights_pt', 'type': 'slice<int64>', 'offset': 64, 'optional': True, 'bit': 3, 'wire_scale': 12700}, {'name': 'row_height_rule', 'wire': 'row_height_rule', 'type': 'str', 'offset': 80, 'optional': True, 'bit': 4}, {'name': 'alignment', 'wire': 'alignment', 'type': 'str', 'offset': 96, 'optional': True, 'bit': 5}, {'name': 'borders', 'wire': 'borders', 'type': 'str', 'offset': 112, 'optional': True, 'bit': 6}, {'name': 'vertical_alignment', 'wire': 'vertical_alignment', 'type': 'str', 'offset': 128, 'optional': True, 'bit': 7}, {'name': 'anchor', 'wire': 'anchor', 'type': 'str', 'offset': 144, 'optional': True, 'bit': 8}, {'name': 'position', 'wire': 'position', 'type': 'str', 'offset': 160, 'optional': True, 'bit': 9}, {'name': 'rows', 'wire': 'rows', 'type': 'uint32', 'offset': 176, 'optional': True, 'bit': 10}, {'name': 'columns', 'wire': 'columns', 'type': 'uint32', 'offset': 180, 'optional': True, 'bit': 11}, {'name': 'table_width_pt100', 'wire': 'table_width_pt', 'type': 'int32', 'offset': 184, 'optional': True, 'bit': 12, 'wire_scale': 100}, {'name': 'row_height_pt100', 'wire': 'row_height_pt', 'type': 'int32', 'offset': 188, 'optional': True, 'bit': 13, 'wire_scale': 100}, {'name': 'header_row', 'wire': 'header_row', 'type': 'tribool', 'offset': 192, 'optional': True, 'bit': 14}, {'name': 'repeat_header', 'wire': 'repeat_header', 'type': 'tribool', 'offset': 193, 'optional': True, 'bit': 15}]},
    "CmdWordInspectTable": {'c_type': 'openxml_cmd_word_inspect_table_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 40, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 40, 'fields': [{'name': 'table_id', 'wire': 'table_id', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}]},
    "CmdWordUpdateTableCells": {'c_type': 'openxml_cmd_word_update_table_cells_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 80, 'fields': [{'name': 'table_id', 'wire': 'table_id', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'cells', 'wire': 'cells', 'type': 'ptr<ValueTree>', 'offset': 40, 'required': True, 'root': 'ARRAY'}, {'name': 'row_heights_emu', 'wire': 'row_heights_pt', 'type': 'slice<int64>', 'offset': 48, 'optional': True, 'bit': 0, 'wire_scale': 12700}, {'name': 'row_height_rule', 'wire': 'row_height_rule', 'type': 'str', 'offset': 64, 'optional': True, 'bit': 1}]},
    "CmdWordInsertTableRows": {'c_type': 'openxml_cmd_word_insert_table_rows_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 4, 'bitmap_words': 2, 'abi_min_size': 80, 'fields': [{'name': 'table_id', 'wire': 'table_id', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'values', 'wire': 'values', 'type': 'ptr<ValueTree>', 'offset': 40, 'optional': True, 'bit': 0, 'root': 'ARRAY'}, {'name': 'row_height_rule', 'wire': 'row_height_rule', 'type': 'str', 'offset': 48, 'optional': True, 'bit': 1}, {'name': 'index_row0', 'wire': 'row', 'type': 'uint32', 'offset': 64, 'optional': True, 'bit': 2, 'range': [0, 1048575]}, {'name': 'count', 'wire': 'count', 'type': 'uint32', 'offset': 68, 'optional': True, 'bit': 3, 'range': [1, 1048576]}, {'name': 'row_height_pt100', 'wire': 'row_height_pt', 'type': 'int32', 'offset': 72, 'optional': True, 'bit': 4, 'wire_scale': 100}]},
    "CmdWordDeleteTableRows": {'c_type': 'openxml_cmd_word_delete_table_rows_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 4, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'table_id', 'wire': 'table_id', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'rows', 'wire': 'rows', 'type': 'ptr<ValueTree>', 'offset': 40, 'optional': True, 'bit': 0, 'root': 'ARRAY'}, {'name': 'index_row0', 'wire': 'row', 'type': 'uint32', 'offset': 48, 'optional': True, 'bit': 1, 'range': [0, 1048575]}]},
    "CmdWordDeleteTableColumns": {'c_type': 'openxml_cmd_word_delete_table_columns_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 48, 'align': 8, 'tail': 4, 'bitmap_words': 2, 'abi_min_size': 48, 'fields': [{'name': 'table_id', 'wire': 'table_id', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'index_col0', 'wire': 'column', 'type': 'uint32', 'offset': 40, 'required': True, 'bit': 0, 'range': [0, 16383]}]},
    "CmdWordMergeTableCells": {'c_type': 'openxml_cmd_word_merge_table_cells_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 6, 'bitmap_words': 2, 'abi_min_size': 64, 'fields': [{'name': 'table_id', 'wire': 'table_id', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'start_row0', 'wire': 'start_row', 'type': 'uint32', 'offset': 40, 'required': True, 'bit': 0, 'range': [0, 1048575]}, {'name': 'start_col0', 'wire': 'start_col', 'type': 'uint32', 'offset': 44, 'required': True, 'bit': 1, 'range': [0, 16383]}, {'name': 'end_row0', 'wire': 'end_row', 'type': 'uint32', 'offset': 48, 'required': True, 'bit': 2, 'range': [0, 1048575]}, {'name': 'end_col0', 'wire': 'end_col', 'type': 'uint32', 'offset': 52, 'required': True, 'bit': 3, 'range': [0, 16383]}, {'name': 'discard_content', 'wire': 'discard_content', 'type': 'tribool', 'offset': 56, 'optional': True, 'bit': 4}, {'name': 'allow_overwrite_existing_merge', 'wire': 'allow_overwrite_existing_merge', 'type': 'tribool', 'offset': 57, 'optional': True, 'bit': 5}]},
    "CmdWordSplitTableCell": {'c_type': 'openxml_cmd_word_split_table_cell_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 64, 'fields': [{'name': 'table_id', 'wire': 'table_id', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'index_row0', 'wire': 'row', 'type': 'uint32', 'offset': 40, 'required': True, 'bit': 0, 'range': [0, 1048575]}, {'name': 'index_col0', 'wire': 'col', 'type': 'uint32', 'offset': 44, 'required': True, 'bit': 1, 'range': [0, 16383]}, {'name': 'target_rows', 'wire': 'target_rows', 'type': 'uint32', 'offset': 48, 'optional': True, 'bit': 2, 'range': [1, 64]}, {'name': 'target_cols', 'wire': 'target_cols', 'type': 'uint32', 'offset': 52, 'optional': True, 'bit': 3, 'range': [1, 63]}, {'name': 'distribute_content', 'wire': 'distribute_content', 'type': 'tribool', 'offset': 56, 'optional': True, 'bit': 4}]},
    "CmdWordAddComment": {'c_type': 'openxml_cmd_word_add_comment_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 152, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 152, 'fields': [{'name': 'block_id', 'wire': 'block_id', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'quote', 'wire': 'quote', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'expected_content_hash', 'wire': 'expected_content_hash', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 72, 'required': True}, {'name': 'author', 'wire': 'author', 'type': 'str', 'offset': 88, 'optional': True, 'bit': 2}, {'name': 'initials', 'wire': 'initials', 'type': 'str', 'offset': 104, 'optional': True, 'bit': 3}, {'name': 'timestamp_utc', 'wire': 'timestamp_utc', 'type': 'str', 'offset': 120, 'optional': True, 'bit': 4}, {'name': 'start_offset', 'wire': 'start_offset', 'type': 'uint32', 'offset': 136, 'optional': True, 'bit': 5}, {'name': 'end_offset', 'wire': 'end_offset', 'type': 'uint32', 'offset': 140, 'optional': True, 'bit': 6}, {'name': 'allow_overlap', 'wire': 'allow_overlap', 'type': 'tribool', 'offset': 144, 'optional': True, 'bit': 7}]},
    "CmdWordManageComments": {'c_type': 'openxml_cmd_word_manage_comments_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 112, 'align': 8, 'tail': 6, 'bitmap_words': 2, 'abi_min_size': 112, 'fields': [{'name': 'comment_id', 'wire': 'comment_id', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'author', 'wire': 'author', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'initials', 'wire': 'initials', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 3}, {'name': 'timestamp_utc', 'wire': 'timestamp_utc', 'type': 'str', 'offset': 88, 'optional': True, 'bit': 4}, {'name': 'action', 'wire': 'action', 'type': 'uint8', 'offset': 104, 'required': True, 'bit': 5, 'enum': 'WordActionManageComments', 'wire_lower': True}, {'name': 'done', 'wire': 'done', 'type': 'tribool', 'offset': 105, 'optional': True, 'bit': 6}]},
    "CmdWordSetTrackRevisions": {'c_type': 'openxml_cmd_word_set_track_revisions_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 32, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 32, 'fields': [{'name': 'enabled', 'wire': 'enabled', 'type': 'tribool', 'offset': 24, 'required': True}]},
    "CmdWordManageRevisions": {'c_type': 'openxml_cmd_word_manage_revisions_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 64, 'fields': [{'name': 'revision_id', 'wire': 'revision_id', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'revision_ids', 'wire': 'revision_ids', 'type': 'slice<str>', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'action', 'wire': 'action', 'type': 'uint8', 'offset': 56, 'required': True, 'bit': 2, 'enum': 'WordActionManageRevisions', 'wire_lower': True}]},
    "CmdWordProtectDocument": {'c_type': 'openxml_cmd_word_protect_document_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 48, 'align': 8, 'tail': 6, 'bitmap_words': 2, 'abi_min_size': 48, 'fields': [{'name': 'kind', 'wire': 'kind', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'enforce', 'wire': 'enforce', 'type': 'tribool', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'allow_formatting', 'wire': 'allow_formatting', 'type': 'tribool', 'offset': 41, 'optional': True, 'bit': 2}]},
    "CmdWordFillContentControl": {'c_type': 'openxml_cmd_word_fill_content_control_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 72, 'align': 8, 'tail': 4, 'bitmap_words': 2, 'abi_min_size': 72, 'fields': [{'name': 'tag', 'wire': 'tag', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0, 'nonempty': True}, {'name': 'alias', 'wire': 'alias', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1, 'nonempty': True}, {'name': 'value', 'wire': 'value', 'type': 'ptr<ValueTree>', 'offset': 56, 'required': True}, {'name': 'expected_count', 'wire': 'expected_count', 'type': 'uint32', 'offset': 64, 'optional': True, 'bit': 2}], 'one_of': ['tag', 'alias']},
    "CmdWordAddContentControl": {'c_type': 'openxml_cmd_word_add_content_control_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 96, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 96, 'fields': [{'name': 'tag', 'wire': 'tag', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'alias', 'wire': 'alias', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0, 'nonempty': True}, {'name': 'kind', 'wire': 'kind', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 2}, {'name': 'items', 'wire': 'items', 'type': 'ptr<ValueTree>', 'offset': 88, 'optional': True, 'bit': 3, 'root': 'ARRAY'}]},
    "CmdWordFillTemplate": {'c_type': 'openxml_cmd_word_fill_template_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 4, 'bitmap_words': 2, 'abi_min_size': 80, 'fields': [{'name': 'data', 'wire': 'data', 'type': 'ptr<ValueTree>', 'offset': 24, 'optional': True, 'bit': 0, 'root': 'OBJECT'}, {'name': 'tables', 'wire': 'tables', 'type': 'ptr<ValueTree>', 'offset': 32, 'optional': True, 'bit': 1, 'root': 'OBJECT'}, {'name': 'open_delimiter', 'wire': 'open_delimiter', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 2}, {'name': 'close_delimiter', 'wire': 'close_delimiter', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 3}, {'name': 'expected_count', 'wire': 'expected_count', 'type': 'uint32', 'offset': 72, 'optional': True, 'bit': 4}], 'any_of': ['data', 'tables']},
    "CmdWordMailMerge": {'c_type': 'openxml_cmd_word_mail_merge_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 96, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 96, 'fields': [{'name': 'kind', 'wire': 'kind', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'data', 'wire': 'data', 'type': 'ptr<ValueTree>', 'offset': 40, 'required': True, 'root': 'ARRAY'}, {'name': 'regions', 'wire': 'regions', 'type': 'ptr<ValueTree>', 'offset': 48, 'optional': True, 'bit': 1, 'root': 'ARRAY'}, {'name': 'empty_region', 'wire': 'empty_region', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'unmatched_field', 'wire': 'unmatched_field', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 3}, {'name': 'max_records', 'wire': 'max_records', 'type': 'uint32', 'offset': 88, 'optional': True, 'bit': 4}, {'name': 'max_expanded_blocks', 'wire': 'max_expanded_blocks', 'type': 'uint32', 'offset': 92, 'optional': True, 'bit': 5}]},
    "CmdWordManageCustomXml": {'c_type': 'openxml_cmd_word_manage_custom_xml_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 64, 'fields': [{'name': 'xml', 'wire': 'xml', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0, 'nonempty': True}, {'name': 'data', 'wire': 'data_base64', 'type': 'slice<uint8>', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'action', 'wire': 'action', 'type': 'uint8', 'offset': 56, 'optional': True, 'bit': 2, 'enum': 'WordActionManageCustomXml', 'wire_lower': True}], 'any_of': ['xml', 'data', 'action']},
    "CmdWordAddImage": {'c_type': 'openxml_cmd_word_add_image_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 160, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 160, 'fields': [{'name': 'source_resource', 'wire': 'source', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'fallback_source_resource', 'wire': 'fallback_source', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'svg_source_resource', 'wire': 'svg_source', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'alt_text', 'wire': 'alt_text', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 2}, {'name': 'bounds', 'wire': 'bounds', 'type': 'ptr<Bounds>', 'offset': 88, 'optional': True, 'bit': 3}, {'name': 'wrap_mode', 'wire': 'wrap_mode', 'type': 'str', 'offset': 96, 'optional': True, 'bit': 4}, {'name': 'anchor', 'wire': 'anchor', 'type': 'str', 'offset': 112, 'optional': True, 'bit': 5}, {'name': 'position', 'wire': 'position', 'type': 'str', 'offset': 128, 'optional': True, 'bit': 6}, {'name': 'width_pt100', 'wire': 'width_pt', 'type': 'int32', 'offset': 144, 'optional': True, 'bit': 7, 'wire_scale': 100}, {'name': 'height_pt100', 'wire': 'height_pt', 'type': 'int32', 'offset': 148, 'optional': True, 'bit': 8, 'wire_scale': 100}, {'name': 'floating', 'wire': 'floating', 'type': 'tribool', 'offset': 152, 'optional': True, 'bit': 9}]},
    "CmdWordExtractImages": {'c_type': 'openxml_cmd_word_extract_images_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 48, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 48, 'fields': [{'name': 'image_id', 'wire': 'image_id', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'action', 'wire': 'action', 'type': 'uint8', 'offset': 40, 'optional': True, 'bit': 1, 'enum': 'WordActionExtractImages', 'wire_lower': True}]},
    "CmdWordAddDrawing": {'c_type': 'openxml_cmd_word_add_drawing_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 248, 'align': 8, 'tail': 6, 'bitmap_words': 2, 'abi_min_size': 248, 'fields': [{'name': 'kind', 'wire': 'kind', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'paragraphs', 'wire': 'paragraphs', 'type': 'ptr<ValueTree>', 'offset': 56, 'optional': True, 'bit': 2, 'root': 'ARRAY'}, {'name': 'runs', 'wire': 'runs', 'type': 'ptr<ValueTree>', 'offset': 64, 'optional': True, 'bit': 3, 'root': 'ARRAY'}, {'name': 'preset', 'wire': 'preset', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 4}, {'name': 'bounds', 'wire': 'bounds', 'type': 'ptr<Bounds>', 'offset': 88, 'optional': True, 'bit': 5}, {'name': 'fill', 'wire': 'fill', 'type': 'str', 'offset': 96, 'optional': True, 'bit': 6}, {'name': 'borders', 'wire': 'borders', 'type': 'str', 'offset': 112, 'optional': True, 'bit': 7}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 128, 'optional': True, 'bit': 8}, {'name': 'alt_text', 'wire': 'alt_text', 'type': 'str', 'offset': 144, 'optional': True, 'bit': 9}, {'name': 'insets', 'wire': 'insets_pt', 'type': 'ptr<ValueTree>', 'offset': 160, 'optional': True, 'bit': 10, 'root': 'OBJECT'}, {'name': 'vertical_alignment', 'wire': 'vertical_alignment', 'type': 'str', 'offset': 168, 'optional': True, 'bit': 11}, {'name': 'alignment', 'wire': 'alignment', 'type': 'str', 'offset': 184, 'optional': True, 'bit': 12}, {'name': 'font', 'wire': 'font', 'type': 'str', 'offset': 200, 'optional': True, 'bit': 13}, {'name': 'anchor', 'wire': 'anchor', 'type': 'str', 'offset': 216, 'optional': True, 'bit': 14}, {'name': 'size_pt100', 'wire': 'size_pt', 'type': 'int32', 'offset': 232, 'optional': True, 'bit': 15, 'wire_scale': 100}, {'name': 'color_rgba8', 'wire': 'color', 'type': 'uint32', 'offset': 236, 'optional': True, 'bit': 16}, {'name': 'bold', 'wire': 'bold', 'type': 'tribool', 'offset': 240, 'optional': True, 'bit': 17}, {'name': 'italic', 'wire': 'italic', 'type': 'tribool', 'offset': 241, 'optional': True, 'bit': 18}]},
    "CmdWordAddChart": {'c_type': 'openxml_cmd_word_add_chart_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 80, 'fields': [{'name': 'chart_type', 'wire': 'chart_type', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'title', 'wire': 'title', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'categories', 'wire': 'categories', 'type': 'slice<str>', 'offset': 56, 'required': True}, {'name': 'series', 'wire': 'series', 'type': 'ptr<ValueTree>', 'offset': 72, 'required': True, 'root': 'ARRAY'}]},
    "CmdWordAddEquation": {'c_type': 'openxml_cmd_word_add_equation_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 40, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 40, 'fields': [{'name': 'omml_xml', 'wire': 'omml_xml', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}]},
    "CmdWordAddOleObject": {'c_type': 'openxml_cmd_word_add_ole_object_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 136, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 136, 'fields': [{'name': 'data', 'wire': 'data_base64', 'type': 'slice<uint8>', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'path', 'wire': 'path', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1, 'nonempty': True}, {'name': 'file_name', 'wire': 'file_name', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'extension', 'wire': 'extension', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 3}, {'name': 'content_type', 'wire': 'content_type', 'type': 'str', 'offset': 88, 'optional': True, 'bit': 4}, {'name': 'kind', 'wire': 'kind', 'type': 'str', 'offset': 104, 'optional': True, 'bit': 5}, {'name': 'label_text', 'wire': 'label_text', 'type': 'str', 'offset': 120, 'optional': True, 'bit': 6}], 'one_of': ['data', 'path']},
    "CmdSheetAddSheet": {'c_type': 'openxml_cmd_sheet_add_sheet_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'position', 'wire': 'position', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}]},
    "CmdSheetRenameSheet": {'c_type': 'openxml_cmd_sheet_rename_sheet_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'new_name', 'wire': 'new_name', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}]},
    "CmdSheetDeleteSheet": {'c_type': 'openxml_cmd_sheet_delete_sheet_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 40, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 40, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}]},
    "CmdSheetSetSheetProperties": {'c_type': 'openxml_cmd_sheet_set_sheet_properties_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 4, 'bitmap_words': 2, 'abi_min_size': 64, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'visibility', 'wire': 'visibility', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'tab_color_rgba8', 'wire': 'tab_color', 'type': 'uint32', 'offset': 56, 'optional': True, 'bit': 2}]},
    "CmdSheetSetWorkbookView": {'c_type': 'openxml_cmd_sheet_set_workbook_view_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 64, 'fields': [{'name': 'active_sheet_locator', 'wire': 'active_sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'calc_mode', 'wire': 'calc_mode', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'full_calc_on_load', 'wire': 'full_calc_on_load', 'type': 'tribool', 'offset': 56, 'optional': True, 'bit': 2}]},
    "CmdSheetMoveSheet": {'c_type': 'openxml_cmd_sheet_move_sheet_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 32, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 32, 'fields': [{'name': 'from_index', 'wire': 'from_index', 'type': 'uint32', 'offset': 24, 'required': True, 'bit': 0}, {'name': 'to_index', 'wire': 'to_index', 'type': 'uint32', 'offset': 28, 'required': True, 'bit': 1}]},
    "CmdSheetCopySheet": {'c_type': 'openxml_cmd_sheet_copy_sheet_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 112, 'align': 8, 'tail': 4, 'bitmap_words': 2, 'abi_min_size': 112, 'fields': [{'name': 'source_sheet_locator', 'wire': 'source_sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'source_data', 'wire': 'source_base64', 'type': 'slice<uint8>', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'source_path', 'wire': 'source_path', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 3, 'nonempty': True}, {'name': 'new_name', 'wire': 'new_name', 'type': 'str', 'offset': 88, 'required': True, 'nonempty': True}, {'name': 'insert_index', 'wire': 'insert_index', 'type': 'uint32', 'offset': 104, 'optional': True, 'bit': 4}]},
    "CmdSheetAppendRows": {'c_type': 'openxml_cmd_sheet_append_rows_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 4, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'values', 'wire': 'values', 'type': 'ptr<ValueTree>', 'offset': 40, 'required': True, 'root': 'ARRAY'}, {'name': 'start_col0', 'wire': 'start_col', 'type': 'uint32', 'offset': 48, 'optional': True, 'bit': 1, 'range': [0, 16383], 'wire_base': 1}]},
    "CmdSheetClearRange": {'c_type': 'openxml_cmd_sheet_clear_range_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 72, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 72, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'range', 'wire': 'range', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'scope', 'wire': 'scope', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1}]},
    "CmdSheetUnmergeCells": {'c_type': 'openxml_cmd_sheet_unmerge_cells_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 72, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 72, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'range', 'wire': 'range', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'kind', 'wire': 'kind', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1}]},
    "CmdSheetMergeCells": {'c_type': 'openxml_cmd_sheet_merge_cells_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'range', 'wire': 'range', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}]},
    "CmdSheetCopyRange": {'c_type': 'openxml_cmd_sheet_copy_range_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 4, 'bitmap_words': 2, 'abi_min_size': 80, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'source', 'wire': 'source', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'destination', 'wire': 'destination', 'type': 'str', 'offset': 56, 'required': True, 'nonempty': True}, {'name': 'copy_values', 'wire': 'copy_values', 'type': 'tribool', 'offset': 72, 'optional': True, 'bit': 1}, {'name': 'copy_formulas', 'wire': 'copy_formulas', 'type': 'tribool', 'offset': 73, 'optional': True, 'bit': 2}, {'name': 'copy_formats', 'wire': 'copy_formats', 'type': 'tribool', 'offset': 74, 'optional': True, 'bit': 3}, {'name': 'adjust_formulas', 'wire': 'adjust_formulas', 'type': 'tribool', 'offset': 75, 'optional': True, 'bit': 4}]},
    "CmdSheetMoveRange": {'c_type': 'openxml_cmd_sheet_move_range_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 72, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 72, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'source', 'wire': 'source', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'destination', 'wire': 'destination', 'type': 'str', 'offset': 56, 'required': True, 'nonempty': True}]},
    "CmdSheetSetHyperlink": {'c_type': 'openxml_cmd_sheet_set_hyperlink_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 136, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 136, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'cell', 'wire': 'cell', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'url', 'wire': 'url', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'target_sheet_locator', 'wire': 'target_sheet', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 2}, {'name': 'target_ref', 'wire': 'target_ref', 'type': 'str', 'offset': 88, 'optional': True, 'bit': 3}, {'name': 'display_text', 'wire': 'display_text', 'type': 'str', 'offset': 104, 'optional': True, 'bit': 4}, {'name': 'tooltip', 'wire': 'tooltip', 'type': 'str', 'offset': 120, 'optional': True, 'bit': 5}]},
    "CmdSheetReadRange": {'c_type': 'openxml_cmd_sheet_read_range_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 5, 'bitmap_words': 2, 'abi_min_size': 80, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'range', 'wire': 'range', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'resolve', 'wire': 'resolve', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'calculated', 'wire': 'calculated', 'type': 'tribool', 'offset': 72, 'optional': True, 'bit': 2}, {'name': 'include_style_id', 'wire': 'include_style_id', 'type': 'tribool', 'offset': 73, 'optional': True, 'bit': 3}, {'name': 'include_styles', 'wire': 'include_styles', 'type': 'tribool', 'offset': 74, 'optional': True, 'bit': 4}]},
    "CmdSheetFillTemplate": {'c_type': 'openxml_cmd_sheet_fill_template_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'data', 'wire': 'data', 'type': 'ptr<ValueTree>', 'offset': 40, 'optional': True, 'bit': 1, 'root': 'OBJECT'}, {'name': 'tables', 'wire': 'tables', 'type': 'ptr<ValueTree>', 'offset': 48, 'optional': True, 'bit': 2, 'root': 'OBJECT'}], 'any_of': ['data', 'tables']},
    "CmdSheetReplaceText": {'c_type': 'openxml_cmd_sheet_replace_text_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 96, 'align': 8, 'tail': 2, 'bitmap_words': 2, 'abi_min_size': 96, 'fields': [{'name': 'old', 'wire': 'old', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'replacement', 'wire': 'new', 'type': 'str', 'offset': 40, 'required': True}, {'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 0}, {'name': 'range', 'wire': 'range', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 1}, {'name': 'max_replacements', 'wire': 'max_replacements', 'type': 'uint32', 'offset': 88, 'optional': True, 'bit': 2}, {'name': 'match_case', 'wire': 'match_case', 'type': 'tribool', 'offset': 92, 'optional': True, 'bit': 3}, {'name': 'match_entire_cell', 'wire': 'match_entire_cell', 'type': 'tribool', 'offset': 93, 'optional': True, 'bit': 4}]},
    "CmdSheetStreamWrite": {'c_type': 'openxml_cmd_sheet_stream_write_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 80, 'fields': [{'name': 'path', 'wire': 'path', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'string_storage', 'wire': 'string_storage', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'styles', 'wire': 'styles', 'type': 'ptr<ValueTree>', 'offset': 56, 'optional': True, 'bit': 1, 'root': 'OBJECT'}, {'name': 'sheets', 'wire': 'sheets', 'type': 'ptr<ValueTree>', 'offset': 64, 'required': True, 'root': 'ARRAY'}, {'name': 'overwrite', 'wire': 'overwrite', 'type': 'tribool', 'offset': 72, 'optional': True, 'bit': 2}]},
    "CmdSheetStreamRead": {'c_type': 'openxml_cmd_sheet_stream_read_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 112, 'align': 8, 'tail': 6, 'bitmap_words': 2, 'abi_min_size': 112, 'fields': [{'name': 'path', 'wire': 'path', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'max_archive_bytes', 'wire': 'max_archive_bytes', 'type': 'uint64', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'max_part_bytes', 'wire': 'max_part_bytes', 'type': 'uint64', 'offset': 64, 'optional': True, 'bit': 2}, {'name': 'max_row_bytes', 'wire': 'max_row_bytes', 'type': 'uint64', 'offset': 72, 'optional': True, 'bit': 3}, {'name': 'max_shared_string_bytes', 'wire': 'max_shared_string_bytes', 'type': 'uint64', 'offset': 80, 'optional': True, 'bit': 4}, {'name': 'start_row0', 'wire': 'start_row', 'type': 'uint32', 'offset': 88, 'optional': True, 'bit': 5, 'range': [0, 1048575], 'wire_base': 1}, {'name': 'max_rows', 'wire': 'max_rows', 'type': 'uint32', 'offset': 92, 'optional': True, 'bit': 6}, {'name': 'limit', 'wire': 'limit', 'type': 'uint32', 'offset': 96, 'optional': True, 'bit': 7}, {'name': 'max_cols', 'wire': 'max_cols', 'type': 'uint32', 'offset': 100, 'optional': True, 'bit': 8}, {'name': 'action', 'wire': 'action', 'type': 'uint8', 'offset': 104, 'optional': True, 'bit': 9, 'enum': 'SheetActionStreamRead', 'wire_lower': True}, {'name': 'include_empty', 'wire': 'include_empty', 'type': 'tribool', 'offset': 105, 'optional': True, 'bit': 10}]},
    "CmdSheetSetFormula": {'c_type': 'openxml_cmd_sheet_set_formula_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 144, 'align': 8, 'tail': 6, 'bitmap_words': 2, 'abi_min_size': 144, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'range', 'wire': 'range', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'cell', 'wire': 'cell', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'formula', 'wire': 'formula', 'type': 'str', 'offset': 72, 'required': True, 'nonempty': True}, {'name': 'cached_value', 'wire': 'cached_value', 'type': 'ptr<ValueTree>', 'offset': 88, 'optional': True, 'bit': 3}, {'name': 'formula_type', 'wire': 'formula_type', 'type': 'str', 'offset': 96, 'optional': True, 'bit': 4}, {'name': 'spill_range', 'wire': 'spill_range', 'type': 'str', 'offset': 112, 'optional': True, 'bit': 5}, {'name': 'cached_values', 'wire': 'cached_values', 'type': 'ptr<ValueTree>', 'offset': 128, 'optional': True, 'bit': 6, 'root': 'ARRAY'}, {'name': 'array', 'wire': 'array', 'type': 'tribool', 'offset': 136, 'optional': True, 'bit': 7}, {'name': 'dynamic_array', 'wire': 'dynamic_array', 'type': 'tribool', 'offset': 137, 'optional': True, 'bit': 8}]},
    "CmdSheetFillFormulaDown": {'c_type': 'openxml_cmd_sheet_fill_formula_down_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 64, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'source', 'wire': 'source', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'count', 'wire': 'count', 'type': 'uint32', 'offset': 56, 'optional': True, 'bit': 1, 'range': [1, 1048576]}, {'name': 'until_row0', 'wire': 'until_row', 'type': 'uint32', 'offset': 60, 'optional': True, 'bit': 2, 'range': [0, 1048575], 'wire_base': 1}]},
    "CmdSheetCalculate": {'c_type': 'openxml_cmd_sheet_calculate_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'cells', 'wire': 'cells', 'type': 'ptr<ValueTree>', 'offset': 40, 'optional': True, 'bit': 1, 'root': 'ARRAY'}, {'name': 'max_formula_count', 'wire': 'max_formula_count', 'type': 'uint32', 'offset': 48, 'optional': True, 'bit': 2}, {'name': 'max_evaluation_steps', 'wire': 'max_evaluation_steps', 'type': 'uint32', 'offset': 52, 'optional': True, 'bit': 3}]},
    "CmdSheetManageDefinedNames": {'c_type': 'openxml_cmd_sheet_manage_defined_names_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 6, 'bitmap_words': 2, 'abi_min_size': 80, 'fields': [{'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'formula', 'wire': 'formula', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'sheet_scope', 'wire': 'sheet_scope', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'action', 'wire': 'action', 'type': 'uint8', 'offset': 72, 'optional': True, 'bit': 2, 'enum': 'SheetActionManageDefinedNames', 'wire_lower': True}, {'name': 'hidden', 'wire': 'hidden', 'type': 'tribool', 'offset': 73, 'optional': True, 'bit': 3}]},
    "CmdSheetInspectFormula": {'c_type': 'openxml_cmd_sheet_inspect_formula_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 80, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'cell', 'wire': 'cell', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'formula', 'wire': 'formula', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'action', 'wire': 'action', 'type': 'uint8', 'offset': 72, 'optional': True, 'bit': 2, 'enum': 'SheetActionInspectFormula', 'wire_lower': True}]},
    "CmdSheetInsertRows": {'c_type': 'openxml_cmd_sheet_insert_rows_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 64, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'copy_format_from', 'wire': 'copy_format_from', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'index_row0', 'wire': 'row', 'type': 'uint32', 'offset': 56, 'required': True, 'bit': 2, 'range': [0, 1048575], 'wire_base': 1}, {'name': 'count', 'wire': 'count', 'type': 'uint32', 'offset': 60, 'required': True, 'range': [1, 1048576]}]},
    "CmdSheetDeleteRows": {'c_type': 'openxml_cmd_sheet_delete_rows_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 48, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 48, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'index_row0', 'wire': 'row', 'type': 'uint32', 'offset': 40, 'required': True, 'bit': 1, 'range': [0, 1048575], 'wire_base': 1}, {'name': 'count', 'wire': 'count', 'type': 'uint32', 'offset': 44, 'optional': True, 'bit': 2, 'range': [1, 1048576]}]},
    "CmdSheetSetRowColState": {'c_type': 'openxml_cmd_sheet_set_row_col_state_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 72, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 72, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'axis', 'wire': 'axis', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'start', 'wire': 'start', 'type': 'uint32', 'offset': 56, 'required': True, 'bit': 1}, {'name': 'end', 'wire': 'end', 'type': 'uint32', 'offset': 60, 'optional': True, 'bit': 2}, {'name': 'outline_level', 'wire': 'outline_level', 'type': 'uint32', 'offset': 64, 'optional': True, 'bit': 3}, {'name': 'hidden', 'wire': 'hidden', 'type': 'tribool', 'offset': 68, 'optional': True, 'bit': 4}, {'name': 'collapsed', 'wire': 'collapsed', 'type': 'tribool', 'offset': 69, 'optional': True, 'bit': 5}, {'name': 'summary_below', 'wire': 'summary_below', 'type': 'tribool', 'offset': 70, 'optional': True, 'bit': 6}, {'name': 'summary_right', 'wire': 'summary_right', 'type': 'tribool', 'offset': 71, 'optional': True, 'bit': 7}]},
    "CmdSheetInsertColumns": {'c_type': 'openxml_cmd_sheet_insert_columns_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 48, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 48, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'index_col0', 'wire': 'column', 'type': 'uint32', 'offset': 40, 'required': True, 'bit': 1, 'range': [0, 16383], 'wire_base': 1}, {'name': 'count', 'wire': 'count', 'type': 'uint32', 'offset': 44, 'optional': True, 'bit': 2, 'range': [1, 1048576]}]},
    "CmdSheetDeleteColumns": {'c_type': 'openxml_cmd_sheet_delete_columns_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 48, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 48, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'index_col0', 'wire': 'column', 'type': 'uint32', 'offset': 40, 'required': True, 'bit': 1, 'range': [0, 16383], 'wire_base': 1}, {'name': 'count', 'wire': 'count', 'type': 'uint32', 'offset': 44, 'optional': True, 'bit': 2, 'range': [1, 1048576]}]},
    "CmdSheetSetDimensions": {'c_type': 'openxml_cmd_sheet_set_dimensions_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 80, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'row_heights_emu', 'wire': 'row_heights', 'type': 'slice<int64>', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'column_widths_emu', 'wire': 'column_widths', 'type': 'slice<int64>', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'auto_fit_columns', 'wire': 'auto_fit_columns', 'type': 'ptr<ValueTree>', 'offset': 72, 'optional': True, 'bit': 3, 'root': 'OBJECT'}]},
    "CmdSheetFreezePanes": {'c_type': 'openxml_cmd_sheet_freeze_panes_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 48, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 48, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'rows', 'wire': 'rows', 'type': 'uint32', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'columns', 'wire': 'columns', 'type': 'uint32', 'offset': 44, 'optional': True, 'bit': 2}]},
    "CmdSheetInspectLayout": {'c_type': 'openxml_cmd_sheet_inspect_layout_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 80, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'row_range', 'wire': 'row_range', 'type': 'slice<uint32>', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'col_range', 'wire': 'col_range', 'type': 'slice<uint32>', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'include_print', 'wire': 'include_print', 'type': 'tribool', 'offset': 72, 'optional': True, 'bit': 3}]},
    "CmdSheetAddTable": {'c_type': 'openxml_cmd_sheet_add_table_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 104, 'align': 8, 'tail': 3, 'bitmap_words': 2, 'abi_min_size': 104, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'range', 'wire': 'range', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 56, 'required': True, 'nonempty': True}, {'name': 'style', 'wire': 'style', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 1}, {'name': 'totals_row', 'wire': 'totals_row', 'type': 'ptr<ValueTree>', 'offset': 88, 'optional': True, 'bit': 2, 'root': 'OBJECT'}, {'name': 'has_header', 'wire': 'has_header', 'type': 'tribool', 'offset': 96, 'optional': True, 'bit': 3}, {'name': 'show_row_stripes', 'wire': 'show_row_stripes', 'type': 'tribool', 'offset': 97, 'optional': True, 'bit': 4}, {'name': 'show_column_stripes', 'wire': 'show_column_stripes', 'type': 'tribool', 'offset': 98, 'optional': True, 'bit': 5}, {'name': 'show_first_column', 'wire': 'show_first_column', 'type': 'tribool', 'offset': 99, 'optional': True, 'bit': 6}, {'name': 'show_last_column', 'wire': 'show_last_column', 'type': 'tribool', 'offset': 100, 'optional': True, 'bit': 7}]},
    "CmdSheetResizeTable": {'c_type': 'openxml_cmd_sheet_resize_table_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 72, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 72, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'range', 'wire': 'range', 'type': 'str', 'offset': 56, 'required': True, 'nonempty': True}]},
    "CmdSheetRenameTable": {'c_type': 'openxml_cmd_sheet_rename_table_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 88, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 88, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'new_name', 'wire': 'new_name', 'type': 'str', 'offset': 56, 'required': True, 'nonempty': True}, {'name': 'new_display_name', 'wire': 'new_display_name', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 1}]},
    "CmdSheetBindTableData": {'c_type': 'openxml_cmd_sheet_bind_table_data_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 88, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 88, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'headers', 'wire': 'headers', 'type': 'slice<str>', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'rows', 'wire': 'rows', 'type': 'ptr<ValueTree>', 'offset': 72, 'required': True, 'root': 'ARRAY'}, {'name': 'auto_resize', 'wire': 'auto_resize', 'type': 'tribool', 'offset': 80, 'optional': True, 'bit': 2}]},
    "CmdSheetReadTableData": {'c_type': 'openxml_cmd_sheet_read_table_data_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}]},
    "CmdSheetSetStyle": {'c_type': 'openxml_cmd_sheet_set_style_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 72, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 72, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'range', 'wire': 'range', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'style', 'wire': 'style', 'type': 'ptr<ValueTree>', 'offset': 56, 'required': True, 'root': 'OBJECT'}, {'name': 'clear_existing', 'wire': 'clear_existing', 'type': 'tribool', 'offset': 64, 'optional': True, 'bit': 1}]},
    "CmdSheetSetNumberFormat": {'c_type': 'openxml_cmd_sheet_set_number_format_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 72, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 72, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'range', 'wire': 'range', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'format_code', 'wire': 'format_code', 'type': 'str', 'offset': 56, 'required': True, 'nonempty': True}]},
    "CmdSheetInspectStyles": {'c_type': 'openxml_cmd_sheet_inspect_styles_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 96, 'align': 8, 'tail': 6, 'bitmap_words': 2, 'abi_min_size': 96, 'fields': [{'name': 'scope', 'wire': 'scope', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'range', 'wire': 'range', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'resolve', 'wire': 'resolve', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 3}, {'name': 'used_only', 'wire': 'used_only', 'type': 'tribool', 'offset': 88, 'optional': True, 'bit': 4}, {'name': 'sparse', 'wire': 'sparse', 'type': 'tribool', 'offset': 89, 'optional': True, 'bit': 5}]},
    "CmdSheetSetAutofilter": {'c_type': 'openxml_cmd_sheet_set_autofilter_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 80, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'range', 'wire': 'range', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'filter_values', 'wire': 'filter_values', 'type': 'ptr<ValueTree>', 'offset': 56, 'optional': True, 'bit': 2, 'root': 'OBJECT'}, {'name': 'custom_rule', 'wire': 'custom_rule', 'type': 'ptr<ValueTree>', 'offset': 64, 'optional': True, 'bit': 3, 'root': 'OBJECT'}, {'name': 'clear', 'wire': 'clear', 'type': 'tribool', 'offset': 72, 'optional': True, 'bit': 4}]},
    "CmdSheetSortRange": {'c_type': 'openxml_cmd_sheet_sort_range_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 64, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'range', 'wire': 'range', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'keys', 'wire': 'keys', 'type': 'ptr<ValueTree>', 'offset': 56, 'required': True, 'root': 'ARRAY'}]},
    "CmdSheetAddDataValidation": {'c_type': 'openxml_cmd_sheet_add_data_validation_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 200, 'align': 8, 'tail': 4, 'bitmap_words': 2, 'abi_min_size': 200, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'range', 'wire': 'range', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1, 'nonempty': True}, {'name': 'items', 'wire': 'items', 'type': 'ptr<ValueTree>', 'offset': 56, 'optional': True, 'bit': 3, 'root': 'ARRAY'}, {'name': 'list_range', 'wire': 'list_range', 'type': 'str', 'offset': 64, 'optional': True, 'bit': 4}, {'name': 'formula1', 'wire': 'formula1', 'type': 'str', 'offset': 80, 'optional': True, 'bit': 5}, {'name': 'formula2', 'wire': 'formula2', 'type': 'str', 'offset': 96, 'optional': True, 'bit': 6}, {'name': 'comparison', 'wire': 'operator', 'type': 'str', 'offset': 112, 'optional': True, 'bit': 7}, {'name': 'input_title', 'wire': 'input_title', 'type': 'str', 'offset': 128, 'optional': True, 'bit': 8}, {'name': 'input_message', 'wire': 'input_message', 'type': 'str', 'offset': 144, 'optional': True, 'bit': 9}, {'name': 'error_title', 'wire': 'error_title', 'type': 'str', 'offset': 160, 'optional': True, 'bit': 10}, {'name': 'error_message', 'wire': 'error_message', 'type': 'str', 'offset': 176, 'optional': True, 'bit': 11}, {'name': 'kind', 'wire': 'kind', 'type': 'uint8', 'offset': 192, 'optional': True, 'bit': 2, 'enum': 'SheetValidationKind', 'wire_lower': True}, {'name': 'audit', 'wire': 'audit', 'type': 'tribool', 'offset': 193, 'optional': True, 'bit': 12}, {'name': 'allow_blank', 'wire': 'allow_blank', 'type': 'tribool', 'offset': 194, 'optional': True, 'bit': 13}, {'name': 'show_dropdown', 'wire': 'show_dropdown', 'type': 'tribool', 'offset': 195, 'optional': True, 'bit': 14}], 'any_of': ['audit', 'range']},
    "CmdSheetAddConditionalFormat": {'c_type': 'openxml_cmd_sheet_add_conditional_format_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 176, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 176, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'range', 'wire': 'range', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'kind', 'wire': 'kind', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'comparison', 'wire': 'operator', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 2}, {'name': 'formula1', 'wire': 'formula1', 'type': 'str', 'offset': 88, 'optional': True, 'bit': 3}, {'name': 'formula2', 'wire': 'formula2', 'type': 'str', 'offset': 104, 'optional': True, 'bit': 4}, {'name': 'fill', 'wire': 'fill', 'type': 'str', 'offset': 120, 'optional': True, 'bit': 5}, {'name': 'icon_set', 'wire': 'icon_set', 'type': 'str', 'offset': 136, 'optional': True, 'bit': 6}, {'name': 'color_rgba8', 'wire': 'color', 'type': 'uint32', 'offset': 152, 'optional': True, 'bit': 7}, {'name': 'min_color_rgba8', 'wire': 'min_color', 'type': 'uint32', 'offset': 156, 'optional': True, 'bit': 8}, {'name': 'mid_color_rgba8', 'wire': 'mid_color', 'type': 'uint32', 'offset': 160, 'optional': True, 'bit': 9}, {'name': 'max_color_rgba8', 'wire': 'max_color', 'type': 'uint32', 'offset': 164, 'optional': True, 'bit': 10}, {'name': 'bar_color_rgba8', 'wire': 'bar_color', 'type': 'uint32', 'offset': 168, 'optional': True, 'bit': 11}, {'name': 'bold', 'wire': 'bold', 'type': 'tribool', 'offset': 172, 'optional': True, 'bit': 12}, {'name': 'italic', 'wire': 'italic', 'type': 'tribool', 'offset': 173, 'optional': True, 'bit': 13}, {'name': 'show_value', 'wire': 'show_value', 'type': 'tribool', 'offset': 174, 'optional': True, 'bit': 14}, {'name': 'reverse', 'wire': 'reverse', 'type': 'tribool', 'offset': 175, 'optional': True, 'bit': 15}]},
    "CmdSheetInspectObjects": {'c_type': 'openxml_cmd_sheet_inspect_objects_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'categories', 'wire': 'categories', 'type': 'slice<str>', 'offset': 40, 'optional': True, 'bit': 1}]},
    "CmdSheetProtectSheet": {'c_type': 'openxml_cmd_sheet_protect_sheet_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 72, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 72, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 1}, {'name': 'password', 'wire': 'password', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 2}, {'name': 'scope', 'wire': 'scope', 'type': 'uint8', 'offset': 56, 'optional': True, 'bit': 0, 'enum': 'SheetProtectionScope', 'wire_lower': True}, {'name': 'action', 'wire': 'action', 'type': 'uint8', 'offset': 57, 'optional': True, 'bit': 3, 'enum': 'SheetActionProtectSheet', 'wire_lower': True}, {'name': 'lock_structure', 'wire': 'lock_structure', 'type': 'tribool', 'offset': 58, 'optional': True, 'bit': 4}, {'name': 'lock_windows', 'wire': 'lock_windows', 'type': 'tribool', 'offset': 59, 'optional': True, 'bit': 5}, {'name': 'select_locked_cells', 'wire': 'select_locked_cells', 'type': 'tribool', 'offset': 60, 'optional': True, 'bit': 6}, {'name': 'select_unlocked_cells', 'wire': 'select_unlocked_cells', 'type': 'tribool', 'offset': 61, 'optional': True, 'bit': 7}, {'name': 'format_cells', 'wire': 'format_cells', 'type': 'tribool', 'offset': 62, 'optional': True, 'bit': 8}, {'name': 'sort', 'wire': 'sort', 'type': 'tribool', 'offset': 63, 'optional': True, 'bit': 9}, {'name': 'autofilter', 'wire': 'autofilter', 'type': 'tribool', 'offset': 64, 'optional': True, 'bit': 10}]},
    "CmdSheetConfigurePrint": {'c_type': 'openxml_cmd_sheet_configure_print_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 152, 'align': 8, 'tail': 5, 'bitmap_words': 2, 'abi_min_size': 152, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'paper_size', 'wire': 'paper_size', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'orientation', 'wire': 'orientation', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'print_area', 'wire': 'print_area', 'type': 'ptr<ValueTree>', 'offset': 72, 'optional': True, 'bit': 3, 'root': 'ARRAY'}, {'name': 'print_title_rows', 'wire': 'print_title_rows', 'type': 'ptr<ValueTree>', 'offset': 80, 'optional': True, 'bit': 4, 'root': 'ARRAY'}, {'name': 'print_title_cols', 'wire': 'print_title_cols', 'type': 'ptr<ValueTree>', 'offset': 88, 'optional': True, 'bit': 5, 'root': 'ARRAY'}, {'name': 'header_footer', 'wire': 'header_footer', 'type': 'ptr<ValueTree>', 'offset': 96, 'optional': True, 'bit': 6, 'root': 'OBJECT'}, {'name': 'print_options', 'wire': 'print_options', 'type': 'ptr<ValueTree>', 'offset': 104, 'optional': True, 'bit': 7, 'root': 'OBJECT'}, {'name': 'row_page_breaks', 'wire': 'row_page_breaks', 'type': 'ptr<ValueTree>', 'offset': 112, 'optional': True, 'bit': 8, 'root': 'ARRAY'}, {'name': 'col_page_breaks', 'wire': 'col_page_breaks', 'type': 'ptr<ValueTree>', 'offset': 120, 'optional': True, 'bit': 9, 'root': 'ARRAY'}, {'name': 'scale', 'wire': 'scale', 'type': 'uint32', 'offset': 128, 'optional': True, 'bit': 10}, {'name': 'fit_to_width_pages', 'wire': 'fit_to_width', 'type': 'uint32', 'offset': 132, 'optional': True, 'bit': 11}, {'name': 'fit_to_height_pages', 'wire': 'fit_to_height', 'type': 'uint32', 'offset': 136, 'optional': True, 'bit': 12}, {'name': 'first_page_number', 'wire': 'first_page_number', 'type': 'uint32', 'offset': 140, 'optional': True, 'bit': 13}, {'name': 'black_and_white', 'wire': 'black_and_white', 'type': 'tribool', 'offset': 144, 'optional': True, 'bit': 14}, {'name': 'draft', 'wire': 'draft', 'type': 'tribool', 'offset': 145, 'optional': True, 'bit': 15}, {'name': 'clear_page_breaks', 'wire': 'clear_page_breaks', 'type': 'tribool', 'offset': 146, 'optional': True, 'bit': 16}]},
    "CmdSheetManageNotes": {'c_type': 'openxml_cmd_sheet_manage_notes_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 96, 'align': 8, 'tail': 6, 'bitmap_words': 2, 'abi_min_size': 96, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'cell', 'wire': 'cell', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'author', 'wire': 'author', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 3}, {'name': 'action', 'wire': 'action', 'type': 'uint8', 'offset': 88, 'optional': True, 'bit': 4, 'enum': 'SheetActionManageNotes', 'wire_lower': True}, {'name': 'visible', 'wire': 'visible', 'type': 'tribool', 'offset': 89, 'optional': True, 'bit': 5}]},
    "CmdSheetManageThreadedComments": {'c_type': 'openxml_cmd_sheet_manage_threaded_comments_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 144, 'align': 8, 'tail': 6, 'bitmap_words': 2, 'abi_min_size': 144, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'cell', 'wire': 'cell', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'comment_id', 'wire': 'comment_id', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'parent_comment_id', 'wire': 'parent_comment_id', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 3}, {'name': 'author', 'wire': 'author', 'type': 'str', 'offset': 88, 'optional': True, 'bit': 4}, {'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 104, 'optional': True, 'bit': 5}, {'name': 'timestamp_utc', 'wire': 'timestamp_utc', 'type': 'str', 'offset': 120, 'optional': True, 'bit': 6}, {'name': 'action', 'wire': 'action', 'type': 'uint8', 'offset': 136, 'optional': True, 'bit': 7, 'enum': 'SheetActionManageThreadedComments', 'wire_lower': True}, {'name': 'done', 'wire': 'done', 'type': 'tribool', 'offset': 137, 'optional': True, 'bit': 8}]},
    "CmdSheetAddChart": {'c_type': 'openxml_cmd_sheet_add_chart_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 160, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 160, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'chart_type', 'wire': 'chart_type', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'secondary_chart_type', 'wire': 'secondary_chart_type', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'anchor', 'wire': 'anchor', 'type': 'ptr<ValueTree>', 'offset': 72, 'optional': True, 'bit': 3, 'root': 'OBJECT'}, {'name': 'title', 'wire': 'title', 'type': 'str', 'offset': 80, 'optional': True, 'bit': 4}, {'name': 'legend', 'wire': 'legend', 'type': 'str', 'offset': 96, 'optional': True, 'bit': 5}, {'name': 'series', 'wire': 'series', 'type': 'ptr<ValueTree>', 'offset': 112, 'required': True, 'root': 'ARRAY'}, {'name': 'secondary_series', 'wire': 'secondary_series', 'type': 'ptr<ValueTree>', 'offset': 120, 'optional': True, 'bit': 6, 'root': 'ARRAY'}, {'name': 'data_labels', 'wire': 'data_labels', 'type': 'ptr<ValueTree>', 'offset': 128, 'optional': True, 'bit': 7, 'root': 'OBJECT'}, {'name': 'value_axis', 'wire': 'value_axis', 'type': 'ptr<ValueTree>', 'offset': 136, 'optional': True, 'bit': 8, 'root': 'OBJECT'}, {'name': 'category_axis', 'wire': 'category_axis', 'type': 'ptr<ValueTree>', 'offset': 144, 'optional': True, 'bit': 9, 'root': 'OBJECT'}, {'name': 'secondary_value_axis', 'wire': 'secondary_value_axis', 'type': 'ptr<ValueTree>', 'offset': 152, 'optional': True, 'bit': 10, 'root': 'OBJECT'}]},
    "CmdSheetAddImage": {'c_type': 'openxml_cmd_sheet_add_image_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 128, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 128, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'source_resource', 'wire': 'source', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'fallback_source_resource', 'wire': 'fallback_source', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'svg_source_resource', 'wire': 'svg_source', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 2}, {'name': 'anchor', 'wire': 'anchor', 'type': 'ptr<ValueTree>', 'offset': 88, 'optional': True, 'bit': 3, 'root': 'OBJECT'}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 96, 'optional': True, 'bit': 4}, {'name': 'alt_text', 'wire': 'alt_text', 'type': 'str', 'offset': 112, 'optional': True, 'bit': 5}]},
    "CmdSheetExtractImages": {'c_type': 'openxml_cmd_sheet_extract_images_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 48, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 48, 'fields': [{'name': 'image_id', 'wire': 'image_id', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'action', 'wire': 'action', 'type': 'uint8', 'offset': 40, 'optional': True, 'bit': 1, 'enum': 'SheetActionExtractImages', 'wire_lower': True}]},
    "CmdSheetInspectChart": {'c_type': 'openxml_cmd_sheet_inspect_chart_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'chart_locator', 'wire': 'chart', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}]},
    "CmdSheetUpdateChartData": {'c_type': 'openxml_cmd_sheet_update_chart_data_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 184, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 184, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'chart_locator', 'wire': 'chart', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'chart_type', 'wire': 'chart_type', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'secondary_chart_type', 'wire': 'secondary_chart_type', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 2}, {'name': 'title', 'wire': 'title', 'type': 'str', 'offset': 88, 'optional': True, 'bit': 3}, {'name': 'legend', 'wire': 'legend', 'type': 'str', 'offset': 104, 'optional': True, 'bit': 4}, {'name': 'categories', 'wire': 'categories', 'type': 'slice<str>', 'offset': 120, 'optional': True, 'bit': 5}, {'name': 'series', 'wire': 'series', 'type': 'ptr<ValueTree>', 'offset': 136, 'optional': True, 'bit': 6, 'root': 'ARRAY'}, {'name': 'secondary_series', 'wire': 'secondary_series', 'type': 'ptr<ValueTree>', 'offset': 144, 'optional': True, 'bit': 7, 'root': 'ARRAY'}, {'name': 'data_labels', 'wire': 'data_labels', 'type': 'ptr<ValueTree>', 'offset': 152, 'optional': True, 'bit': 8, 'root': 'OBJECT'}, {'name': 'value_axis', 'wire': 'value_axis', 'type': 'ptr<ValueTree>', 'offset': 160, 'optional': True, 'bit': 9, 'root': 'OBJECT'}, {'name': 'category_axis', 'wire': 'category_axis', 'type': 'ptr<ValueTree>', 'offset': 168, 'optional': True, 'bit': 10, 'root': 'OBJECT'}, {'name': 'secondary_value_axis', 'wire': 'secondary_value_axis', 'type': 'ptr<ValueTree>', 'offset': 176, 'optional': True, 'bit': 11, 'root': 'OBJECT'}]},
    "CmdSheetAddPivotTable": {'c_type': 'openxml_cmd_sheet_add_pivot_table_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 184, 'align': 8, 'tail': 6, 'bitmap_words': 2, 'abi_min_size': 184, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'source_sheet', 'wire': 'source_sheet', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'source_range', 'wire': 'source_range', 'type': 'str', 'offset': 72, 'required': True, 'nonempty': True}, {'name': 'target_cell', 'wire': 'target_cell', 'type': 'str', 'offset': 88, 'required': True, 'nonempty': True}, {'name': 'rows', 'wire': 'rows', 'type': 'slice<str>', 'offset': 104, 'optional': True, 'bit': 2}, {'name': 'columns', 'wire': 'columns', 'type': 'slice<str>', 'offset': 120, 'optional': True, 'bit': 3}, {'name': 'values', 'wire': 'values', 'type': 'ptr<ValueTree>', 'offset': 136, 'required': True, 'root': 'ARRAY'}, {'name': 'filters', 'wire': 'filters', 'type': 'slice<str>', 'offset': 144, 'optional': True, 'bit': 4}, {'name': 'style', 'wire': 'style', 'type': 'str', 'offset': 160, 'optional': True, 'bit': 5}, {'name': 'show_row_grand_totals', 'wire': 'show_row_grand_totals', 'type': 'tribool', 'offset': 176, 'optional': True, 'bit': 6}, {'name': 'show_col_grand_totals', 'wire': 'show_col_grand_totals', 'type': 'tribool', 'offset': 177, 'optional': True, 'bit': 7}]},
    "CmdSheetInspectPivot": {'c_type': 'openxml_cmd_sheet_inspect_pivot_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}]},
    "CmdSheetRefreshPivot": {'c_type': 'openxml_cmd_sheet_refresh_pivot_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 88, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 88, 'fields': [{'name': 'sheet_locator', 'wire': 'sheet', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'source_sheet', 'wire': 'source_sheet', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'source_range', 'wire': 'source_range', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 3}]},
    "CmdDeckAddSlide": {'c_type': 'openxml_cmd_deck_add_slide_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'layout', 'wire': 'layout', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'position', 'wire': 'position', 'type': 'ptr<ValueTree>', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'after', 'wire': 'after', 'type': 'ptr<ValueTree>', 'offset': 48, 'optional': True, 'bit': 2}]},
    "CmdDeckDuplicateSlide": {'c_type': 'openxml_cmd_deck_duplicate_slide_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 48, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 48, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'position', 'wire': 'position', 'type': 'ptr<ValueTree>', 'offset': 40, 'optional': True, 'bit': 0}]},
    "CmdDeckDeleteSlide": {'c_type': 'openxml_cmd_deck_delete_slide_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 40, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 40, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}]},
    "CmdDeckMoveSlide": {'c_type': 'openxml_cmd_deck_move_slide_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 4, 'bitmap_words': 2, 'abi_min_size': 64, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'after', 'wire': 'after', 'type': 'ptr<ValueTree>', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'before', 'wire': 'before', 'type': 'ptr<ValueTree>', 'offset': 48, 'optional': True, 'bit': 1}, {'name': 'to_index', 'wire': 'to_index', 'type': 'uint32', 'offset': 56, 'optional': True, 'bit': 2}]},
    "CmdDeckImportSlide": {'c_type': 'openxml_cmd_deck_import_slide_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 72, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 72, 'fields': [{'name': 'source_data', 'wire': 'source_base64', 'type': 'slice<uint8>', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'source_path', 'wire': 'source_path', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1, 'nonempty': True}, {'name': 'source_slides', 'wire': 'source_slides', 'type': 'ptr<ValueTree>', 'offset': 56, 'optional': True, 'bit': 2, 'root': 'ARRAY'}, {'name': 'source_slide_index', 'wire': 'source_slide_index', 'type': 'uint32', 'offset': 64, 'optional': True, 'bit': 3}, {'name': 'insert_index', 'wire': 'insert_index', 'type': 'uint32', 'offset': 68, 'optional': True, 'bit': 4}], 'one_of': ['source_data', 'source_path']},
    "CmdDeckSetSlideSize": {'c_type': 'openxml_cmd_deck_set_slide_size_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'preset', 'wire': 'preset', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'width_emu', 'wire': 'width_emu', 'type': 'int64', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'height_emu', 'wire': 'height_emu', 'type': 'int64', 'offset': 48, 'optional': True, 'bit': 2}]},
    "CmdDeckSetSlideHidden": {'c_type': 'openxml_cmd_deck_set_slide_hidden_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 48, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 48, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'hidden', 'wire': 'hidden', 'type': 'tribool', 'offset': 40, 'required': True}]},
    "CmdDeckSetSlideBackground": {'c_type': 'openxml_cmd_deck_set_slide_background_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 104, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 104, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'kind', 'wire': 'kind', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'start', 'wire': 'start', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'end', 'wire': 'end', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 2}, {'name': 'angle_deg', 'wire': 'angle_deg', 'type': 'f64', 'offset': 88, 'optional': True, 'bit': 3}, {'name': 'color_rgba8', 'wire': 'color', 'type': 'uint32', 'offset': 96, 'optional': True, 'bit': 4}, {'name': 'alpha_pct100k', 'wire': 'alpha', 'type': 'int32', 'offset': 100, 'optional': True, 'bit': 5, 'range': [0, 100000], 'wire_scale': 100000}]},
    "CmdDeckListLayouts": {'c_type': 'openxml_cmd_deck_list_layouts_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 24, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 24, 'fields': []},
    "CmdDeckInspectTheme": {'c_type': 'openxml_cmd_deck_inspect_theme_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 32, 'align': 8, 'tail': 6, 'bitmap_words': 2, 'abi_min_size': 32, 'fields': [{'name': 'include_placeholders', 'wire': 'include_placeholders', 'type': 'tribool', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'include_text_styles', 'wire': 'include_text_styles', 'type': 'tribool', 'offset': 25, 'optional': True, 'bit': 1}]},
    "CmdDeckInspectSlide": {'c_type': 'openxml_cmd_deck_inspect_slide_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 1, 'bitmap_words': 2, 'abi_min_size': 64, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'shape_ids', 'wire': 'shape_ids', 'type': 'slice<str>', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'include_background', 'wire': 'include_background', 'type': 'tribool', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'include_shapes', 'wire': 'include_shapes', 'type': 'tribool', 'offset': 57, 'optional': True, 'bit': 2}, {'name': 'include_text_runs', 'wire': 'include_text_runs', 'type': 'tribool', 'offset': 58, 'optional': True, 'bit': 3}, {'name': 'include_notes', 'wire': 'include_notes', 'type': 'tribool', 'offset': 59, 'optional': True, 'bit': 4}, {'name': 'include_comments', 'wire': 'include_comments', 'type': 'tribool', 'offset': 60, 'optional': True, 'bit': 5}, {'name': 'include_transition', 'wire': 'include_transition', 'type': 'tribool', 'offset': 61, 'optional': True, 'bit': 6}, {'name': 'include_animations', 'wire': 'include_animations', 'type': 'tribool', 'offset': 62, 'optional': True, 'bit': 7}]},
    "CmdDeckSetThemeColorsFonts": {'c_type': 'openxml_cmd_deck_set_theme_colors_fonts_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 176, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 176, 'fields': [{'name': 'master_locator', 'wire': 'master', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0, 'nonempty': True}, {'name': 'theme_locator', 'wire': 'theme', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1, 'nonempty': True}, {'name': 'theme_name', 'wire': 'theme_name', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2, 'nonempty': True}, {'name': 'colors', 'wire': 'colors', 'type': 'ptr<ValueTree>', 'offset': 72, 'optional': True, 'bit': 3, 'nonempty': True, 'root': 'OBJECT'}, {'name': 'major_latin_font', 'wire': 'major_latin_font', 'type': 'str', 'offset': 80, 'optional': True, 'bit': 4, 'nonempty': True}, {'name': 'major_east_asia_font', 'wire': 'major_east_asia_font', 'type': 'str', 'offset': 96, 'optional': True, 'bit': 5, 'nonempty': True}, {'name': 'major_complex_script_font', 'wire': 'major_complex_script_font', 'type': 'str', 'offset': 112, 'optional': True, 'bit': 6, 'nonempty': True}, {'name': 'minor_latin_font', 'wire': 'minor_latin_font', 'type': 'str', 'offset': 128, 'optional': True, 'bit': 7, 'nonempty': True}, {'name': 'minor_east_asia_font', 'wire': 'minor_east_asia_font', 'type': 'str', 'offset': 144, 'optional': True, 'bit': 8, 'nonempty': True}, {'name': 'minor_complex_script_font', 'wire': 'minor_complex_script_font', 'type': 'str', 'offset': 160, 'optional': True, 'bit': 9, 'nonempty': True}], 'any_of': ['theme_name', 'colors', 'major_latin_font', 'major_east_asia_font', 'major_complex_script_font', 'minor_latin_font', 'minor_east_asia_font', 'minor_complex_script_font']},
    "CmdDeckEditMasterLayout": {'c_type': 'openxml_cmd_deck_edit_master_layout_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 152, 'align': 8, 'tail': 6, 'bitmap_words': 2, 'abi_min_size': 152, 'fields': [{'name': 'master_locator', 'wire': 'master', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0, 'nonempty': True}, {'name': 'layout_locator', 'wire': 'layout', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1, 'nonempty': True}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 2, 'nonempty': True}, {'name': 'background_kind', 'wire': 'background_kind', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 3}, {'name': 'background_start', 'wire': 'background_start', 'type': 'str', 'offset': 88, 'optional': True, 'bit': 4}, {'name': 'background_end', 'wire': 'background_end', 'type': 'str', 'offset': 104, 'optional': True, 'bit': 5}, {'name': 'background_angle_deg', 'wire': 'background_angle_deg', 'type': 'f64', 'offset': 120, 'optional': True, 'bit': 6}, {'name': 'text_styles', 'wire': 'text_styles', 'type': 'ptr<ValueTree>', 'offset': 128, 'optional': True, 'bit': 11, 'nonempty': True, 'root': 'OBJECT'}, {'name': 'background_color_rgba8', 'wire': 'background_color', 'type': 'uint32', 'offset': 136, 'optional': True, 'bit': 7}, {'name': 'background_alpha_pct100k', 'wire': 'background_alpha', 'type': 'int32', 'offset': 140, 'optional': True, 'bit': 8, 'range': [0, 100000], 'wire_scale': 100000}, {'name': 'show_master_shapes', 'wire': 'show_master_shapes', 'type': 'tribool', 'offset': 144, 'optional': True, 'bit': 9}, {'name': 'preserve', 'wire': 'preserve', 'type': 'tribool', 'offset': 145, 'optional': True, 'bit': 10}], 'one_of': ['master_locator', 'layout_locator']},
    "CmdDeckCloneLayout": {'c_type': 'openxml_cmd_deck_clone_layout_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 96, 'align': 8, 'tail': 6, 'bitmap_words': 2, 'abi_min_size': 96, 'fields': [{'name': 'source_layout_locator', 'wire': 'source_layout', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'target_master_locator', 'wire': 'target_master', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 0, 'nonempty': True}, {'name': 'type_attr', 'wire': 'type', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 1, 'nonempty': True}, {'name': 'preserve', 'wire': 'preserve', 'type': 'tribool', 'offset': 88, 'optional': True, 'bit': 2}, {'name': 'show_master_shapes', 'wire': 'show_master_shapes', 'type': 'tribool', 'offset': 89, 'optional': True, 'bit': 3}]},
    "CmdDeckSetPlaceholderText": {'c_type': 'openxml_cmd_deck_set_placeholder_text_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 80, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'placeholder_locator', 'wire': 'placeholder', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 0}, {'name': 'paragraphs', 'wire': 'paragraphs', 'type': 'ptr<ValueTree>', 'offset': 72, 'optional': True, 'bit': 1, 'root': 'ARRAY'}]},
    "CmdDeckSetShapeText": {'c_type': 'openxml_cmd_deck_set_shape_text_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 280, 'align': 8, 'tail': 4, 'bitmap_words': 3, 'abi_min_size': 280, 'fields': [{'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 32, 'required': True, 'nonempty': True}, {'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 48, 'optional': True, 'bit': 0}, {'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 64, 'optional': True, 'bit': 1}, {'name': 'paragraphs', 'wire': 'paragraphs', 'type': 'ptr<ValueTree>', 'offset': 80, 'optional': True, 'bit': 2, 'root': 'ARRAY'}, {'name': 'runs', 'wire': 'runs', 'type': 'ptr<ValueTree>', 'offset': 88, 'optional': True, 'bit': 3, 'root': 'ARRAY'}, {'name': 'font', 'wire': 'font', 'type': 'str', 'offset': 96, 'optional': True, 'bit': 4}, {'name': 'east_asia_font', 'wire': 'east_asia_font', 'type': 'str', 'offset': 112, 'optional': True, 'bit': 5}, {'name': 'complex_script_font', 'wire': 'complex_script_font', 'type': 'str', 'offset': 128, 'optional': True, 'bit': 6}, {'name': 'underline', 'wire': 'underline', 'type': 'str', 'offset': 144, 'optional': True, 'bit': 7}, {'name': 'alignment', 'wire': 'alignment', 'type': 'str', 'offset': 160, 'optional': True, 'bit': 8}, {'name': 'vertical_alignment', 'wire': 'vertical_alignment', 'type': 'str', 'offset': 176, 'optional': True, 'bit': 9}, {'name': 'word_wrap', 'wire': 'word_wrap', 'type': 'str', 'offset': 192, 'optional': True, 'bit': 10}, {'name': 'auto_fit', 'wire': 'auto_fit', 'type': 'str', 'offset': 208, 'optional': True, 'bit': 11}, {'name': 'insets', 'wire': 'insets_pt', 'type': 'ptr<ValueTree>', 'offset': 224, 'optional': True, 'bit': 12, 'root': 'OBJECT'}, {'name': 'bullet', 'wire': 'bullet', 'type': 'ptr<ValueTree>', 'offset': 232, 'optional': True, 'bit': 13}, {'name': 'text_body', 'wire': 'text_body', 'type': 'ptr<ValueTree>', 'offset': 240, 'optional': True, 'bit': 14, 'root': 'OBJECT'}, {'name': 'body_pr', 'wire': 'body_pr', 'type': 'ptr<ValueTree>', 'offset': 248, 'optional': True, 'bit': 15, 'root': 'OBJECT'}, {'name': 'style', 'wire': 'style', 'type': 'ptr<ValueTree>', 'offset': 256, 'optional': True, 'bit': 16, 'root': 'OBJECT'}, {'name': 'size_pt100', 'wire': 'size_pt', 'type': 'int32', 'offset': 264, 'optional': True, 'bit': 17, 'wire_scale': 100}, {'name': 'color_rgba8', 'wire': 'color', 'type': 'uint32', 'offset': 268, 'optional': True, 'bit': 18}, {'name': 'append', 'wire': 'append', 'type': 'tribool', 'offset': 272, 'optional': True, 'bit': 19}, {'name': 'bold', 'wire': 'bold', 'type': 'tribool', 'offset': 273, 'optional': True, 'bit': 20}, {'name': 'italic', 'wire': 'italic', 'type': 'tribool', 'offset': 274, 'optional': True, 'bit': 21}, {'name': 'strike', 'wire': 'strike', 'type': 'tribool', 'offset': 275, 'optional': True, 'bit': 22}]},
    "CmdDeckReadText": {'c_type': 'openxml_cmd_deck_read_text_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 6, 'bitmap_words': 2, 'abi_min_size': 64, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'query', 'wire': 'query', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 1}, {'name': 'match_case', 'wire': 'match_case', 'type': 'tribool', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'include_tables', 'wire': 'include_tables', 'type': 'tribool', 'offset': 57, 'optional': True, 'bit': 3}]},
    "CmdDeckReplaceText": {'c_type': 'openxml_cmd_deck_replace_text_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 96, 'align': 8, 'tail': 2, 'bitmap_words': 2, 'abi_min_size': 96, 'fields': [{'name': 'old', 'wire': 'old', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'replacement', 'wire': 'new', 'type': 'str', 'offset': 40, 'required': True}, {'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 0}, {'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 1}, {'name': 'expected_count', 'wire': 'expected_count', 'type': 'uint32', 'offset': 88, 'optional': True, 'bit': 2}, {'name': 'match_case', 'wire': 'match_case', 'type': 'tribool', 'offset': 92, 'optional': True, 'bit': 3}, {'name': 'whole_word', 'wire': 'whole_word', 'type': 'tribool', 'offset': 93, 'optional': True, 'bit': 4}]},
    "CmdDeckAddTextBox": {'c_type': 'openxml_cmd_deck_add_text_box_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 296, 'align': 8, 'tail': 5, 'bitmap_words': 3, 'abi_min_size': 296, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 32, 'required': True, 'nonempty': True}, {'name': 'bounds', 'wire': 'bounds', 'type': 'ptr<Bounds>', 'offset': 48, 'optional': True, 'bit': 0}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 2}, {'name': 'paragraphs', 'wire': 'paragraphs', 'type': 'ptr<ValueTree>', 'offset': 88, 'optional': True, 'bit': 3, 'root': 'ARRAY'}, {'name': 'runs', 'wire': 'runs', 'type': 'ptr<ValueTree>', 'offset': 96, 'optional': True, 'bit': 4, 'root': 'ARRAY'}, {'name': 'font', 'wire': 'font', 'type': 'str', 'offset': 104, 'optional': True, 'bit': 5}, {'name': 'east_asia_font', 'wire': 'east_asia_font', 'type': 'str', 'offset': 120, 'optional': True, 'bit': 6}, {'name': 'complex_script_font', 'wire': 'complex_script_font', 'type': 'str', 'offset': 136, 'optional': True, 'bit': 7}, {'name': 'underline', 'wire': 'underline', 'type': 'str', 'offset': 152, 'optional': True, 'bit': 8}, {'name': 'alignment', 'wire': 'alignment', 'type': 'str', 'offset': 168, 'optional': True, 'bit': 9}, {'name': 'vertical_alignment', 'wire': 'vertical_alignment', 'type': 'str', 'offset': 184, 'optional': True, 'bit': 10}, {'name': 'word_wrap', 'wire': 'word_wrap', 'type': 'str', 'offset': 200, 'optional': True, 'bit': 11}, {'name': 'auto_fit', 'wire': 'auto_fit', 'type': 'str', 'offset': 216, 'optional': True, 'bit': 12}, {'name': 'insets', 'wire': 'insets_pt', 'type': 'ptr<ValueTree>', 'offset': 232, 'optional': True, 'bit': 13, 'root': 'OBJECT'}, {'name': 'bullet', 'wire': 'bullet', 'type': 'ptr<ValueTree>', 'offset': 240, 'optional': True, 'bit': 14}, {'name': 'shadow', 'wire': 'shadow', 'type': 'ptr<ValueTree>', 'offset': 248, 'optional': True, 'bit': 15}, {'name': 'text_body', 'wire': 'text_body', 'type': 'ptr<ValueTree>', 'offset': 256, 'optional': True, 'bit': 16, 'root': 'OBJECT'}, {'name': 'body_pr', 'wire': 'body_pr', 'type': 'ptr<ValueTree>', 'offset': 264, 'optional': True, 'bit': 17, 'root': 'OBJECT'}, {'name': 'style', 'wire': 'style', 'type': 'ptr<ValueTree>', 'offset': 272, 'optional': True, 'bit': 18, 'root': 'OBJECT'}, {'name': 'size_pt100', 'wire': 'size_pt', 'type': 'int32', 'offset': 280, 'optional': True, 'bit': 19, 'wire_scale': 100}, {'name': 'color_rgba8', 'wire': 'color', 'type': 'uint32', 'offset': 284, 'optional': True, 'bit': 20}, {'name': 'bold', 'wire': 'bold', 'type': 'tribool', 'offset': 288, 'optional': True, 'bit': 21}, {'name': 'italic', 'wire': 'italic', 'type': 'tribool', 'offset': 289, 'optional': True, 'bit': 22}, {'name': 'strike', 'wire': 'strike', 'type': 'tribool', 'offset': 290, 'optional': True, 'bit': 23}]},
    "CmdDeckFillTemplate": {'c_type': 'openxml_cmd_deck_fill_template_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 40, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 40, 'fields': [{'name': 'data', 'wire': 'data', 'type': 'ptr<ValueTree>', 'offset': 24, 'optional': True, 'bit': 0, 'root': 'OBJECT'}, {'name': 'slides', 'wire': 'slides', 'type': 'ptr<ValueTree>', 'offset': 32, 'optional': True, 'bit': 1, 'nonempty': True, 'root': 'ARRAY'}], 'any_of': ['data', 'slides']},
    "CmdDeckBindSlideData": {'c_type': 'openxml_cmd_deck_bind_slide_data_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 32, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 32, 'fields': [{'name': 'slides', 'wire': 'slides', 'type': 'ptr<ValueTree>', 'offset': 24, 'required': True, 'root': 'ARRAY'}]},
    "CmdDeckSetListStyle": {'c_type': 'openxml_cmd_deck_set_list_style_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 4, 'bitmap_words': 2, 'abi_min_size': 80, 'fields': [{'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'bullet', 'wire': 'bullet', 'type': 'ptr<ValueTree>', 'offset': 40, 'required': True}, {'name': 'paragraph_indices', 'wire': 'paragraph_indices', 'type': 'ptr<ValueTree>', 'offset': 48, 'optional': True, 'bit': 0, 'root': 'ARRAY'}, {'name': 'margin_left_emu', 'wire': 'margin_left_emu', 'type': 'int64', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'first_line_indent_emu', 'wire': 'first_line_indent_emu', 'type': 'int64', 'offset': 64, 'optional': True, 'bit': 2}, {'name': 'level', 'wire': 'level', 'type': 'uint32', 'offset': 72, 'optional': True, 'bit': 3}]},
    "CmdDeckAddShape": {'c_type': 'openxml_cmd_deck_add_shape_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 352, 'align': 8, 'tail': 1, 'bitmap_words': 3, 'abi_min_size': 352, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 32, 'required': True, 'nonempty': True}, {'name': 'preset', 'wire': 'preset', 'type': 'str', 'offset': 48, 'optional': True, 'bit': 0}, {'name': 'bounds', 'wire': 'bounds', 'type': 'ptr<Bounds>', 'offset': 64, 'optional': True, 'bit': 1}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 2}, {'name': 'fill', 'wire': 'fill', 'type': 'ptr<ValueTree>', 'offset': 88, 'optional': True, 'bit': 3}, {'name': 'line', 'wire': 'line', 'type': 'ptr<ValueTree>', 'offset': 96, 'optional': True, 'bit': 4, 'root': 'OBJECT'}, {'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 104, 'optional': True, 'bit': 5}, {'name': 'paragraphs', 'wire': 'paragraphs', 'type': 'ptr<ValueTree>', 'offset': 120, 'optional': True, 'bit': 6, 'root': 'ARRAY'}, {'name': 'runs', 'wire': 'runs', 'type': 'ptr<ValueTree>', 'offset': 128, 'optional': True, 'bit': 7, 'root': 'ARRAY'}, {'name': 'font', 'wire': 'font', 'type': 'str', 'offset': 136, 'optional': True, 'bit': 8}, {'name': 'east_asia_font', 'wire': 'east_asia_font', 'type': 'str', 'offset': 152, 'optional': True, 'bit': 9}, {'name': 'complex_script_font', 'wire': 'complex_script_font', 'type': 'str', 'offset': 168, 'optional': True, 'bit': 10}, {'name': 'underline', 'wire': 'underline', 'type': 'str', 'offset': 184, 'optional': True, 'bit': 11}, {'name': 'alignment', 'wire': 'alignment', 'type': 'str', 'offset': 200, 'optional': True, 'bit': 12}, {'name': 'vertical_alignment', 'wire': 'vertical_alignment', 'type': 'str', 'offset': 216, 'optional': True, 'bit': 13}, {'name': 'word_wrap', 'wire': 'word_wrap', 'type': 'str', 'offset': 232, 'optional': True, 'bit': 14}, {'name': 'auto_fit', 'wire': 'auto_fit', 'type': 'str', 'offset': 248, 'optional': True, 'bit': 15}, {'name': 'insets', 'wire': 'insets_pt', 'type': 'ptr<ValueTree>', 'offset': 264, 'optional': True, 'bit': 16, 'root': 'OBJECT'}, {'name': 'bullet', 'wire': 'bullet', 'type': 'ptr<ValueTree>', 'offset': 272, 'optional': True, 'bit': 17}, {'name': 'shadow', 'wire': 'shadow', 'type': 'ptr<ValueTree>', 'offset': 280, 'optional': True, 'bit': 18}, {'name': 'text_body', 'wire': 'text_body', 'type': 'ptr<ValueTree>', 'offset': 288, 'optional': True, 'bit': 19, 'root': 'OBJECT'}, {'name': 'body_pr', 'wire': 'body_pr', 'type': 'ptr<ValueTree>', 'offset': 296, 'optional': True, 'bit': 20, 'root': 'OBJECT'}, {'name': 'style', 'wire': 'style', 'type': 'ptr<ValueTree>', 'offset': 304, 'optional': True, 'bit': 21, 'root': 'OBJECT'}, {'name': 'corner_radius', 'wire': 'corner_radius', 'type': 'f64', 'offset': 312, 'optional': True, 'bit': 27}, {'name': 'corner_radius_emu', 'wire': 'corner_radius_emu', 'type': 'int64', 'offset': 320, 'optional': True, 'bit': 29}, {'name': 'adjustments', 'wire': 'adjustments', 'type': 'ptr<ValueTree>', 'offset': 328, 'optional': True, 'bit': 30, 'root': 'OBJECT'}, {'name': 'corner_radius_pt100', 'wire': 'corner_radius_pt', 'type': 'int32', 'offset': 336, 'optional': True, 'bit': 28, 'wire_scale': 100}, {'name': 'size_pt100', 'wire': 'size_pt', 'type': 'int32', 'offset': 340, 'optional': True, 'bit': 22, 'wire_scale': 100}, {'name': 'color_rgba8', 'wire': 'color', 'type': 'uint32', 'offset': 344, 'optional': True, 'bit': 23}, {'name': 'bold', 'wire': 'bold', 'type': 'tribool', 'offset': 348, 'optional': True, 'bit': 24}, {'name': 'italic', 'wire': 'italic', 'type': 'tribool', 'offset': 349, 'optional': True, 'bit': 25}, {'name': 'strike', 'wire': 'strike', 'type': 'tribool', 'offset': 350, 'optional': True, 'bit': 26}]},
    "CmdDeckSetShapeFill": {'c_type': 'openxml_cmd_deck_set_shape_fill_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 48, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 48, 'fields': [{'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'fill', 'wire': 'fill', 'type': 'ptr<ValueTree>', 'offset': 40, 'optional': True, 'bit': 0}]},
    "CmdDeckSetShapeShadow": {'c_type': 'openxml_cmd_deck_set_shape_shadow_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 48, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 48, 'fields': [{'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'shadow', 'wire': 'shadow', 'type': 'ptr<ValueTree>', 'offset': 40, 'required': True}]},
    "CmdDeckSetShapeGeometry": {'c_type': 'openxml_cmd_deck_set_shape_geometry_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 6, 'bitmap_words': 2, 'abi_min_size': 64, 'fields': [{'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'bounds', 'wire': 'bounds', 'type': 'ptr<Bounds>', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'rotation', 'wire': 'rotation', 'type': 'f64', 'offset': 48, 'optional': True, 'bit': 1}, {'name': 'flip_h', 'wire': 'flip_h', 'type': 'tribool', 'offset': 56, 'optional': True, 'bit': 2}, {'name': 'flip_v', 'wire': 'flip_v', 'type': 'tribool', 'offset': 57, 'optional': True, 'bit': 3}]},
    "CmdDeckDeleteShape": {'c_type': 'openxml_cmd_deck_delete_shape_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 40, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 40, 'fields': [{'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}]},
    "CmdDeckGroupShapes": {'c_type': 'openxml_cmd_deck_group_shapes_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 72, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 72, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'shapes', 'wire': 'shapes', 'type': 'slice<str>', 'offset': 40, 'required': True}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 0}]},
    "CmdDeckUngroupShape": {'c_type': 'openxml_cmd_deck_ungroup_shape_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}]},
    "CmdDeckAddConnector": {'c_type': 'openxml_cmd_deck_add_connector_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 128, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 128, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'preset', 'wire': 'preset', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'start', 'wire': 'start', 'type': 'ptr<ValueTree>', 'offset': 72, 'required': True, 'root': 'OBJECT'}, {'name': 'end', 'wire': 'end', 'type': 'ptr<ValueTree>', 'offset': 80, 'required': True, 'root': 'OBJECT'}, {'name': 'line', 'wire': 'line', 'type': 'ptr<ValueTree>', 'offset': 88, 'optional': True, 'bit': 2, 'root': 'OBJECT'}, {'name': 'start_arrow', 'wire': 'start_arrow', 'type': 'str', 'offset': 96, 'optional': True, 'bit': 3}, {'name': 'end_arrow', 'wire': 'end_arrow', 'type': 'str', 'offset': 112, 'optional': True, 'bit': 4}]},
    "CmdDeckBindConnector": {'c_type': 'openxml_cmd_deck_bind_connector_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 4, 'bitmap_words': 2, 'abi_min_size': 64, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'start', 'wire': 'start', 'type': 'ptr<ValueTree>', 'offset': 40, 'required': True, 'root': 'OBJECT'}, {'name': 'end', 'wire': 'end', 'type': 'ptr<ValueTree>', 'offset': 48, 'required': True, 'root': 'OBJECT'}, {'name': 'connector_id', 'wire': 'connector', 'type': 'uint32', 'offset': 56, 'required': True, 'bit': 0}]},
    "CmdDeckAlignShapes": {'c_type': 'openxml_cmd_deck_align_shapes_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 88, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 88, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'shapes', 'wire': 'shapes', 'type': 'slice<str>', 'offset': 40, 'required': True}, {'name': 'kind', 'wire': 'kind', 'type': 'str', 'offset': 56, 'required': True, 'nonempty': True}, {'name': 'reference', 'wire': 'reference', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 0}]},
    "CmdDeckSetShapeHyperlink": {'c_type': 'openxml_cmd_deck_set_shape_hyperlink_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 112, 'align': 8, 'tail': 4, 'bitmap_words': 2, 'abi_min_size': 112, 'fields': [{'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'kind', 'wire': 'kind', 'type': 'str', 'offset': 56, 'required': True, 'nonempty': True}, {'name': 'url', 'wire': 'url', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 1}, {'name': 'tooltip', 'wire': 'tooltip', 'type': 'str', 'offset': 88, 'optional': True, 'bit': 2}, {'name': 'target_slide_id', 'wire': 'target_slide_id', 'type': 'uint32', 'offset': 104, 'optional': True, 'bit': 3}]},
    "CmdDeckSetShapeZorder": {'c_type': 'openxml_cmd_deck_set_shape_zorder_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 64, 'fields': [{'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'action', 'wire': 'action', 'type': 'uint8', 'offset': 56, 'required': True, 'bit': 1, 'enum': 'DeckActionSetShapeZorder', 'wire_lower': True}]},
    "CmdDeckSetShapeMetadata": {'c_type': 'openxml_cmd_deck_set_shape_metadata_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 96, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 96, 'fields': [{'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'alt_text', 'wire': 'alt_text', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'title', 'wire': 'title', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 2}, {'name': 'hidden', 'wire': 'hidden', 'type': 'tribool', 'offset': 88, 'optional': True, 'bit': 3}]},
    "CmdDeckAddTable": {'c_type': 'openxml_cmd_deck_add_table_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 80, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'bounds', 'wire': 'bounds', 'type': 'ptr<Bounds>', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'data', 'wire': 'data', 'type': 'ptr<ValueTree>', 'offset': 48, 'required': True, 'root': 'ARRAY'}, {'name': 'style', 'wire': 'style', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'header_row', 'wire': 'header_row', 'type': 'tribool', 'offset': 72, 'optional': True, 'bit': 2}]},
    "CmdDeckUpdateTableCells": {'c_type': 'openxml_cmd_deck_update_table_cells_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 96, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 96, 'fields': [{'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'data', 'wire': 'data', 'type': 'ptr<ValueTree>', 'offset': 40, 'optional': True, 'bit': 0, 'root': 'ARRAY'}, {'name': 'col_widths_emu', 'wire': 'col_widths', 'type': 'slice<int64>', 'offset': 48, 'optional': True, 'bit': 1}, {'name': 'row_heights_emu', 'wire': 'row_heights', 'type': 'slice<int64>', 'offset': 64, 'optional': True, 'bit': 2}, {'name': 'cell_styles', 'wire': 'cell_styles', 'type': 'ptr<ValueTree>', 'offset': 80, 'optional': True, 'bit': 3, 'root': 'ARRAY'}, {'name': 'start_row0', 'wire': 'start_row', 'type': 'uint32', 'offset': 88, 'optional': True, 'bit': 4, 'range': [0, 1048575]}, {'name': 'start_col0', 'wire': 'start_col', 'type': 'uint32', 'offset': 92, 'optional': True, 'bit': 5, 'range': [0, 16383]}], 'any_of': ['data', 'col_widths_emu', 'row_heights_emu', 'cell_styles']},
    "CmdDeckMergeTableCells": {'c_type': 'openxml_cmd_deck_merge_table_cells_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 64, 'fields': [{'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'start_row0', 'wire': 'start_row', 'type': 'uint32', 'offset': 40, 'required': True, 'bit': 0, 'range': [0, 1048575]}, {'name': 'start_col0', 'wire': 'start_col', 'type': 'uint32', 'offset': 44, 'required': True, 'bit': 1, 'range': [0, 16383]}, {'name': 'end_row0', 'wire': 'end_row', 'type': 'uint32', 'offset': 48, 'optional': True, 'bit': 2, 'range': [0, 1048575]}, {'name': 'end_col0', 'wire': 'end_col', 'type': 'uint32', 'offset': 52, 'optional': True, 'bit': 3, 'range': [0, 16383]}, {'name': 'row_span', 'wire': 'row_span', 'type': 'uint32', 'offset': 56, 'optional': True, 'bit': 4, 'range': [1, 1048576]}, {'name': 'col_span', 'wire': 'col_span', 'type': 'uint32', 'offset': 60, 'optional': True, 'bit': 5, 'range': [1, 1048576]}]},
    "CmdDeckInsertTableRows": {'c_type': 'openxml_cmd_deck_insert_table_rows_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 96, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 96, 'fields': [{'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'rows', 'wire': 'rows', 'type': 'ptr<ValueTree>', 'offset': 56, 'required': True, 'root': 'ARRAY'}, {'name': 'height_emu', 'wire': 'height_emu', 'type': 'int64', 'offset': 64, 'optional': True, 'bit': 1}, {'name': 'merge_policy', 'wire': 'merge_policy', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 2}, {'name': 'index_row0', 'wire': 'row', 'type': 'uint32', 'offset': 88, 'required': True, 'bit': 3, 'range': [0, 1048575]}, {'name': 'copy_style_from_row0', 'wire': 'copy_style_from_row', 'type': 'uint32', 'offset': 92, 'optional': True, 'bit': 4, 'range': [0, 1048575]}]},
    "CmdDeckDeleteTableRows": {'c_type': 'openxml_cmd_deck_delete_table_rows_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 80, 'fields': [{'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'merge_policy', 'wire': 'merge_policy', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'index_row0', 'wire': 'row', 'type': 'uint32', 'offset': 72, 'required': True, 'bit': 2, 'range': [0, 1048575]}, {'name': 'count', 'wire': 'count', 'type': 'uint32', 'offset': 76, 'optional': True, 'bit': 3, 'range': [1, 1048576]}]},
    "CmdDeckInsertTableColumns": {'c_type': 'openxml_cmd_deck_insert_table_columns_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 80, 'fields': [{'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'width_emu', 'wire': 'width_emu', 'type': 'int64', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'values', 'wire': 'values', 'type': 'ptr<ValueTree>', 'offset': 64, 'optional': True, 'bit': 2, 'root': 'ARRAY'}, {'name': 'index_col0', 'wire': 'column', 'type': 'uint32', 'offset': 72, 'optional': True, 'bit': 3, 'range': [0, 16383]}, {'name': 'count', 'wire': 'count', 'type': 'uint32', 'offset': 76, 'optional': True, 'bit': 4, 'range': [1, 1048576]}]},
    "CmdDeckDeleteTableColumns": {'c_type': 'openxml_cmd_deck_delete_table_columns_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 64, 'fields': [{'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'index_col0', 'wire': 'column', 'type': 'uint32', 'offset': 56, 'required': True, 'bit': 1, 'range': [0, 16383]}, {'name': 'count', 'wire': 'count', 'type': 'uint32', 'offset': 60, 'optional': True, 'bit': 2, 'range': [1, 1048576]}]},
    "CmdDeckInspectTable": {'c_type': 'openxml_cmd_deck_inspect_table_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}]},
    "CmdDeckAddImage": {'c_type': 'openxml_cmd_deck_add_image_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 128, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 128, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'source_resource', 'wire': 'source', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'fallback_source_resource', 'wire': 'fallback_source', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 0}, {'name': 'svg_source_resource', 'wire': 'svg_source', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 1}, {'name': 'bounds', 'wire': 'bounds', 'type': 'ptr<Bounds>', 'offset': 88, 'required': True}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 96, 'optional': True, 'bit': 2}, {'name': 'alt_text', 'wire': 'alt_text', 'type': 'str', 'offset': 112, 'optional': True, 'bit': 3}]},
    "CmdDeckReplaceImage": {'c_type': 'openxml_cmd_deck_replace_image_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 72, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 72, 'fields': [{'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'source_resource', 'wire': 'source', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'fit', 'wire': 'fit', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 0}]},
    "CmdDeckSetImageCrop": {'c_type': 'openxml_cmd_deck_set_image_crop_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 72, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 72, 'fields': [{'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'left_pct100k', 'wire': 'left_pct', 'type': 'int32', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'top_pct100k', 'wire': 'top_pct', 'type': 'int32', 'offset': 60, 'optional': True, 'bit': 2}, {'name': 'right_pct100k', 'wire': 'right_pct', 'type': 'int32', 'offset': 64, 'optional': True, 'bit': 3}, {'name': 'bottom_pct100k', 'wire': 'bottom_pct', 'type': 'int32', 'offset': 68, 'optional': True, 'bit': 4}]},
    "CmdDeckExtractImages": {'c_type': 'openxml_cmd_deck_extract_images_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 48, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 48, 'fields': [{'name': 'image_id', 'wire': 'image_id', 'type': 'str', 'offset': 24, 'optional': True, 'bit': 0}, {'name': 'action', 'wire': 'action', 'type': 'uint8', 'offset': 40, 'optional': True, 'bit': 1, 'enum': 'DeckActionExtractImages', 'wire_lower': True}]},
    "CmdDeckAddOleObject": {'c_type': 'openxml_cmd_deck_add_ole_object_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 160, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 160, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'data', 'wire': 'data_base64', 'type': 'slice<uint8>', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'path', 'wire': 'path', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1, 'nonempty': True}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 2}, {'name': 'prog_id', 'wire': 'prog_id', 'type': 'str', 'offset': 88, 'optional': True, 'bit': 3}, {'name': 'extension', 'wire': 'extension', 'type': 'str', 'offset': 104, 'optional': True, 'bit': 4}, {'name': 'content_type', 'wire': 'content_type', 'type': 'str', 'offset': 120, 'optional': True, 'bit': 5}, {'name': 'bounds', 'wire': 'bounds', 'type': 'ptr<Bounds>', 'offset': 136, 'optional': True, 'bit': 6}, {'name': 'icon_source', 'wire': 'icon_source', 'type': 'ptr<ValueTree>', 'offset': 144, 'optional': True, 'bit': 7, 'root': 'OBJECT'}, {'name': 'show_as_icon', 'wire': 'show_as_icon', 'type': 'tribool', 'offset': 152, 'optional': True, 'bit': 8}], 'one_of': ['data', 'path']},
    "CmdDeckAddChart": {'c_type': 'openxml_cmd_deck_add_chart_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 144, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 144, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'bounds', 'wire': 'bounds', 'type': 'ptr<Bounds>', 'offset': 40, 'required': True}, {'name': 'chart_type', 'wire': 'chart_type', 'type': 'str', 'offset': 48, 'required': True, 'nonempty': True}, {'name': 'categories', 'wire': 'categories', 'type': 'slice<str>', 'offset': 64, 'required': True}, {'name': 'series', 'wire': 'series', 'type': 'ptr<ValueTree>', 'offset': 80, 'required': True, 'root': 'ARRAY'}, {'name': 'title', 'wire': 'title', 'type': 'str', 'offset': 88, 'optional': True, 'bit': 0}, {'name': 'legend', 'wire': 'legend', 'type': 'ptr<ValueTree>', 'offset': 104, 'optional': True, 'bit': 1}, {'name': 'data_labels', 'wire': 'data_labels', 'type': 'ptr<ValueTree>', 'offset': 112, 'optional': True, 'bit': 2, 'root': 'OBJECT'}, {'name': 'value_axis', 'wire': 'value_axis', 'type': 'ptr<ValueTree>', 'offset': 120, 'optional': True, 'bit': 3, 'root': 'OBJECT'}, {'name': 'category_axis', 'wire': 'category_axis', 'type': 'ptr<ValueTree>', 'offset': 128, 'optional': True, 'bit': 4, 'root': 'OBJECT'}, {'name': 'title_overlay', 'wire': 'title_overlay', 'type': 'tribool', 'offset': 136, 'optional': True, 'bit': 5}]},
    "CmdDeckUpdateChartData": {'c_type': 'openxml_cmd_deck_update_chart_data_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 120, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 120, 'fields': [{'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'categories', 'wire': 'categories', 'type': 'slice<str>', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'series', 'wire': 'series', 'type': 'ptr<ValueTree>', 'offset': 56, 'optional': True, 'bit': 1, 'root': 'ARRAY'}, {'name': 'title', 'wire': 'title', 'type': 'str', 'offset': 64, 'optional': True, 'bit': 2}, {'name': 'legend', 'wire': 'legend', 'type': 'ptr<ValueTree>', 'offset': 80, 'optional': True, 'bit': 3}, {'name': 'data_labels', 'wire': 'data_labels', 'type': 'ptr<ValueTree>', 'offset': 88, 'optional': True, 'bit': 4, 'root': 'OBJECT'}, {'name': 'value_axis', 'wire': 'value_axis', 'type': 'ptr<ValueTree>', 'offset': 96, 'optional': True, 'bit': 5, 'root': 'OBJECT'}, {'name': 'category_axis', 'wire': 'category_axis', 'type': 'ptr<ValueTree>', 'offset': 104, 'optional': True, 'bit': 6, 'root': 'OBJECT'}, {'name': 'title_overlay', 'wire': 'title_overlay', 'type': 'tribool', 'offset': 112, 'optional': True, 'bit': 7}]},
    "CmdDeckInspectChart": {'c_type': 'openxml_cmd_deck_inspect_chart_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}]},
    "CmdDeckInspectSmartArt": {'c_type': 'openxml_cmd_deck_inspect_smart_art_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}]},
    "CmdDeckEditSmartArt": {'c_type': 'openxml_cmd_deck_edit_smart_art_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 184, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 184, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'node_id', 'wire': 'node_id', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'parent_id', 'wire': 'parent_id', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 2}, {'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 88, 'optional': True, 'bit': 3}, {'name': 'fill_hex', 'wire': 'fill_color', 'type': 'str', 'offset': 104, 'optional': True, 'bit': 4}, {'name': 'line_hex', 'wire': 'line_color', 'type': 'str', 'offset': 120, 'optional': True, 'bit': 5}, {'name': 'text_hex', 'wire': 'text_color', 'type': 'str', 'offset': 136, 'optional': True, 'bit': 6}, {'name': 'layout_kind', 'wire': 'layout_kind', 'type': 'str', 'offset': 152, 'optional': True, 'bit': 7}, {'name': 'bounds', 'wire': 'bounds', 'type': 'ptr<Bounds>', 'offset': 168, 'optional': True, 'bit': 8}, {'name': 'insert_index', 'wire': 'index', 'type': 'int32', 'offset': 176, 'optional': True, 'bit': 9}, {'name': 'action', 'wire': 'action', 'type': 'uint8', 'offset': 180, 'required': True, 'bit': 10, 'enum': 'DeckActionEditSmartArt', 'wire_lower': True}, {'name': 'delete_subtree', 'wire': 'delete_subtree', 'type': 'tribool', 'offset': 181, 'optional': True, 'bit': 11}, {'name': 'reserved', 'wire': 'reserved', 'type': 'uint16', 'offset': 182, 'must_be_zero': True}]},
    "CmdDeckAddAvMedia": {'c_type': 'openxml_cmd_deck_add_av_media_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 176, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 176, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'data', 'wire': 'data_base64', 'type': 'slice<uint8>', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'path', 'wire': 'path', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1, 'nonempty': True}, {'name': 'poster_source_resource', 'wire': 'poster_source', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 2}, {'name': 'extension', 'wire': 'extension', 'type': 'str', 'offset': 88, 'optional': True, 'bit': 3}, {'name': 'content_type', 'wire': 'content_type', 'type': 'str', 'offset': 104, 'optional': True, 'bit': 4}, {'name': 'name', 'wire': 'name', 'type': 'str', 'offset': 120, 'optional': True, 'bit': 5}, {'name': 'alt_text', 'wire': 'alt_text', 'type': 'str', 'offset': 136, 'optional': True, 'bit': 6}, {'name': 'bounds', 'wire': 'bounds', 'type': 'ptr<Bounds>', 'offset': 152, 'optional': True, 'bit': 7}, {'name': 'volume_pct100k', 'wire': 'volume_pct', 'type': 'int32', 'offset': 160, 'optional': True, 'bit': 8}, {'name': 'reserved0', 'wire': 'reserved0', 'type': 'uint32', 'offset': 164, 'must_be_zero': True}, {'name': 'media_kind', 'wire': 'media_kind', 'type': 'uint8', 'offset': 168, 'required': True, 'bit': 9, 'enum': 'DeckAvMediaKind', 'wire_lower': True}, {'name': 'auto_play', 'wire': 'auto_play', 'type': 'tribool', 'offset': 169, 'optional': True, 'bit': 10}, {'name': 'loop', 'wire': 'loop', 'type': 'tribool', 'offset': 170, 'optional': True, 'bit': 11}, {'name': 'muted', 'wire': 'muted', 'type': 'tribool', 'offset': 171, 'optional': True, 'bit': 12}, {'name': 'full_screen', 'wire': 'full_screen', 'type': 'tribool', 'offset': 172, 'optional': True, 'bit': 13}, {'name': 'show_when_stopped', 'wire': 'show_when_stopped', 'type': 'tribool', 'offset': 173, 'optional': True, 'bit': 14}, {'name': 'reserved', 'wire': 'reserved', 'type': 'uint16', 'offset': 174, 'must_be_zero': True}], 'one_of': ['data', 'path']},
    "CmdDeckManageSlideNotes": {'c_type': 'openxml_cmd_deck_manage_slide_notes_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 64, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'action', 'wire': 'action', 'type': 'uint8', 'offset': 56, 'optional': True, 'bit': 1, 'enum': 'DeckActionManageSlideNotes', 'wire_lower': True}]},
    "CmdDeckSetTransition": {'c_type': 'openxml_cmd_deck_set_transition_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 96, 'align': 8, 'tail': 4, 'bitmap_words': 2, 'abi_min_size': 96, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'kind', 'wire': 'kind', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'speed', 'wire': 'speed', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 0}, {'name': 'direction', 'wire': 'direction', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 1}, {'name': 'duration_ms', 'wire': 'duration_ms', 'type': 'uint32', 'offset': 88, 'optional': True, 'bit': 2}]},
    "CmdDeckAddAnimation": {'c_type': 'openxml_cmd_deck_add_animation_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 112, 'align': 8, 'tail': 4, 'bitmap_words': 2, 'abi_min_size': 112, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'category', 'wire': 'category', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 0}, {'name': 'effect', 'wire': 'effect', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 1}, {'name': 'trigger', 'wire': 'trigger', 'type': 'str', 'offset': 88, 'optional': True, 'bit': 2}, {'name': 'duration_ms', 'wire': 'duration_ms', 'type': 'uint32', 'offset': 104, 'optional': True, 'bit': 3}]},
    "CmdDeckManageComments": {'c_type': 'openxml_cmd_deck_manage_comments_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 152, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 152, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'text', 'wire': 'text', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'author', 'wire': 'author', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'initials', 'wire': 'initials', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 2}, {'name': 'timestamp_utc', 'wire': 'timestamp_utc', 'type': 'str', 'offset': 88, 'optional': True, 'bit': 3}, {'name': 'parent_comment_id', 'wire': 'parent_comment_id', 'type': 'str', 'offset': 104, 'optional': True, 'bit': 4}, {'name': 'comment_id', 'wire': 'comment_id', 'type': 'str', 'offset': 120, 'optional': True, 'bit': 5}, {'name': 'x', 'wire': 'x', 'type': 'uint32', 'offset': 136, 'optional': True, 'bit': 6}, {'name': 'y', 'wire': 'y', 'type': 'uint32', 'offset': 140, 'optional': True, 'bit': 7}, {'name': 'action', 'wire': 'action', 'type': 'uint8', 'offset': 144, 'optional': True, 'bit': 8, 'enum': 'DeckActionManageComments', 'wire_lower': True}]},
    "CmdDeckInspectAnimations": {'c_type': 'openxml_cmd_deck_inspect_animations_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}]},
    "CmdDeckRemoveAnimation": {'c_type': 'openxml_cmd_deck_remove_animation_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 64, 'fields': [{'name': 'slide_locator', 'wire': 'slide', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'shape_locator', 'wire': 'shape', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0}, {'name': 'node_id', 'wire': 'node_id', 'type': 'uint32', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'clear_all', 'wire': 'clear_all', 'type': 'tribool', 'offset': 60, 'optional': True, 'bit': 2}, {'name': 'remove_transition', 'wire': 'remove_transition', 'type': 'tribool', 'offset': 61, 'optional': True, 'bit': 3}, {'name': 'reserved', 'wire': 'reserved', 'type': 'uint16', 'offset': 62, 'must_be_zero': True}], 'any_of': ['shape_locator', 'node_id', 'clear_all', 'remove_transition']},
    "CmdPackageOpenFlatOpc": {'c_type': 'openxml_cmd_package_open_flat_opc_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 48, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 48, 'fields': [{'name': 'xml', 'wire': 'xml', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'session', 'wire': 'session', 'type': 'uint8', 'offset': 40, 'required': True, 'bit': 0, 'enum': 'Session'}]},
    "CmdPackageSaveFlatOpc": {'c_type': 'openxml_cmd_package_save_flat_opc_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 24, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 24, 'fields': []},
    "CmdWordReplaceTextboxText": {'c_type': 'openxml_cmd_word_replace_textbox_text_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 80, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 80, 'fields': [{'name': 'shape_locator', 'wire': 'shape_locator', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'old', 'wire': 'old', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'replacement', 'wire': 'replacement', 'type': 'str', 'offset': 56, 'required': True}, {'name': 'match_case', 'wire': 'match_case', 'type': 'tribool', 'offset': 72, 'optional': True, 'bit': 0}]},
    "CmdWordAddDocumentTask": {'c_type': 'openxml_cmd_word_add_document_task_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 72, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 72, 'fields': [{'name': 'comment_id', 'wire': 'comment_id', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'assignee', 'wire': 'assignee', 'type': 'str', 'offset': 40, 'required': True, 'nonempty': True}, {'name': 'due_utc', 'wire': 'due_utc', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 0, 'nonempty': True}]},
    "CmdWordUpdateDocumentTask": {'c_type': 'openxml_cmd_word_update_document_task_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 7, 'bitmap_words': 2, 'abi_min_size': 64, 'fields': [{'name': 'task_id', 'wire': 'task_id', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'assignee', 'wire': 'assignee', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0, 'nonempty': True}, {'name': 'done', 'wire': 'done', 'type': 'tribool', 'offset': 56, 'required': True}]},
    "CmdWordInsertDrawingTree": {'c_type': 'openxml_cmd_word_insert_drawing_tree_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 56, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 56, 'fields': [{'name': 'anchor_locator', 'wire': 'anchor_locator', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'drawing', 'wire': 'drawing', 'type': 'ptr<ValueTree>', 'offset': 40, 'required': True, 'root': 'OBJECT'}, {'name': 'bounds', 'wire': 'bounds', 'type': 'ptr<Bounds>', 'offset': 48, 'optional': True, 'bit': 0}]},
    "CmdWordFormatDrawing": {'c_type': 'openxml_cmd_word_format_drawing_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 128, 'align': 8, 'tail': 4, 'bitmap_words': 2, 'abi_min_size': 128, 'fields': [{'name': 'shape_locator', 'wire': 'shape_locator', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'dash', 'wire': 'dash', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0, 'nonempty': True}, {'name': 'line_cap', 'wire': 'line_cap', 'type': 'str', 'offset': 56, 'optional': True, 'bit': 1, 'nonempty': True}, {'name': 'start_arrow', 'wire': 'start_arrow', 'type': 'str', 'offset': 72, 'optional': True, 'bit': 2, 'nonempty': True}, {'name': 'end_arrow', 'wire': 'end_arrow', 'type': 'str', 'offset': 88, 'optional': True, 'bit': 3, 'nonempty': True}, {'name': 'alignment', 'wire': 'alignment', 'type': 'str', 'offset': 104, 'optional': True, 'bit': 4, 'nonempty': True}, {'name': 'opacity_pct100k', 'wire': 'opacity_pct100k', 'type': 'int32', 'offset': 120, 'optional': True, 'bit': 5, 'range': [0, 100000]}]},
    "CmdWordInspectOmml": {'c_type': 'openxml_cmd_word_inspect_omml_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 40, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 40, 'fields': [{'name': 'anchor_locator', 'wire': 'anchor_locator', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}]},
    "CmdWordReadStory": {'c_type': 'openxml_cmd_word_read_story_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 72, 'align': 8, 'tail': 4, 'bitmap_words': 2, 'abi_min_size': 72, 'fields': [{'name': 'story', 'wire': 'story', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'part_uri', 'wire': 'part_uri', 'type': 'str', 'offset': 40, 'optional': True, 'bit': 0, 'nonempty': True}, {'name': 'offset', 'wire': 'offset', 'type': 'uint64', 'offset': 56, 'optional': True, 'bit': 1}, {'name': 'limit', 'wire': 'limit', 'type': 'uint32', 'offset': 64, 'optional': True, 'bit': 2}]},
    "CmdDeckReadSlide": {'c_type': 'openxml_cmd_deck_read_slide_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 32, 'align': 8, 'tail': 3, 'bitmap_words': 2, 'abi_min_size': 32, 'fields': [{'name': 'slide_index0', 'wire': 'slide_index0', 'type': 'uint32', 'offset': 24, 'required': True, 'bit': 0}, {'name': 'include_notes', 'wire': 'include_notes', 'type': 'tribool', 'offset': 28, 'optional': True, 'bit': 1}]},
    "CmdPackagePatchIntent": {'c_type': 'openxml_cmd_package_patch_intent_t', 'kind': 'extensible_struct', 'extensible': True, 'size': 64, 'align': 8, 'tail': 0, 'bitmap_words': 2, 'abi_min_size': 64, 'fields': [{'name': 'host_token', 'wire': 'host_token', 'type': 'str', 'offset': 24, 'required': True, 'nonempty': True}, {'name': 'expected_revision', 'wire': 'expected_revision', 'type': 'uint64', 'offset': 40, 'required': True, 'bit': 0}, {'name': 'selection_hash', 'wire': 'selection_hash', 'type': 'str', 'offset': 48, 'required': True, 'nonempty': True}]},
}

OPERATIONS: dict[int, dict[str, Any]] = {
    0x01010001: {'op_id': 16842753, 'macro': 'OPENXML_OP_WORD_STYLES_INSPECT', 'op_key': 'word.styles.inspect', 'domain': 'word', 'partition': 'word.styles', 'legacy_name': 'word.op:inspect_styles', 'wire_name': 'word.styles.inspect', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdWordInspectStyle', 'request_c_type': 'openxml_cmd_word_inspect_style_t', 'request_min_size': 48, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResolvedRunStyle'},
    0x01010002: {'op_id': 16842754, 'macro': 'OPENXML_OP_WORD_STYLES_DEFINE_STYLE', 'op_key': 'word.styles.define_style', 'domain': 'word', 'partition': 'word.styles', 'legacy_name': 'word.op:define_style', 'wire_name': 'word.define_style', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordDefineStyle', 'request_c_type': 'openxml_cmd_word_define_style_t', 'request_min_size': 320, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01010003: {'op_id': 16842755, 'macro': 'OPENXML_OP_WORD_STYLES_INSPECT_NUMBERING', 'op_key': 'word.styles.inspect_numbering', 'domain': 'word', 'partition': 'word.styles', 'legacy_name': 'word.op:inspect_numbering', 'wire_name': 'word.inspect_numbering', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdWordInspectNumbering', 'request_c_type': 'openxml_cmd_word_inspect_numbering_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x01010004: {'op_id': 16842756, 'macro': 'OPENXML_OP_WORD_STYLES_SET_PARAGRAPH_NUMBERING', 'op_key': 'word.styles.set_paragraph_numbering', 'domain': 'word', 'partition': 'word.styles', 'legacy_name': 'word.op:set_paragraph_numbering', 'wire_name': 'word.set_paragraph_numbering', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordSetParagraphNumbering', 'request_c_type': 'openxml_cmd_word_set_paragraph_numbering_t', 'request_min_size': 88, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01010005: {'op_id': 16842757, 'macro': 'OPENXML_OP_WORD_STYLES_LIST_FIELDS', 'op_key': 'word.styles.list_fields', 'domain': 'word', 'partition': 'word.styles', 'legacy_name': 'word.op:list_fields', 'wire_name': 'word.list_fields', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdWordListFields', 'request_c_type': 'openxml_cmd_word_list_fields_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x01010006: {'op_id': 16842758, 'macro': 'OPENXML_OP_WORD_STYLES_MOVE_FIELD', 'op_key': 'word.styles.move_field', 'domain': 'word', 'partition': 'word.styles', 'legacy_name': 'word.op:move_field', 'wire_name': 'word.move_field', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordMoveField', 'request_c_type': 'openxml_cmd_word_move_field_t', 'request_min_size': 96, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01010007: {'op_id': 16842759, 'macro': 'OPENXML_OP_WORD_STYLES_UPDATE_FIELD', 'op_key': 'word.styles.update_field', 'domain': 'word', 'partition': 'word.styles', 'legacy_name': 'word.op:update_field', 'wire_name': 'word.update_field', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordUpdateField', 'request_c_type': 'openxml_cmd_word_update_field_t', 'request_min_size': 128, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01010008: {'op_id': 16842760, 'macro': 'OPENXML_OP_WORD_STYLES_VALIDATE_REFERENCES', 'op_key': 'word.styles.validate_references', 'domain': 'word', 'partition': 'word.styles', 'legacy_name': 'word.op:validate_references', 'wire_name': 'word.validate_references', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdWordValidateReferences', 'request_c_type': 'openxml_cmd_word_validate_references_t', 'request_min_size': 32, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x01010009: {'op_id': 16842761, 'macro': 'OPENXML_OP_WORD_STYLES_ADD_TOC', 'op_key': 'word.styles.add_toc', 'domain': 'word', 'partition': 'word.styles', 'legacy_name': 'word.op:add_toc', 'wire_name': 'word.add_toc', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordAddToc', 'request_c_type': 'openxml_cmd_word_add_toc_t', 'request_min_size': 136, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x0101000A: {'op_id': 16842762, 'macro': 'OPENXML_OP_WORD_STYLES_ADD_FOOTNOTE', 'op_key': 'word.styles.add_footnote', 'domain': 'word', 'partition': 'word.styles', 'legacy_name': 'word.op:add_footnote', 'wire_name': 'word.add_footnote', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordAddFootnote', 'request_c_type': 'openxml_cmd_word_add_footnote_t', 'request_min_size': 72, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x0101000B: {'op_id': 16842763, 'macro': 'OPENXML_OP_WORD_STYLES_ADD_CAPTION', 'op_key': 'word.styles.add_caption', 'domain': 'word', 'partition': 'word.styles', 'legacy_name': 'word.op:add_caption', 'wire_name': 'word.add_caption', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordAddCaption', 'request_c_type': 'openxml_cmd_word_add_caption_t', 'request_min_size': 96, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x0101000C: {'op_id': 16842764, 'macro': 'OPENXML_OP_WORD_STYLES_INSPECT_NOTES', 'op_key': 'word.styles.inspect_notes', 'domain': 'word', 'partition': 'word.styles', 'legacy_name': '', 'wire_name': 'word.inspect_notes', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdWordInspectNotes', 'request_c_type': 'openxml_cmd_word_inspect_notes_t', 'request_min_size': 48, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x0101000D: {'op_id': 16842765, 'macro': 'OPENXML_OP_WORD_STYLES_MANAGE_NOTES', 'op_key': 'word.styles.manage_notes', 'domain': 'word', 'partition': 'word.styles', 'legacy_name': '', 'wire_name': 'word.manage_notes', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordManageNotes', 'request_c_type': 'openxml_cmd_word_manage_notes_t', 'request_min_size': 96, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01020001: {'op_id': 16908289, 'macro': 'OPENXML_OP_WORD_TEXT_ADD_PARAGRAPH', 'op_key': 'word.text.add_paragraph', 'domain': 'word', 'partition': 'word.text', 'legacy_name': 'word.op:add_paragraph', 'wire_name': 'word.add_paragraph', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordAddParagraph', 'request_c_type': 'openxml_cmd_word_add_paragraph_t', 'request_min_size': 128, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01020002: {'op_id': 16908290, 'macro': 'OPENXML_OP_WORD_TEXT_ADD_HEADING', 'op_key': 'word.text.add_heading', 'domain': 'word', 'partition': 'word.text', 'legacy_name': 'word.op:add_heading', 'wire_name': 'word.add_heading', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordAddHeading', 'request_c_type': 'openxml_cmd_word_add_heading_t', 'request_min_size': 88, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01020003: {'op_id': 16908291, 'macro': 'OPENXML_OP_WORD_TEXT_SET_TEXT', 'op_key': 'word.text.set_text', 'domain': 'word', 'partition': 'word.text', 'legacy_name': 'word.op:set_text', 'wire_name': 'word.set_text', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordSetText', 'request_c_type': 'openxml_cmd_word_set_text_t', 'request_min_size': 120, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01020004: {'op_id': 16908292, 'macro': 'OPENXML_OP_WORD_TEXT_REPLACE_TEXT', 'op_key': 'word.text.replace_text', 'domain': 'word', 'partition': 'word.text', 'legacy_name': 'word.op:replace_text', 'wire_name': 'word.replace_text', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordReplaceText', 'request_c_type': 'openxml_cmd_word_replace_text_t', 'request_min_size': 128, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01020005: {'op_id': 16908293, 'macro': 'OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE', 'op_key': 'word.text.format_text_range', 'domain': 'word', 'partition': 'word.text', 'legacy_name': 'word.op:format_text_range', 'wire_name': 'word.format_text_range', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordFormatTextRange', 'request_c_type': 'openxml_cmd_word_format_text_range_t', 'request_min_size': 232, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01020006: {'op_id': 16908294, 'macro': 'OPENXML_OP_WORD_TEXT_APPLY_STYLE', 'op_key': 'word.text.apply_style', 'domain': 'word', 'partition': 'word.text', 'legacy_name': 'word.op:apply_style', 'wire_name': 'word.apply_style', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordApplyStyle', 'request_c_type': 'openxml_cmd_word_apply_style_t', 'request_min_size': 80, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01020007: {'op_id': 16908295, 'macro': 'OPENXML_OP_WORD_TEXT_ADD_LIST', 'op_key': 'word.text.add_list', 'domain': 'word', 'partition': 'word.text', 'legacy_name': 'word.op:add_list', 'wire_name': 'word.add_list', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordAddList', 'request_c_type': 'openxml_cmd_word_add_list_t', 'request_min_size': 104, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01020008: {'op_id': 16908296, 'macro': 'OPENXML_OP_WORD_TEXT_ADD_MARKDOWN', 'op_key': 'word.text.add_markdown', 'domain': 'word', 'partition': 'word.text', 'legacy_name': 'word.op:add_markdown', 'wire_name': 'word.add_markdown', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordAddMarkdown', 'request_c_type': 'openxml_cmd_word_add_markdown_t', 'request_min_size': 80, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01020009: {'op_id': 16908297, 'macro': 'OPENXML_OP_WORD_TEXT_INSPECT_TEXT', 'op_key': 'word.text.inspect_text', 'domain': 'word', 'partition': 'word.text', 'legacy_name': 'word.op:inspect_text', 'wire_name': 'word.inspect_text', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdWordInspectText', 'request_c_type': 'openxml_cmd_word_inspect_text_t', 'request_min_size': 72, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x0102000A: {'op_id': 16908298, 'macro': 'OPENXML_OP_WORD_TEXT_MANAGE_HYPERLINKS', 'op_key': 'word.text.manage_hyperlinks', 'domain': 'word', 'partition': 'word.text', 'legacy_name': 'word.op:manage_hyperlinks', 'wire_name': 'word.manage_hyperlinks', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordManageHyperlinks', 'request_c_type': 'openxml_cmd_word_manage_hyperlinks_t', 'request_min_size': 112, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x0102000B: {'op_id': 16908299, 'macro': 'OPENXML_OP_WORD_TEXT_REPLACE_TEXTBOX_TEXT', 'op_key': 'word.text.replace_textbox_text', 'domain': 'word', 'partition': 'word.text', 'legacy_name': '', 'wire_name': 'word.replace_textbox_text', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordReplaceTextboxText', 'request_c_type': 'openxml_cmd_word_replace_textbox_text_t', 'request_min_size': 80, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01030001: {'op_id': 16973825, 'macro': 'OPENXML_OP_WORD_TABLES_ADD_TABLE', 'op_key': 'word.tables.add_table', 'domain': 'word', 'partition': 'word.tables', 'legacy_name': 'word.op:add_table', 'wire_name': 'word.add_table', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordAddTable', 'request_c_type': 'openxml_cmd_word_add_table_t', 'request_min_size': 200, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01030002: {'op_id': 16973826, 'macro': 'OPENXML_OP_WORD_TABLES_INSPECT_TABLE', 'op_key': 'word.tables.inspect_table', 'domain': 'word', 'partition': 'word.tables', 'legacy_name': 'word.op:inspect_table', 'wire_name': 'word.inspect_table', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdWordInspectTable', 'request_c_type': 'openxml_cmd_word_inspect_table_t', 'request_min_size': 40, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x01030003: {'op_id': 16973827, 'macro': 'OPENXML_OP_WORD_TABLES_UPDATE_TABLE_CELLS', 'op_key': 'word.tables.update_table_cells', 'domain': 'word', 'partition': 'word.tables', 'legacy_name': 'word.op:update_table_cells', 'wire_name': 'word.update_table_cells', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordUpdateTableCells', 'request_c_type': 'openxml_cmd_word_update_table_cells_t', 'request_min_size': 80, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01030004: {'op_id': 16973828, 'macro': 'OPENXML_OP_WORD_TABLE_INSERT_COLUMNS', 'op_key': 'word.table.insert_columns', 'domain': 'word', 'partition': 'word.tables', 'legacy_name': 'word.op:insert_table_columns', 'wire_name': 'word.insert_table_columns', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordInsertColumns', 'request_c_type': 'openxml_cmd_word_insert_columns_t', 'request_min_size': 96, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01030005: {'op_id': 16973829, 'macro': 'OPENXML_OP_WORD_TABLES_INSERT_TABLE_ROWS', 'op_key': 'word.tables.insert_table_rows', 'domain': 'word', 'partition': 'word.tables', 'legacy_name': 'word.op:insert_table_rows', 'wire_name': 'word.insert_table_rows', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordInsertTableRows', 'request_c_type': 'openxml_cmd_word_insert_table_rows_t', 'request_min_size': 80, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01030006: {'op_id': 16973830, 'macro': 'OPENXML_OP_WORD_TABLES_DELETE_TABLE_ROWS', 'op_key': 'word.tables.delete_table_rows', 'domain': 'word', 'partition': 'word.tables', 'legacy_name': 'word.op:delete_table_rows', 'wire_name': 'word.delete_table_rows', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordDeleteTableRows', 'request_c_type': 'openxml_cmd_word_delete_table_rows_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01030007: {'op_id': 16973831, 'macro': 'OPENXML_OP_WORD_TABLES_DELETE_TABLE_COLUMNS', 'op_key': 'word.tables.delete_table_columns', 'domain': 'word', 'partition': 'word.tables', 'legacy_name': 'word.op:delete_table_columns', 'wire_name': 'word.delete_table_columns', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordDeleteTableColumns', 'request_c_type': 'openxml_cmd_word_delete_table_columns_t', 'request_min_size': 48, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01030008: {'op_id': 16973832, 'macro': 'OPENXML_OP_WORD_TABLES_MERGE_TABLE_CELLS', 'op_key': 'word.tables.merge_table_cells', 'domain': 'word', 'partition': 'word.tables', 'legacy_name': 'word.op:merge_table_cells', 'wire_name': 'word.merge_table_cells', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordMergeTableCells', 'request_c_type': 'openxml_cmd_word_merge_table_cells_t', 'request_min_size': 64, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01030009: {'op_id': 16973833, 'macro': 'OPENXML_OP_WORD_TABLES_SPLIT_TABLE_CELL', 'op_key': 'word.tables.split_table_cell', 'domain': 'word', 'partition': 'word.tables', 'legacy_name': '', 'wire_name': 'word.split_table_cell', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordSplitTableCell', 'request_c_type': 'openxml_cmd_word_split_table_cell_t', 'request_min_size': 64, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01040001: {'op_id': 17039361, 'macro': 'OPENXML_OP_WORD_LAYOUT_SET_HEADER_FOOTER', 'op_key': 'word.layout.set_header_footer', 'domain': 'word', 'partition': 'word.layout', 'legacy_name': 'word.op:set_header_footer', 'wire_name': 'word.set_header_footer', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordSetHeaderFooter', 'request_c_type': 'openxml_cmd_word_set_header_footer_t', 'request_min_size': 64, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01040002: {'op_id': 17039362, 'macro': 'OPENXML_OP_WORD_LAYOUT_CONFIGURE_SECTION', 'op_key': 'word.layout.configure_section', 'domain': 'word', 'partition': 'word.layout', 'legacy_name': 'word.op:configure_section', 'wire_name': 'word.configure_section', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordConfigureSection', 'request_c_type': 'openxml_cmd_word_configure_section_t', 'request_min_size': 112, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01040003: {'op_id': 17039363, 'macro': 'OPENXML_OP_WORD_LAYOUT_ADD_PAGE_BREAK', 'op_key': 'word.layout.add_page_break', 'domain': 'word', 'partition': 'word.layout', 'legacy_name': 'word.op:add_page_break', 'wire_name': 'word.add_page_break', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordAddPageBreak', 'request_c_type': 'openxml_cmd_word_add_page_break_t', 'request_min_size': 72, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01040004: {'op_id': 17039364, 'macro': 'OPENXML_OP_WORD_LAYOUT_ADD_WATERMARK', 'op_key': 'word.layout.add_watermark', 'domain': 'word', 'partition': 'word.layout', 'legacy_name': 'word.op:add_watermark', 'wire_name': 'word.add_watermark', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordAddWatermark', 'request_c_type': 'openxml_cmd_word_add_watermark_t', 'request_min_size': 112, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01040005: {'op_id': 17039365, 'macro': 'OPENXML_OP_WORD_LAYOUT_INSPECT_LAYOUT', 'op_key': 'word.layout.inspect_layout', 'domain': 'word', 'partition': 'word.layout', 'legacy_name': 'word.op:inspect_layout', 'wire_name': 'word.inspect_layout', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdWordInspectLayout', 'request_c_type': 'openxml_cmd_word_inspect_layout_t', 'request_min_size': 32, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x01050001: {'op_id': 17104897, 'macro': 'OPENXML_OP_WORD_MEDIA_ADD_IMAGE', 'op_key': 'word.media.add_image', 'domain': 'word', 'partition': 'word.media', 'legacy_name': 'word.op:add_image', 'wire_name': 'word.add_image', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordAddImage', 'request_c_type': 'openxml_cmd_word_add_image_t', 'request_min_size': 160, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01050002: {'op_id': 17104898, 'macro': 'OPENXML_OP_WORD_MEDIA_EXTRACT_IMAGES', 'op_key': 'word.media.extract_images', 'domain': 'word', 'partition': 'word.media', 'legacy_name': 'word.op:extract_images', 'wire_name': 'word.extract_images', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdWordExtractImages', 'request_c_type': 'openxml_cmd_word_extract_images_t', 'request_min_size': 48, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x01050003: {'op_id': 17104899, 'macro': 'OPENXML_OP_WORD_MEDIA_ADD_DRAWING', 'op_key': 'word.media.add_drawing', 'domain': 'word', 'partition': 'word.media', 'legacy_name': 'word.op:add_drawing', 'wire_name': 'word.add_drawing', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordAddDrawing', 'request_c_type': 'openxml_cmd_word_add_drawing_t', 'request_min_size': 248, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01050004: {'op_id': 17104900, 'macro': 'OPENXML_OP_WORD_MEDIA_ADD_CHART', 'op_key': 'word.media.add_chart', 'domain': 'word', 'partition': 'word.media', 'legacy_name': 'word.op:add_chart', 'wire_name': 'word.add_chart', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordAddChart', 'request_c_type': 'openxml_cmd_word_add_chart_t', 'request_min_size': 80, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01050005: {'op_id': 17104901, 'macro': 'OPENXML_OP_WORD_MEDIA_ADD_EQUATION', 'op_key': 'word.media.add_equation', 'domain': 'word', 'partition': 'word.media', 'legacy_name': 'word.op:add_equation', 'wire_name': 'word.add_equation', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordAddEquation', 'request_c_type': 'openxml_cmd_word_add_equation_t', 'request_min_size': 40, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01050006: {'op_id': 17104902, 'macro': 'OPENXML_OP_WORD_MEDIA_ADD_OLE_OBJECT', 'op_key': 'word.media.add_ole_object', 'domain': 'word', 'partition': 'word.media', 'legacy_name': 'word.op:add_ole_object', 'wire_name': 'word.add_ole_object', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordAddOleObject', 'request_c_type': 'openxml_cmd_word_add_ole_object_t', 'request_min_size': 136, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01050007: {'op_id': 17104903, 'macro': 'OPENXML_OP_WORD_MEDIA_INSERT_DRAWING_TREE', 'op_key': 'word.media.insert_drawing_tree', 'domain': 'word', 'partition': 'word.media', 'legacy_name': '', 'wire_name': 'word.insert_drawing_tree', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordInsertDrawingTree', 'request_c_type': 'openxml_cmd_word_insert_drawing_tree_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01050008: {'op_id': 17104904, 'macro': 'OPENXML_OP_WORD_MEDIA_FORMAT_DRAWING', 'op_key': 'word.media.format_drawing', 'domain': 'word', 'partition': 'word.media', 'legacy_name': '', 'wire_name': 'word.format_drawing', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordFormatDrawing', 'request_c_type': 'openxml_cmd_word_format_drawing_t', 'request_min_size': 128, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01050009: {'op_id': 17104905, 'macro': 'OPENXML_OP_WORD_MATH_INSERT_OMML', 'op_key': 'word.math.insert_omml', 'domain': 'word', 'partition': 'word.media', 'legacy_name': '', 'wire_name': 'word.insert_omml', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordInsertOmml', 'request_c_type': 'openxml_cmd_word_insert_omml_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01060001: {'op_id': 17170433, 'macro': 'OPENXML_OP_WORD_REVIEW_ADD_COMMENT', 'op_key': 'word.review.add_comment', 'domain': 'word', 'partition': 'word.review', 'legacy_name': 'word.op:add_comment', 'wire_name': 'word.add_comment', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordAddComment', 'request_c_type': 'openxml_cmd_word_add_comment_t', 'request_min_size': 152, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01060002: {'op_id': 17170434, 'macro': 'OPENXML_OP_WORD_REVIEW_MANAGE_COMMENTS', 'op_key': 'word.review.manage_comments', 'domain': 'word', 'partition': 'word.review', 'legacy_name': 'word.op:manage_comments', 'wire_name': 'word.manage_comments', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordManageComments', 'request_c_type': 'openxml_cmd_word_manage_comments_t', 'request_min_size': 112, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01060003: {'op_id': 17170435, 'macro': 'OPENXML_OP_WORD_REVIEW_SET_TRACK_REVISIONS', 'op_key': 'word.review.set_track_revisions', 'domain': 'word', 'partition': 'word.review', 'legacy_name': 'word.op:set_track_revisions', 'wire_name': 'word.set_track_revisions', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordSetTrackRevisions', 'request_c_type': 'openxml_cmd_word_set_track_revisions_t', 'request_min_size': 32, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01060004: {'op_id': 17170436, 'macro': 'OPENXML_OP_WORD_REVIEW_MANAGE_REVISIONS', 'op_key': 'word.review.manage_revisions', 'domain': 'word', 'partition': 'word.review', 'legacy_name': 'word.op:manage_revisions', 'wire_name': 'word.manage_revisions', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordManageRevisions', 'request_c_type': 'openxml_cmd_word_manage_revisions_t', 'request_min_size': 64, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01060005: {'op_id': 17170437, 'macro': 'OPENXML_OP_WORD_REVIEW_PROTECT_DOCUMENT', 'op_key': 'word.review.protect_document', 'domain': 'word', 'partition': 'word.review', 'legacy_name': 'word.op:protect_document', 'wire_name': 'word.protect_document', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordProtectDocument', 'request_c_type': 'openxml_cmd_word_protect_document_t', 'request_min_size': 48, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01060006: {'op_id': 17170438, 'macro': 'OPENXML_OP_WORD_REVIEW_ADD_DOCUMENT_TASK', 'op_key': 'word.review.add_document_task', 'domain': 'word', 'partition': 'word.review', 'legacy_name': '', 'wire_name': 'word.add_document_task', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordAddDocumentTask', 'request_c_type': 'openxml_cmd_word_add_document_task_t', 'request_min_size': 72, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01060007: {'op_id': 17170439, 'macro': 'OPENXML_OP_WORD_REVIEW_UPDATE_DOCUMENT_TASK', 'op_key': 'word.review.update_document_task', 'domain': 'word', 'partition': 'word.review', 'legacy_name': '', 'wire_name': 'word.update_document_task', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordUpdateDocumentTask', 'request_c_type': 'openxml_cmd_word_update_document_task_t', 'request_min_size': 64, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01070001: {'op_id': 17235969, 'macro': 'OPENXML_OP_WORD_STRUCTURE_DELETE_BLOCK', 'op_key': 'word.structure.delete_block', 'domain': 'word', 'partition': 'word.structure', 'legacy_name': 'word.op:delete_block', 'wire_name': 'word.delete_block', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordDeleteBlock', 'request_c_type': 'openxml_cmd_word_delete_block_t', 'request_min_size': 88, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01070002: {'op_id': 17235970, 'macro': 'OPENXML_OP_WORD_STRUCTURE_MOVE_BLOCK', 'op_key': 'word.structure.move_block', 'domain': 'word', 'partition': 'word.structure', 'legacy_name': 'word.op:move_block', 'wire_name': 'word.move_block', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordMoveBlock', 'request_c_type': 'openxml_cmd_word_move_block_t', 'request_min_size': 72, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01070003: {'op_id': 17235971, 'macro': 'OPENXML_OP_WORD_STRUCTURE_SPLIT_PARAGRAPH', 'op_key': 'word.structure.split_paragraph', 'domain': 'word', 'partition': 'word.structure', 'legacy_name': 'word.op:split_paragraph', 'wire_name': 'word.split_paragraph', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordSplitParagraph', 'request_c_type': 'openxml_cmd_word_split_paragraph_t', 'request_min_size': 112, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01070004: {'op_id': 17235972, 'macro': 'OPENXML_OP_WORD_STRUCTURE_LIST_BOOKMARKS', 'op_key': 'word.structure.list_bookmarks', 'domain': 'word', 'partition': 'word.structure', 'legacy_name': 'word.op:list_bookmarks', 'wire_name': 'word.list_bookmarks', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdWordListBookmarks', 'request_c_type': 'openxml_cmd_word_list_bookmarks_t', 'request_min_size': 40, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x01070005: {'op_id': 17235973, 'macro': 'OPENXML_OP_WORD_STRUCTURE_REPLACE_BOOKMARK_TEXT', 'op_key': 'word.structure.replace_bookmark_text', 'domain': 'word', 'partition': 'word.structure', 'legacy_name': 'word.op:replace_bookmark_text', 'wire_name': 'word.replace_bookmark_text', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordReplaceBookmarkText', 'request_c_type': 'openxml_cmd_word_replace_bookmark_text_t', 'request_min_size': 80, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01070006: {'op_id': 17235974, 'macro': 'OPENXML_OP_WORD_STRUCTURE_SET_CUSTOM_PROPERTY', 'op_key': 'word.structure.set_custom_property', 'domain': 'word', 'partition': 'word.structure', 'legacy_name': 'word.op:set_custom_property', 'wire_name': 'word.set_custom_property', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordSetCustomProperty', 'request_c_type': 'openxml_cmd_word_set_custom_property_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01070007: {'op_id': 17235975, 'macro': 'OPENXML_OP_WORD_STRUCTURE_MERGE_DOCUMENTS', 'op_key': 'word.structure.merge_documents', 'domain': 'word', 'partition': 'word.structure', 'legacy_name': 'word.op:merge_documents', 'wire_name': 'word.merge_documents', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordMergeDocuments', 'request_c_type': 'openxml_cmd_word_merge_documents_t', 'request_min_size': 96, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01080001: {'op_id': 17301505, 'macro': 'OPENXML_OP_WORD_TEMPLATES_FILL_CONTENT_CONTROL', 'op_key': 'word.templates.fill_content_control', 'domain': 'word', 'partition': 'word.templates', 'legacy_name': 'word.op:fill_content_control', 'wire_name': 'word.fill_content_control', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordFillContentControl', 'request_c_type': 'openxml_cmd_word_fill_content_control_t', 'request_min_size': 72, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01080002: {'op_id': 17301506, 'macro': 'OPENXML_OP_WORD_TEMPLATES_ADD_CONTENT_CONTROL', 'op_key': 'word.templates.add_content_control', 'domain': 'word', 'partition': 'word.templates', 'legacy_name': 'word.op:add_content_control', 'wire_name': 'word.add_content_control', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordAddContentControl', 'request_c_type': 'openxml_cmd_word_add_content_control_t', 'request_min_size': 96, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01080003: {'op_id': 17301507, 'macro': 'OPENXML_OP_WORD_TEMPLATES_FILL_TEMPLATE', 'op_key': 'word.templates.fill_template', 'domain': 'word', 'partition': 'word.templates', 'legacy_name': 'word.op:fill_template', 'wire_name': 'word.fill_template', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordFillTemplate', 'request_c_type': 'openxml_cmd_word_fill_template_t', 'request_min_size': 80, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01080004: {'op_id': 17301508, 'macro': 'OPENXML_OP_WORD_TEMPLATES_MAIL_MERGE', 'op_key': 'word.templates.mail_merge', 'domain': 'word', 'partition': 'word.templates', 'legacy_name': 'word.op:mail_merge', 'wire_name': 'word.mail_merge', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdWordMailMerge', 'request_c_type': 'openxml_cmd_word_mail_merge_t', 'request_min_size': 96, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01080005: {'op_id': 17301509, 'macro': 'OPENXML_OP_WORD_TEMPLATES_MANAGE_CUSTOM_XML', 'op_key': 'word.templates.manage_custom_xml', 'domain': 'word', 'partition': 'word.templates', 'legacy_name': 'word.op:manage_custom_xml', 'wire_name': 'word.manage_custom_xml', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdWordManageCustomXml', 'request_c_type': 'openxml_cmd_word_manage_custom_xml_t', 'request_min_size': 64, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x01090001: {'op_id': 17367041, 'macro': 'OPENXML_OP_WORD_STORIES_READ_STORY', 'op_key': 'word.stories.read_story', 'domain': 'word', 'partition': 'word.stories', 'legacy_name': '', 'wire_name': 'word.read_story', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdWordReadStory', 'request_c_type': 'openxml_cmd_word_read_story_t', 'request_min_size': 72, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x010A0001: {'op_id': 17432577, 'macro': 'OPENXML_OP_WORD_MATH_INSPECT_OMML', 'op_key': 'word.math.inspect_omml', 'domain': 'word', 'partition': 'word.math', 'legacy_name': '', 'wire_name': 'word.inspect_omml', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdWordInspectOmml', 'request_c_type': 'openxml_cmd_word_inspect_omml_t', 'request_min_size': 40, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x02010001: {'op_id': 33619969, 'macro': 'OPENXML_OP_SHEET_CELLS_APPEND_ROWS', 'op_key': 'sheet.cells.append_rows', 'domain': 'sheet', 'partition': 'sheet.cells', 'legacy_name': 'sheet.op:append_rows', 'wire_name': 'sheet.append_rows', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdSheetAppendRows', 'request_c_type': 'openxml_cmd_sheet_append_rows_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02010002: {'op_id': 33619970, 'macro': 'OPENXML_OP_SHEET_CELLS_WRITE_MATRIX', 'op_key': 'sheet.cells.write_matrix', 'domain': 'sheet', 'partition': 'sheet.cells', 'legacy_name': 'sheet.op:set_cells', 'wire_name': 'sheet.cells.write_matrix', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'FAST_PATH_MATRIX', 'request_type': 'SheetMatrixWriteReq', 'request_c_type': 'openxml_sheet_matrix_write_req_t', 'request_min_size': 80, 'min_abi_minor': 0, 'response_kind': 'matrix_write_receipt', 'view_struct': ''},
    0x02010003: {'op_id': 33619971, 'macro': 'OPENXML_OP_SHEET_CELLS_CLEAR_RANGE', 'op_key': 'sheet.cells.clear_range', 'domain': 'sheet', 'partition': 'sheet.cells', 'legacy_name': 'sheet.op:clear_range', 'wire_name': 'sheet.clear_range', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetClearRange', 'request_c_type': 'openxml_cmd_sheet_clear_range_t', 'request_min_size': 72, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02010004: {'op_id': 33619972, 'macro': 'OPENXML_OP_SHEET_CELLS_UNMERGE_CELLS', 'op_key': 'sheet.cells.unmerge_cells', 'domain': 'sheet', 'partition': 'sheet.cells', 'legacy_name': 'sheet.op:unmerge_cells', 'wire_name': 'sheet.unmerge_cells', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetUnmergeCells', 'request_c_type': 'openxml_cmd_sheet_unmerge_cells_t', 'request_min_size': 72, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02010005: {'op_id': 33619973, 'macro': 'OPENXML_OP_SHEET_CELLS_MERGE_CELLS', 'op_key': 'sheet.cells.merge_cells', 'domain': 'sheet', 'partition': 'sheet.cells', 'legacy_name': 'sheet.op:merge_cells', 'wire_name': 'sheet.merge_cells', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetMergeCells', 'request_c_type': 'openxml_cmd_sheet_merge_cells_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02010006: {'op_id': 33619974, 'macro': 'OPENXML_OP_SHEET_CELLS_COPY_RANGE', 'op_key': 'sheet.cells.copy_range', 'domain': 'sheet', 'partition': 'sheet.cells', 'legacy_name': 'sheet.op:copy_range', 'wire_name': 'sheet.copy_range', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetCopyRange', 'request_c_type': 'openxml_cmd_sheet_copy_range_t', 'request_min_size': 80, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02010007: {'op_id': 33619975, 'macro': 'OPENXML_OP_SHEET_CELLS_MOVE_RANGE', 'op_key': 'sheet.cells.move_range', 'domain': 'sheet', 'partition': 'sheet.cells', 'legacy_name': 'sheet.op:move_range', 'wire_name': 'sheet.move_range', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetMoveRange', 'request_c_type': 'openxml_cmd_sheet_move_range_t', 'request_min_size': 72, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02010008: {'op_id': 33619976, 'macro': 'OPENXML_OP_SHEET_CELLS_SET_HYPERLINK', 'op_key': 'sheet.cells.set_hyperlink', 'domain': 'sheet', 'partition': 'sheet.cells', 'legacy_name': 'sheet.op:set_hyperlink', 'wire_name': 'sheet.set_hyperlink', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetSetHyperlink', 'request_c_type': 'openxml_cmd_sheet_set_hyperlink_t', 'request_min_size': 136, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02010009: {'op_id': 33619977, 'macro': 'OPENXML_OP_SHEET_CELLS_READ_RANGE', 'op_key': 'sheet.cells.read_range', 'domain': 'sheet', 'partition': 'sheet.cells', 'legacy_name': 'sheet.op:read_range', 'wire_name': 'sheet.read_range', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdSheetReadRange', 'request_c_type': 'openxml_cmd_sheet_read_range_t', 'request_min_size': 80, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x0201000A: {'op_id': 33619978, 'macro': 'OPENXML_OP_SHEET_CELLS_FILL_TEMPLATE', 'op_key': 'sheet.cells.fill_template', 'domain': 'sheet', 'partition': 'sheet.cells', 'legacy_name': 'sheet.op:fill_template', 'wire_name': 'sheet.fill_template', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdSheetFillTemplate', 'request_c_type': 'openxml_cmd_sheet_fill_template_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x0201000B: {'op_id': 33619979, 'macro': 'OPENXML_OP_SHEET_CELLS_REPLACE_TEXT', 'op_key': 'sheet.cells.replace_text', 'domain': 'sheet', 'partition': 'sheet.cells', 'legacy_name': 'sheet.op:replace_text', 'wire_name': 'sheet.replace_text', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetReplaceText', 'request_c_type': 'openxml_cmd_sheet_replace_text_t', 'request_min_size': 96, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x0201000C: {'op_id': 33619980, 'macro': 'OPENXML_OP_SHEET_CELLS_STREAM_WRITE', 'op_key': 'sheet.cells.stream_write', 'domain': 'sheet', 'partition': 'sheet.cells', 'legacy_name': 'sheet.op:stream_write', 'wire_name': 'sheet.stream_write', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdSheetStreamWrite', 'request_c_type': 'openxml_cmd_sheet_stream_write_t', 'request_min_size': 80, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x0201000D: {'op_id': 33619981, 'macro': 'OPENXML_OP_SHEET_CELLS_STREAM_READ', 'op_key': 'sheet.cells.stream_read', 'domain': 'sheet', 'partition': 'sheet.cells', 'legacy_name': 'sheet.op:stream_read', 'wire_name': 'sheet.stream_read', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdSheetStreamRead', 'request_c_type': 'openxml_cmd_sheet_stream_read_t', 'request_min_size': 112, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x02020001: {'op_id': 33685505, 'macro': 'OPENXML_OP_SHEET_WORKBOOK_ADD_SHEET', 'op_key': 'sheet.workbook.add_sheet', 'domain': 'sheet', 'partition': 'sheet.workbook', 'legacy_name': 'sheet.op:add_sheet', 'wire_name': 'sheet.add_sheet', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetAddSheet', 'request_c_type': 'openxml_cmd_sheet_add_sheet_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02020002: {'op_id': 33685506, 'macro': 'OPENXML_OP_SHEET_WORKBOOK_RENAME_SHEET', 'op_key': 'sheet.workbook.rename_sheet', 'domain': 'sheet', 'partition': 'sheet.workbook', 'legacy_name': 'sheet.op:rename_sheet', 'wire_name': 'sheet.rename_sheet', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetRenameSheet', 'request_c_type': 'openxml_cmd_sheet_rename_sheet_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02020003: {'op_id': 33685507, 'macro': 'OPENXML_OP_SHEET_WORKBOOK_DELETE_SHEET', 'op_key': 'sheet.workbook.delete_sheet', 'domain': 'sheet', 'partition': 'sheet.workbook', 'legacy_name': 'sheet.op:delete_sheet', 'wire_name': 'sheet.delete_sheet', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetDeleteSheet', 'request_c_type': 'openxml_cmd_sheet_delete_sheet_t', 'request_min_size': 40, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02020004: {'op_id': 33685508, 'macro': 'OPENXML_OP_SHEET_WORKBOOK_SET_SHEET_PROPERTIES', 'op_key': 'sheet.workbook.set_sheet_properties', 'domain': 'sheet', 'partition': 'sheet.workbook', 'legacy_name': 'sheet.op:set_sheet_properties', 'wire_name': 'sheet.set_sheet_properties', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetSetSheetProperties', 'request_c_type': 'openxml_cmd_sheet_set_sheet_properties_t', 'request_min_size': 64, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02020005: {'op_id': 33685509, 'macro': 'OPENXML_OP_SHEET_WORKBOOK_SET_WORKBOOK_VIEW', 'op_key': 'sheet.workbook.set_workbook_view', 'domain': 'sheet', 'partition': 'sheet.workbook', 'legacy_name': 'sheet.op:set_workbook_view', 'wire_name': 'sheet.set_workbook_view', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetSetWorkbookView', 'request_c_type': 'openxml_cmd_sheet_set_workbook_view_t', 'request_min_size': 64, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02020006: {'op_id': 33685510, 'macro': 'OPENXML_OP_SHEET_WORKBOOK_MOVE_SHEET', 'op_key': 'sheet.workbook.move_sheet', 'domain': 'sheet', 'partition': 'sheet.workbook', 'legacy_name': 'sheet.op:move_sheet', 'wire_name': 'sheet.move_sheet', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetMoveSheet', 'request_c_type': 'openxml_cmd_sheet_move_sheet_t', 'request_min_size': 32, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02020007: {'op_id': 33685511, 'macro': 'OPENXML_OP_SHEET_WORKBOOK_COPY_SHEET', 'op_key': 'sheet.workbook.copy_sheet', 'domain': 'sheet', 'partition': 'sheet.workbook', 'legacy_name': 'sheet.op:copy_sheet', 'wire_name': 'sheet.copy_sheet', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetCopySheet', 'request_c_type': 'openxml_cmd_sheet_copy_sheet_t', 'request_min_size': 112, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02030001: {'op_id': 33751041, 'macro': 'OPENXML_OP_SHEET_FORMULAS_SET_FORMULA', 'op_key': 'sheet.formulas.set_formula', 'domain': 'sheet', 'partition': 'sheet.formulas', 'legacy_name': 'sheet.op:set_formula', 'wire_name': 'sheet.set_formula', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdSheetSetFormula', 'request_c_type': 'openxml_cmd_sheet_set_formula_t', 'request_min_size': 144, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02030002: {'op_id': 33751042, 'macro': 'OPENXML_OP_SHEET_FORMULAS_FILL_FORMULA_DOWN', 'op_key': 'sheet.formulas.fill_formula_down', 'domain': 'sheet', 'partition': 'sheet.formulas', 'legacy_name': 'sheet.op:fill_formula_down', 'wire_name': 'sheet.fill_formula_down', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetFillFormulaDown', 'request_c_type': 'openxml_cmd_sheet_fill_formula_down_t', 'request_min_size': 64, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02030003: {'op_id': 33751043, 'macro': 'OPENXML_OP_SHEET_FORMULAS_CALCULATE', 'op_key': 'sheet.formulas.calculate', 'domain': 'sheet', 'partition': 'sheet.formulas', 'legacy_name': 'sheet.op:calculate', 'wire_name': 'sheet.calculate', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdSheetCalculate', 'request_c_type': 'openxml_cmd_sheet_calculate_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02030004: {'op_id': 33751044, 'macro': 'OPENXML_OP_SHEET_FORMULAS_MANAGE_DEFINED_NAMES', 'op_key': 'sheet.formulas.manage_defined_names', 'domain': 'sheet', 'partition': 'sheet.formulas', 'legacy_name': 'sheet.op:manage_defined_names', 'wire_name': 'sheet.manage_defined_names', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetManageDefinedNames', 'request_c_type': 'openxml_cmd_sheet_manage_defined_names_t', 'request_min_size': 80, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02030005: {'op_id': 33751045, 'macro': 'OPENXML_OP_SHEET_FORMULAS_INSPECT_FORMULA', 'op_key': 'sheet.formulas.inspect_formula', 'domain': 'sheet', 'partition': 'sheet.formulas', 'legacy_name': 'sheet.op:inspect_formula', 'wire_name': 'sheet.inspect_formula', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdSheetInspectFormula', 'request_c_type': 'openxml_cmd_sheet_inspect_formula_t', 'request_min_size': 80, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x02040001: {'op_id': 33816577, 'macro': 'OPENXML_OP_SHEET_STRUCTURE_INSERT_ROWS', 'op_key': 'sheet.structure.insert_rows', 'domain': 'sheet', 'partition': 'sheet.structure', 'legacy_name': 'sheet.op:insert_rows', 'wire_name': 'sheet.insert_rows', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetInsertRows', 'request_c_type': 'openxml_cmd_sheet_insert_rows_t', 'request_min_size': 64, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02040002: {'op_id': 33816578, 'macro': 'OPENXML_OP_SHEET_STRUCTURE_DELETE_ROWS', 'op_key': 'sheet.structure.delete_rows', 'domain': 'sheet', 'partition': 'sheet.structure', 'legacy_name': 'sheet.op:delete_rows', 'wire_name': 'sheet.delete_rows', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetDeleteRows', 'request_c_type': 'openxml_cmd_sheet_delete_rows_t', 'request_min_size': 48, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02040003: {'op_id': 33816579, 'macro': 'OPENXML_OP_SHEET_STRUCTURE_SET_ROW_COL_STATE', 'op_key': 'sheet.structure.set_row_col_state', 'domain': 'sheet', 'partition': 'sheet.structure', 'legacy_name': 'sheet.op:set_row_col_state', 'wire_name': 'sheet.set_row_col_state', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetSetRowColState', 'request_c_type': 'openxml_cmd_sheet_set_row_col_state_t', 'request_min_size': 72, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02040004: {'op_id': 33816580, 'macro': 'OPENXML_OP_SHEET_STRUCTURE_INSERT_COLUMNS', 'op_key': 'sheet.structure.insert_columns', 'domain': 'sheet', 'partition': 'sheet.structure', 'legacy_name': 'sheet.op:insert_columns', 'wire_name': 'sheet.insert_columns', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetInsertColumns', 'request_c_type': 'openxml_cmd_sheet_insert_columns_t', 'request_min_size': 48, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02040005: {'op_id': 33816581, 'macro': 'OPENXML_OP_SHEET_STRUCTURE_DELETE_COLUMNS', 'op_key': 'sheet.structure.delete_columns', 'domain': 'sheet', 'partition': 'sheet.structure', 'legacy_name': 'sheet.op:delete_columns', 'wire_name': 'sheet.delete_columns', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetDeleteColumns', 'request_c_type': 'openxml_cmd_sheet_delete_columns_t', 'request_min_size': 48, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02040006: {'op_id': 33816582, 'macro': 'OPENXML_OP_SHEET_STRUCTURE_SET_DIMENSIONS', 'op_key': 'sheet.structure.set_dimensions', 'domain': 'sheet', 'partition': 'sheet.structure', 'legacy_name': 'sheet.op:set_dimensions', 'wire_name': 'sheet.set_dimensions', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdSheetSetDimensions', 'request_c_type': 'openxml_cmd_sheet_set_dimensions_t', 'request_min_size': 80, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02040007: {'op_id': 33816583, 'macro': 'OPENXML_OP_SHEET_STRUCTURE_FREEZE_PANES', 'op_key': 'sheet.structure.freeze_panes', 'domain': 'sheet', 'partition': 'sheet.structure', 'legacy_name': 'sheet.op:freeze_panes', 'wire_name': 'sheet.freeze_panes', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetFreezePanes', 'request_c_type': 'openxml_cmd_sheet_freeze_panes_t', 'request_min_size': 48, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02040008: {'op_id': 33816584, 'macro': 'OPENXML_OP_SHEET_STRUCTURE_INSPECT_LAYOUT', 'op_key': 'sheet.structure.inspect_layout', 'domain': 'sheet', 'partition': 'sheet.structure', 'legacy_name': 'sheet.op:inspect_layout', 'wire_name': 'sheet.inspect_layout', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdSheetInspectLayout', 'request_c_type': 'openxml_cmd_sheet_inspect_layout_t', 'request_min_size': 80, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x02050001: {'op_id': 33882113, 'macro': 'OPENXML_OP_SHEET_TABLES_ADD_TABLE', 'op_key': 'sheet.tables.add_table', 'domain': 'sheet', 'partition': 'sheet.tables', 'legacy_name': 'sheet.op:add_table', 'wire_name': 'sheet.add_table', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdSheetAddTable', 'request_c_type': 'openxml_cmd_sheet_add_table_t', 'request_min_size': 104, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02050002: {'op_id': 33882114, 'macro': 'OPENXML_OP_SHEET_TABLES_RESIZE_TABLE', 'op_key': 'sheet.tables.resize_table', 'domain': 'sheet', 'partition': 'sheet.tables', 'legacy_name': 'sheet.op:resize_table', 'wire_name': 'sheet.resize_table', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetResizeTable', 'request_c_type': 'openxml_cmd_sheet_resize_table_t', 'request_min_size': 72, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02050003: {'op_id': 33882115, 'macro': 'OPENXML_OP_SHEET_TABLES_RENAME_TABLE', 'op_key': 'sheet.tables.rename_table', 'domain': 'sheet', 'partition': 'sheet.tables', 'legacy_name': 'sheet.op:rename_table', 'wire_name': 'sheet.rename_table', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetRenameTable', 'request_c_type': 'openxml_cmd_sheet_rename_table_t', 'request_min_size': 88, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02050004: {'op_id': 33882116, 'macro': 'OPENXML_OP_SHEET_TABLES_BIND_TABLE_DATA', 'op_key': 'sheet.tables.bind_table_data', 'domain': 'sheet', 'partition': 'sheet.tables', 'legacy_name': 'sheet.op:bind_table_data', 'wire_name': 'sheet.bind_table_data', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdSheetBindTableData', 'request_c_type': 'openxml_cmd_sheet_bind_table_data_t', 'request_min_size': 88, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02050005: {'op_id': 33882117, 'macro': 'OPENXML_OP_SHEET_TABLES_READ_TABLE_DATA', 'op_key': 'sheet.tables.read_table_data', 'domain': 'sheet', 'partition': 'sheet.tables', 'legacy_name': 'sheet.op:read_table_data', 'wire_name': 'sheet.read_table_data', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdSheetReadTableData', 'request_c_type': 'openxml_cmd_sheet_read_table_data_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x02060001: {'op_id': 33947649, 'macro': 'OPENXML_OP_SHEET_FORMATTING_SET_STYLE', 'op_key': 'sheet.formatting.set_style', 'domain': 'sheet', 'partition': 'sheet.formatting', 'legacy_name': 'sheet.op:set_style', 'wire_name': 'sheet.set_style', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdSheetSetStyle', 'request_c_type': 'openxml_cmd_sheet_set_style_t', 'request_min_size': 72, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02060002: {'op_id': 33947650, 'macro': 'OPENXML_OP_SHEET_FORMATTING_SET_NUMBER_FORMAT', 'op_key': 'sheet.formatting.set_number_format', 'domain': 'sheet', 'partition': 'sheet.formatting', 'legacy_name': 'sheet.op:set_number_format', 'wire_name': 'sheet.set_number_format', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetSetNumberFormat', 'request_c_type': 'openxml_cmd_sheet_set_number_format_t', 'request_min_size': 72, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02060003: {'op_id': 33947651, 'macro': 'OPENXML_OP_SHEET_FORMATTING_INSPECT_STYLES', 'op_key': 'sheet.formatting.inspect_styles', 'domain': 'sheet', 'partition': 'sheet.formatting', 'legacy_name': 'sheet.op:inspect_styles', 'wire_name': 'sheet.inspect_styles', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdSheetInspectStyles', 'request_c_type': 'openxml_cmd_sheet_inspect_styles_t', 'request_min_size': 96, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x02070001: {'op_id': 34013185, 'macro': 'OPENXML_OP_SHEET_ANALYSIS_SET_AUTOFILTER', 'op_key': 'sheet.analysis.set_autofilter', 'domain': 'sheet', 'partition': 'sheet.analysis', 'legacy_name': 'sheet.op:set_autofilter', 'wire_name': 'sheet.set_autofilter', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdSheetSetAutofilter', 'request_c_type': 'openxml_cmd_sheet_set_autofilter_t', 'request_min_size': 80, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02070002: {'op_id': 34013186, 'macro': 'OPENXML_OP_SHEET_ANALYSIS_SORT_RANGE', 'op_key': 'sheet.analysis.sort_range', 'domain': 'sheet', 'partition': 'sheet.analysis', 'legacy_name': 'sheet.op:sort_range', 'wire_name': 'sheet.sort_range', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdSheetSortRange', 'request_c_type': 'openxml_cmd_sheet_sort_range_t', 'request_min_size': 64, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02070003: {'op_id': 34013187, 'macro': 'OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION', 'op_key': 'sheet.analysis.add_data_validation', 'domain': 'sheet', 'partition': 'sheet.analysis', 'legacy_name': 'sheet.op:add_data_validation', 'wire_name': 'sheet.add_data_validation', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdSheetAddDataValidation', 'request_c_type': 'openxml_cmd_sheet_add_data_validation_t', 'request_min_size': 200, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02070004: {'op_id': 34013188, 'macro': 'OPENXML_OP_SHEET_ANALYSIS_ADD_CONDITIONAL_FORMAT', 'op_key': 'sheet.analysis.add_conditional_format', 'domain': 'sheet', 'partition': 'sheet.analysis', 'legacy_name': 'sheet.op:add_conditional_format', 'wire_name': 'sheet.add_conditional_format', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetAddConditionalFormat', 'request_c_type': 'openxml_cmd_sheet_add_conditional_format_t', 'request_min_size': 176, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02070005: {'op_id': 34013189, 'macro': 'OPENXML_OP_SHEET_ANALYSIS_INSPECT_OBJECTS', 'op_key': 'sheet.analysis.inspect_objects', 'domain': 'sheet', 'partition': 'sheet.analysis', 'legacy_name': 'sheet.op:inspect_objects', 'wire_name': 'sheet.inspect_objects', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdSheetInspectObjects', 'request_c_type': 'openxml_cmd_sheet_inspect_objects_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x02080001: {'op_id': 34078721, 'macro': 'OPENXML_OP_SHEET_PRINT_PROTECT_PROTECT_SHEET', 'op_key': 'sheet.print_protect.protect_sheet', 'domain': 'sheet', 'partition': 'sheet.print_protect', 'legacy_name': 'sheet.op:protect_sheet', 'wire_name': 'sheet.protect_sheet', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetProtectSheet', 'request_c_type': 'openxml_cmd_sheet_protect_sheet_t', 'request_min_size': 72, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02080002: {'op_id': 34078722, 'macro': 'OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT', 'op_key': 'sheet.print_protect.configure_print', 'domain': 'sheet', 'partition': 'sheet.print_protect', 'legacy_name': 'sheet.op:configure_print', 'wire_name': 'sheet.configure_print', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdSheetConfigurePrint', 'request_c_type': 'openxml_cmd_sheet_configure_print_t', 'request_min_size': 152, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02090001: {'op_id': 34144257, 'macro': 'OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_NOTES', 'op_key': 'sheet.review_media.manage_notes', 'domain': 'sheet', 'partition': 'sheet.review_media', 'legacy_name': 'sheet.op:manage_notes', 'wire_name': 'sheet.manage_notes', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetManageNotes', 'request_c_type': 'openxml_cmd_sheet_manage_notes_t', 'request_min_size': 96, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02090002: {'op_id': 34144258, 'macro': 'OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_THREADED_COMMENTS', 'op_key': 'sheet.review_media.manage_threaded_comments', 'domain': 'sheet', 'partition': 'sheet.review_media', 'legacy_name': 'sheet.op:manage_threaded_comments', 'wire_name': 'sheet.manage_threaded_comments', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetManageThreadedComments', 'request_c_type': 'openxml_cmd_sheet_manage_threaded_comments_t', 'request_min_size': 144, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02090003: {'op_id': 34144259, 'macro': 'OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_CHART', 'op_key': 'sheet.review_media.add_chart', 'domain': 'sheet', 'partition': 'sheet.review_media', 'legacy_name': 'sheet.op:add_chart', 'wire_name': 'sheet.add_chart', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdSheetAddChart', 'request_c_type': 'openxml_cmd_sheet_add_chart_t', 'request_min_size': 160, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02090004: {'op_id': 34144260, 'macro': 'OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_IMAGE', 'op_key': 'sheet.review_media.add_image', 'domain': 'sheet', 'partition': 'sheet.review_media', 'legacy_name': 'sheet.op:add_image', 'wire_name': 'sheet.add_image', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdSheetAddImage', 'request_c_type': 'openxml_cmd_sheet_add_image_t', 'request_min_size': 128, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x02090005: {'op_id': 34144261, 'macro': 'OPENXML_OP_SHEET_REVIEW_MEDIA_EXTRACT_IMAGES', 'op_key': 'sheet.review_media.extract_images', 'domain': 'sheet', 'partition': 'sheet.review_media', 'legacy_name': 'sheet.op:extract_images', 'wire_name': 'sheet.extract_images', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdSheetExtractImages', 'request_c_type': 'openxml_cmd_sheet_extract_images_t', 'request_min_size': 48, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x02090006: {'op_id': 34144262, 'macro': 'OPENXML_OP_SHEET_REVIEW_MEDIA_INSPECT_CHART', 'op_key': 'sheet.review_media.inspect_chart', 'domain': 'sheet', 'partition': 'sheet.review_media', 'legacy_name': '', 'wire_name': 'sheet.inspect_chart', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdSheetInspectChart', 'request_c_type': 'openxml_cmd_sheet_inspect_chart_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x02090007: {'op_id': 34144263, 'macro': 'OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA', 'op_key': 'sheet.review_media.update_chart_data', 'domain': 'sheet', 'partition': 'sheet.review_media', 'legacy_name': '', 'wire_name': 'sheet.update_chart_data', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdSheetUpdateChartData', 'request_c_type': 'openxml_cmd_sheet_update_chart_data_t', 'request_min_size': 184, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x020A0001: {'op_id': 34209793, 'macro': 'OPENXML_OP_SHEET_PIVOT_ADD_PIVOT_TABLE', 'op_key': 'sheet.pivot.add_pivot_table', 'domain': 'sheet', 'partition': 'sheet.pivot', 'legacy_name': '', 'wire_name': 'sheet.add_pivot_table', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdSheetAddPivotTable', 'request_c_type': 'openxml_cmd_sheet_add_pivot_table_t', 'request_min_size': 184, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x020A0002: {'op_id': 34209794, 'macro': 'OPENXML_OP_SHEET_PIVOT_INSPECT_PIVOT', 'op_key': 'sheet.pivot.inspect_pivot', 'domain': 'sheet', 'partition': 'sheet.pivot', 'legacy_name': '', 'wire_name': 'sheet.inspect_pivot', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdSheetInspectPivot', 'request_c_type': 'openxml_cmd_sheet_inspect_pivot_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x020A0003: {'op_id': 34209795, 'macro': 'OPENXML_OP_SHEET_PIVOT_REFRESH_PIVOT', 'op_key': 'sheet.pivot.refresh_pivot', 'domain': 'sheet', 'partition': 'sheet.pivot', 'legacy_name': '', 'wire_name': 'sheet.refresh_pivot', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdSheetRefreshPivot', 'request_c_type': 'openxml_cmd_sheet_refresh_pivot_t', 'request_min_size': 88, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03010001: {'op_id': 50397185, 'macro': 'OPENXML_OP_DECK_SLIDES_ADD_SLIDE', 'op_key': 'deck.slides.add_slide', 'domain': 'deck', 'partition': 'deck.slides', 'legacy_name': 'deck.op:add_slide', 'wire_name': 'deck.add_slide', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdDeckAddSlide', 'request_c_type': 'openxml_cmd_deck_add_slide_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03010002: {'op_id': 50397186, 'macro': 'OPENXML_OP_DECK_SLIDES_DUPLICATE_SLIDE', 'op_key': 'deck.slides.duplicate_slide', 'domain': 'deck', 'partition': 'deck.slides', 'legacy_name': 'deck.op:duplicate_slide', 'wire_name': 'deck.duplicate_slide', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdDeckDuplicateSlide', 'request_c_type': 'openxml_cmd_deck_duplicate_slide_t', 'request_min_size': 48, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03010003: {'op_id': 50397187, 'macro': 'OPENXML_OP_DECK_SLIDES_DELETE_SLIDE', 'op_key': 'deck.slides.delete_slide', 'domain': 'deck', 'partition': 'deck.slides', 'legacy_name': 'deck.op:delete_slide', 'wire_name': 'deck.delete_slide', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckDeleteSlide', 'request_c_type': 'openxml_cmd_deck_delete_slide_t', 'request_min_size': 40, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03010004: {'op_id': 50397188, 'macro': 'OPENXML_OP_DECK_SLIDES_MOVE_SLIDE', 'op_key': 'deck.slides.move_slide', 'domain': 'deck', 'partition': 'deck.slides', 'legacy_name': 'deck.op:move_slide', 'wire_name': 'deck.move_slide', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdDeckMoveSlide', 'request_c_type': 'openxml_cmd_deck_move_slide_t', 'request_min_size': 64, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03010005: {'op_id': 50397189, 'macro': 'OPENXML_OP_DECK_SLIDES_IMPORT_SLIDE', 'op_key': 'deck.slides.import_slide', 'domain': 'deck', 'partition': 'deck.slides', 'legacy_name': 'deck.op:import_slide', 'wire_name': 'deck.import_slide', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdDeckImportSlide', 'request_c_type': 'openxml_cmd_deck_import_slide_t', 'request_min_size': 72, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03010006: {'op_id': 50397190, 'macro': 'OPENXML_OP_DECK_SLIDES_SET_SLIDE_SIZE', 'op_key': 'deck.slides.set_slide_size', 'domain': 'deck', 'partition': 'deck.slides', 'legacy_name': 'deck.op:set_slide_size', 'wire_name': 'deck.set_slide_size', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckSetSlideSize', 'request_c_type': 'openxml_cmd_deck_set_slide_size_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03010007: {'op_id': 50397191, 'macro': 'OPENXML_OP_DECK_SLIDES_SET_SLIDE_HIDDEN', 'op_key': 'deck.slides.set_slide_hidden', 'domain': 'deck', 'partition': 'deck.slides', 'legacy_name': 'deck.op:set_slide_hidden', 'wire_name': 'deck.set_slide_hidden', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckSetSlideHidden', 'request_c_type': 'openxml_cmd_deck_set_slide_hidden_t', 'request_min_size': 48, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03010008: {'op_id': 50397192, 'macro': 'OPENXML_OP_DECK_SLIDES_SET_SLIDE_BACKGROUND', 'op_key': 'deck.slides.set_slide_background', 'domain': 'deck', 'partition': 'deck.slides', 'legacy_name': 'deck.op:set_slide_background', 'wire_name': 'deck.set_slide_background', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckSetSlideBackground', 'request_c_type': 'openxml_cmd_deck_set_slide_background_t', 'request_min_size': 104, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03010009: {'op_id': 50397193, 'macro': 'OPENXML_OP_DECK_SLIDES_LIST_LAYOUTS', 'op_key': 'deck.slides.list_layouts', 'domain': 'deck', 'partition': 'deck.slides', 'legacy_name': 'deck.op:list_layouts', 'wire_name': 'deck.list_layouts', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdDeckListLayouts', 'request_c_type': 'openxml_cmd_deck_list_layouts_t', 'request_min_size': 24, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x0301000A: {'op_id': 50397194, 'macro': 'OPENXML_OP_DECK_SLIDES_INSPECT_THEME', 'op_key': 'deck.slides.inspect_theme', 'domain': 'deck', 'partition': 'deck.slides', 'legacy_name': 'deck.op:inspect_theme', 'wire_name': 'deck.inspect_theme', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdDeckInspectTheme', 'request_c_type': 'openxml_cmd_deck_inspect_theme_t', 'request_min_size': 32, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x0301000B: {'op_id': 50397195, 'macro': 'OPENXML_OP_DECK_SLIDES_INSPECT_SLIDE', 'op_key': 'deck.slides.inspect_slide', 'domain': 'deck', 'partition': 'deck.slides', 'legacy_name': 'deck.op:inspect_slide', 'wire_name': 'deck.inspect_slide', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdDeckInspectSlide', 'request_c_type': 'openxml_cmd_deck_inspect_slide_t', 'request_min_size': 64, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x0301000C: {'op_id': 50397196, 'macro': 'OPENXML_OP_DECK_SLIDES_SET_THEME_COLORS_FONTS', 'op_key': 'deck.slides.set_theme_colors_fonts', 'domain': 'deck', 'partition': 'deck.slides', 'legacy_name': '', 'wire_name': 'deck.set_theme_colors_fonts', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdDeckSetThemeColorsFonts', 'request_c_type': 'openxml_cmd_deck_set_theme_colors_fonts_t', 'request_min_size': 176, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x0301000D: {'op_id': 50397197, 'macro': 'OPENXML_OP_DECK_SLIDES_EDIT_MASTER_LAYOUT', 'op_key': 'deck.slides.edit_master_layout', 'domain': 'deck', 'partition': 'deck.slides', 'legacy_name': '', 'wire_name': 'deck.edit_master_layout', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdDeckEditMasterLayout', 'request_c_type': 'openxml_cmd_deck_edit_master_layout_t', 'request_min_size': 152, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x0301000E: {'op_id': 50397198, 'macro': 'OPENXML_OP_DECK_SLIDES_CLONE_LAYOUT', 'op_key': 'deck.slides.clone_layout', 'domain': 'deck', 'partition': 'deck.slides', 'legacy_name': '', 'wire_name': 'deck.clone_layout', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckCloneLayout', 'request_c_type': 'openxml_cmd_deck_clone_layout_t', 'request_min_size': 96, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03020001: {'op_id': 50462721, 'macro': 'OPENXML_OP_DECK_TEXT_SET_PLACEHOLDER_TEXT', 'op_key': 'deck.text.set_placeholder_text', 'domain': 'deck', 'partition': 'deck.text', 'legacy_name': 'deck.op:set_placeholder_text', 'wire_name': 'deck.set_placeholder_text', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdDeckSetPlaceholderText', 'request_c_type': 'openxml_cmd_deck_set_placeholder_text_t', 'request_min_size': 80, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03020002: {'op_id': 50462722, 'macro': 'OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT', 'op_key': 'deck.text.set_shape_text', 'domain': 'deck', 'partition': 'deck.text', 'legacy_name': 'deck.op:set_shape_text', 'wire_name': 'deck.set_shape_text', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdDeckSetShapeText', 'request_c_type': 'openxml_cmd_deck_set_shape_text_t', 'request_min_size': 280, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03020003: {'op_id': 50462723, 'macro': 'OPENXML_OP_DECK_TEXT_READ_TEXT', 'op_key': 'deck.text.read_text', 'domain': 'deck', 'partition': 'deck.text', 'legacy_name': 'deck.op:read_text', 'wire_name': 'deck.read_text', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdDeckReadText', 'request_c_type': 'openxml_cmd_deck_read_text_t', 'request_min_size': 64, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x03020004: {'op_id': 50462724, 'macro': 'OPENXML_OP_DECK_TEXT_REPLACE_TEXT', 'op_key': 'deck.text.replace_text', 'domain': 'deck', 'partition': 'deck.text', 'legacy_name': 'deck.op:replace_text', 'wire_name': 'deck.replace_text', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckReplaceText', 'request_c_type': 'openxml_cmd_deck_replace_text_t', 'request_min_size': 96, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03020005: {'op_id': 50462725, 'macro': 'OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX', 'op_key': 'deck.text.add_text_box', 'domain': 'deck', 'partition': 'deck.text', 'legacy_name': 'deck.op:add_text_box', 'wire_name': 'deck.add_text_box', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdDeckAddTextBox', 'request_c_type': 'openxml_cmd_deck_add_text_box_t', 'request_min_size': 296, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03020006: {'op_id': 50462726, 'macro': 'OPENXML_OP_DECK_TEXT_FILL_TEMPLATE', 'op_key': 'deck.text.fill_template', 'domain': 'deck', 'partition': 'deck.text', 'legacy_name': 'deck.op:fill_template', 'wire_name': 'deck.fill_template', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdDeckFillTemplate', 'request_c_type': 'openxml_cmd_deck_fill_template_t', 'request_min_size': 40, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03020007: {'op_id': 50462727, 'macro': 'OPENXML_OP_DECK_TEXT_BIND_SLIDE_DATA', 'op_key': 'deck.text.bind_slide_data', 'domain': 'deck', 'partition': 'deck.text', 'legacy_name': 'deck.op:bind_slide_data', 'wire_name': 'deck.bind_slide_data', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdDeckBindSlideData', 'request_c_type': 'openxml_cmd_deck_bind_slide_data_t', 'request_min_size': 32, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03020008: {'op_id': 50462728, 'macro': 'OPENXML_OP_DECK_TEXT_SET_LIST_STYLE', 'op_key': 'deck.text.set_list_style', 'domain': 'deck', 'partition': 'deck.text', 'legacy_name': 'deck.op:set_list_style', 'wire_name': 'deck.set_list_style', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdDeckSetListStyle', 'request_c_type': 'openxml_cmd_deck_set_list_style_t', 'request_min_size': 80, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03030001: {'op_id': 50528257, 'macro': 'OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE', 'op_key': 'deck.shapes_layout.add_shape', 'domain': 'deck', 'partition': 'deck.shapes_layout', 'legacy_name': 'deck.op:add_shape', 'wire_name': 'deck.add_shape', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdDeckAddShape', 'request_c_type': 'openxml_cmd_deck_add_shape_t', 'request_min_size': 352, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03030002: {'op_id': 50528258, 'macro': 'OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_FILL', 'op_key': 'deck.shapes_layout.set_shape_fill', 'domain': 'deck', 'partition': 'deck.shapes_layout', 'legacy_name': 'deck.op:set_shape_fill', 'wire_name': 'deck.set_shape_fill', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdDeckSetShapeFill', 'request_c_type': 'openxml_cmd_deck_set_shape_fill_t', 'request_min_size': 48, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03030003: {'op_id': 50528259, 'macro': 'OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_SHADOW', 'op_key': 'deck.shapes_layout.set_shape_shadow', 'domain': 'deck', 'partition': 'deck.shapes_layout', 'legacy_name': 'deck.op:set_shape_shadow', 'wire_name': 'deck.set_shape_shadow', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdDeckSetShapeShadow', 'request_c_type': 'openxml_cmd_deck_set_shape_shadow_t', 'request_min_size': 48, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03030004: {'op_id': 50528260, 'macro': 'OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_GEOMETRY', 'op_key': 'deck.shapes_layout.set_shape_geometry', 'domain': 'deck', 'partition': 'deck.shapes_layout', 'legacy_name': 'deck.op:set_shape_geometry', 'wire_name': 'deck.set_shape_geometry', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckSetShapeGeometry', 'request_c_type': 'openxml_cmd_deck_set_shape_geometry_t', 'request_min_size': 64, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03030005: {'op_id': 50528261, 'macro': 'OPENXML_OP_DECK_SHAPES_LAYOUT_DELETE_SHAPE', 'op_key': 'deck.shapes_layout.delete_shape', 'domain': 'deck', 'partition': 'deck.shapes_layout', 'legacy_name': 'deck.op:delete_shape', 'wire_name': 'deck.delete_shape', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckDeleteShape', 'request_c_type': 'openxml_cmd_deck_delete_shape_t', 'request_min_size': 40, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03030006: {'op_id': 50528262, 'macro': 'OPENXML_OP_DECK_SHAPES_LAYOUT_GROUP_SHAPES', 'op_key': 'deck.shapes_layout.group_shapes', 'domain': 'deck', 'partition': 'deck.shapes_layout', 'legacy_name': 'deck.op:group_shapes', 'wire_name': 'deck.group_shapes', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckGroupShapes', 'request_c_type': 'openxml_cmd_deck_group_shapes_t', 'request_min_size': 72, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03030007: {'op_id': 50528263, 'macro': 'OPENXML_OP_DECK_SHAPES_LAYOUT_UNGROUP_SHAPE', 'op_key': 'deck.shapes_layout.ungroup_shape', 'domain': 'deck', 'partition': 'deck.shapes_layout', 'legacy_name': 'deck.op:ungroup_shape', 'wire_name': 'deck.ungroup_shape', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckUngroupShape', 'request_c_type': 'openxml_cmd_deck_ungroup_shape_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03030008: {'op_id': 50528264, 'macro': 'OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_CONNECTOR', 'op_key': 'deck.shapes_layout.add_connector', 'domain': 'deck', 'partition': 'deck.shapes_layout', 'legacy_name': 'deck.op:add_connector', 'wire_name': 'deck.add_connector', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdDeckAddConnector', 'request_c_type': 'openxml_cmd_deck_add_connector_t', 'request_min_size': 128, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03030009: {'op_id': 50528265, 'macro': 'OPENXML_OP_DECK_SHAPES_LAYOUT_BIND_CONNECTOR', 'op_key': 'deck.shapes_layout.bind_connector', 'domain': 'deck', 'partition': 'deck.shapes_layout', 'legacy_name': 'deck.op:bind_connector', 'wire_name': 'deck.bind_connector', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdDeckBindConnector', 'request_c_type': 'openxml_cmd_deck_bind_connector_t', 'request_min_size': 64, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x0303000A: {'op_id': 50528266, 'macro': 'OPENXML_OP_DECK_SHAPES_LAYOUT_ALIGN_SHAPES', 'op_key': 'deck.shapes_layout.align_shapes', 'domain': 'deck', 'partition': 'deck.shapes_layout', 'legacy_name': 'deck.op:align_shapes', 'wire_name': 'deck.align_shapes', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckAlignShapes', 'request_c_type': 'openxml_cmd_deck_align_shapes_t', 'request_min_size': 88, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x0303000B: {'op_id': 50528267, 'macro': 'OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_HYPERLINK', 'op_key': 'deck.shapes_layout.set_shape_hyperlink', 'domain': 'deck', 'partition': 'deck.shapes_layout', 'legacy_name': 'deck.op:set_shape_hyperlink', 'wire_name': 'deck.set_shape_hyperlink', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckSetShapeHyperlink', 'request_c_type': 'openxml_cmd_deck_set_shape_hyperlink_t', 'request_min_size': 112, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x0303000C: {'op_id': 50528268, 'macro': 'OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_ZORDER', 'op_key': 'deck.shapes_layout.set_shape_zorder', 'domain': 'deck', 'partition': 'deck.shapes_layout', 'legacy_name': 'deck.op:set_shape_zorder', 'wire_name': 'deck.set_shape_zorder', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckSetShapeZorder', 'request_c_type': 'openxml_cmd_deck_set_shape_zorder_t', 'request_min_size': 64, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x0303000D: {'op_id': 50528269, 'macro': 'OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_METADATA', 'op_key': 'deck.shapes_layout.set_shape_metadata', 'domain': 'deck', 'partition': 'deck.shapes_layout', 'legacy_name': 'deck.op:set_shape_metadata', 'wire_name': 'deck.set_shape_metadata', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckSetShapeMetadata', 'request_c_type': 'openxml_cmd_deck_set_shape_metadata_t', 'request_min_size': 96, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03040001: {'op_id': 50593793, 'macro': 'OPENXML_OP_DECK_TABLES_ADD_TABLE', 'op_key': 'deck.tables.add_table', 'domain': 'deck', 'partition': 'deck.tables', 'legacy_name': 'deck.op:add_table', 'wire_name': 'deck.add_table', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdDeckAddTable', 'request_c_type': 'openxml_cmd_deck_add_table_t', 'request_min_size': 80, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03040002: {'op_id': 50593794, 'macro': 'OPENXML_OP_DECK_TABLES_UPDATE_TABLE_CELLS', 'op_key': 'deck.tables.update_table_cells', 'domain': 'deck', 'partition': 'deck.tables', 'legacy_name': 'deck.op:update_table_cells', 'wire_name': 'deck.update_table_cells', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdDeckUpdateTableCells', 'request_c_type': 'openxml_cmd_deck_update_table_cells_t', 'request_min_size': 96, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03040003: {'op_id': 50593795, 'macro': 'OPENXML_OP_DECK_TABLES_MERGE_TABLE_CELLS', 'op_key': 'deck.tables.merge_table_cells', 'domain': 'deck', 'partition': 'deck.tables', 'legacy_name': 'deck.op:merge_table_cells', 'wire_name': 'deck.merge_table_cells', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckMergeTableCells', 'request_c_type': 'openxml_cmd_deck_merge_table_cells_t', 'request_min_size': 64, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03040004: {'op_id': 50593796, 'macro': 'OPENXML_OP_DECK_TABLES_INSERT_TABLE_ROWS', 'op_key': 'deck.tables.insert_table_rows', 'domain': 'deck', 'partition': 'deck.tables', 'legacy_name': 'deck.op:insert_table_rows', 'wire_name': 'deck.insert_table_rows', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdDeckInsertTableRows', 'request_c_type': 'openxml_cmd_deck_insert_table_rows_t', 'request_min_size': 96, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03040005: {'op_id': 50593797, 'macro': 'OPENXML_OP_DECK_TABLES_DELETE_TABLE_ROWS', 'op_key': 'deck.tables.delete_table_rows', 'domain': 'deck', 'partition': 'deck.tables', 'legacy_name': 'deck.op:delete_table_rows', 'wire_name': 'deck.delete_table_rows', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckDeleteTableRows', 'request_c_type': 'openxml_cmd_deck_delete_table_rows_t', 'request_min_size': 80, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03040006: {'op_id': 50593798, 'macro': 'OPENXML_OP_DECK_TABLES_INSERT_TABLE_COLUMNS', 'op_key': 'deck.tables.insert_table_columns', 'domain': 'deck', 'partition': 'deck.tables', 'legacy_name': 'deck.op:insert_table_columns', 'wire_name': 'deck.insert_table_columns', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdDeckInsertTableColumns', 'request_c_type': 'openxml_cmd_deck_insert_table_columns_t', 'request_min_size': 80, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03040007: {'op_id': 50593799, 'macro': 'OPENXML_OP_DECK_TABLES_DELETE_TABLE_COLUMNS', 'op_key': 'deck.tables.delete_table_columns', 'domain': 'deck', 'partition': 'deck.tables', 'legacy_name': 'deck.op:delete_table_columns', 'wire_name': 'deck.delete_table_columns', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckDeleteTableColumns', 'request_c_type': 'openxml_cmd_deck_delete_table_columns_t', 'request_min_size': 64, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03040008: {'op_id': 50593800, 'macro': 'OPENXML_OP_DECK_TABLES_INSPECT_TABLE', 'op_key': 'deck.tables.inspect_table', 'domain': 'deck', 'partition': 'deck.tables', 'legacy_name': 'deck.op:inspect_table', 'wire_name': 'deck.inspect_table', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdDeckInspectTable', 'request_c_type': 'openxml_cmd_deck_inspect_table_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x03050001: {'op_id': 50659329, 'macro': 'OPENXML_OP_DECK_MEDIA_CHARTS_ADD_IMAGE', 'op_key': 'deck.media_charts.add_image', 'domain': 'deck', 'partition': 'deck.media_charts', 'legacy_name': 'deck.op:add_image', 'wire_name': 'deck.add_image', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckAddImage', 'request_c_type': 'openxml_cmd_deck_add_image_t', 'request_min_size': 128, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03050002: {'op_id': 50659330, 'macro': 'OPENXML_OP_DECK_MEDIA_CHARTS_REPLACE_IMAGE', 'op_key': 'deck.media_charts.replace_image', 'domain': 'deck', 'partition': 'deck.media_charts', 'legacy_name': 'deck.op:replace_image', 'wire_name': 'deck.replace_image', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckReplaceImage', 'request_c_type': 'openxml_cmd_deck_replace_image_t', 'request_min_size': 72, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03050003: {'op_id': 50659331, 'macro': 'OPENXML_OP_DECK_MEDIA_CHARTS_SET_IMAGE_CROP', 'op_key': 'deck.media_charts.set_image_crop', 'domain': 'deck', 'partition': 'deck.media_charts', 'legacy_name': 'deck.op:set_image_crop', 'wire_name': 'deck.set_image_crop', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckSetImageCrop', 'request_c_type': 'openxml_cmd_deck_set_image_crop_t', 'request_min_size': 72, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03050004: {'op_id': 50659332, 'macro': 'OPENXML_OP_DECK_MEDIA_CHARTS_EXTRACT_IMAGES', 'op_key': 'deck.media_charts.extract_images', 'domain': 'deck', 'partition': 'deck.media_charts', 'legacy_name': 'deck.op:extract_images', 'wire_name': 'deck.extract_images', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdDeckExtractImages', 'request_c_type': 'openxml_cmd_deck_extract_images_t', 'request_min_size': 48, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x03050005: {'op_id': 50659333, 'macro': 'OPENXML_OP_DECK_MEDIA_CHARTS_ADD_OLE_OBJECT', 'op_key': 'deck.media_charts.add_ole_object', 'domain': 'deck', 'partition': 'deck.media_charts', 'legacy_name': 'deck.op:add_ole_object', 'wire_name': 'deck.add_ole_object', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdDeckAddOleObject', 'request_c_type': 'openxml_cmd_deck_add_ole_object_t', 'request_min_size': 160, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03050006: {'op_id': 50659334, 'macro': 'OPENXML_OP_DECK_MEDIA_CHARTS_ADD_CHART', 'op_key': 'deck.media_charts.add_chart', 'domain': 'deck', 'partition': 'deck.media_charts', 'legacy_name': 'deck.op:add_chart', 'wire_name': 'deck.add_chart', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdDeckAddChart', 'request_c_type': 'openxml_cmd_deck_add_chart_t', 'request_min_size': 144, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03050007: {'op_id': 50659335, 'macro': 'OPENXML_OP_DECK_MEDIA_CHARTS_UPDATE_CHART_DATA', 'op_key': 'deck.media_charts.update_chart_data', 'domain': 'deck', 'partition': 'deck.media_charts', 'legacy_name': 'deck.op:update_chart_data', 'wire_name': 'deck.update_chart_data', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'B_FLAT_NODE_POOL', 'request_type': 'CmdDeckUpdateChartData', 'request_c_type': 'openxml_cmd_deck_update_chart_data_t', 'request_min_size': 120, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03050008: {'op_id': 50659336, 'macro': 'OPENXML_OP_DECK_MEDIA_CHARTS_INSPECT_CHART', 'op_key': 'deck.media_charts.inspect_chart', 'domain': 'deck', 'partition': 'deck.media_charts', 'legacy_name': 'deck.op:inspect_chart', 'wire_name': 'deck.inspect_chart', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdDeckInspectChart', 'request_c_type': 'openxml_cmd_deck_inspect_chart_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x03050009: {'op_id': 50659337, 'macro': 'OPENXML_OP_DECK_MEDIA_CHARTS_INSPECT_SMARTART', 'op_key': 'deck.media_charts.inspect_smartart', 'domain': 'deck', 'partition': 'deck.media_charts', 'legacy_name': '', 'wire_name': 'deck.inspect_smartart', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdDeckInspectSmartArt', 'request_c_type': 'openxml_cmd_deck_inspect_smart_art_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x0305000A: {'op_id': 50659338, 'macro': 'OPENXML_OP_DECK_MEDIA_CHARTS_EDIT_SMARTART', 'op_key': 'deck.media_charts.edit_smartart', 'domain': 'deck', 'partition': 'deck.media_charts', 'legacy_name': '', 'wire_name': 'deck.edit_smartart', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckEditSmartArt', 'request_c_type': 'openxml_cmd_deck_edit_smart_art_t', 'request_min_size': 184, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x0305000B: {'op_id': 50659339, 'macro': 'OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA', 'op_key': 'deck.media_charts.add_av_media', 'domain': 'deck', 'partition': 'deck.media_charts', 'legacy_name': '', 'wire_name': 'deck.add_av_media', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckAddAvMedia', 'request_c_type': 'openxml_cmd_deck_add_av_media_t', 'request_min_size': 176, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03060001: {'op_id': 50724865, 'macro': 'OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_SLIDE_NOTES', 'op_key': 'deck.review_delivery.manage_slide_notes', 'domain': 'deck', 'partition': 'deck.review_delivery', 'legacy_name': 'deck.op:manage_slide_notes', 'wire_name': 'deck.manage_slide_notes', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckManageSlideNotes', 'request_c_type': 'openxml_cmd_deck_manage_slide_notes_t', 'request_min_size': 64, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03060002: {'op_id': 50724866, 'macro': 'OPENXML_OP_DECK_REVIEW_DELIVERY_SET_TRANSITION', 'op_key': 'deck.review_delivery.set_transition', 'domain': 'deck', 'partition': 'deck.review_delivery', 'legacy_name': 'deck.op:set_transition', 'wire_name': 'deck.set_transition', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckSetTransition', 'request_c_type': 'openxml_cmd_deck_set_transition_t', 'request_min_size': 96, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03060003: {'op_id': 50724867, 'macro': 'OPENXML_OP_DECK_REVIEW_DELIVERY_ADD_ANIMATION', 'op_key': 'deck.review_delivery.add_animation', 'domain': 'deck', 'partition': 'deck.review_delivery', 'legacy_name': 'deck.op:add_animation', 'wire_name': 'deck.add_animation', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckAddAnimation', 'request_c_type': 'openxml_cmd_deck_add_animation_t', 'request_min_size': 112, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03060004: {'op_id': 50724868, 'macro': 'OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_COMMENTS', 'op_key': 'deck.review_delivery.manage_comments', 'domain': 'deck', 'partition': 'deck.review_delivery', 'legacy_name': 'deck.op:manage_comments', 'wire_name': 'deck.manage_comments', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckManageComments', 'request_c_type': 'openxml_cmd_deck_manage_comments_t', 'request_min_size': 152, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03060005: {'op_id': 50724869, 'macro': 'OPENXML_OP_DECK_REVIEW_DELIVERY_INSPECT_ANIMATIONS', 'op_key': 'deck.review_delivery.inspect_animations', 'domain': 'deck', 'partition': 'deck.review_delivery', 'legacy_name': '', 'wire_name': 'deck.inspect_animations', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdDeckInspectAnimations', 'request_c_type': 'openxml_cmd_deck_inspect_animations_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x03060006: {'op_id': 50724870, 'macro': 'OPENXML_OP_DECK_REVIEW_DELIVERY_REMOVE_ANIMATION', 'op_key': 'deck.review_delivery.remove_animation', 'domain': 'deck', 'partition': 'deck.review_delivery', 'legacy_name': '', 'wire_name': 'deck.remove_animation', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdDeckRemoveAnimation', 'request_c_type': 'openxml_cmd_deck_remove_animation_t', 'request_min_size': 64, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x03070001: {'op_id': 50790401, 'macro': 'OPENXML_OP_DECK_READER_READ_SLIDE', 'op_key': 'deck.reader.read_slide', 'domain': 'deck', 'partition': 'deck.reader', 'legacy_name': '', 'wire_name': 'deck.read_slide', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdDeckReadSlide', 'request_c_type': 'openxml_cmd_deck_read_slide_t', 'request_min_size': 32, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x04010001: {'op_id': 67174401, 'macro': 'OPENXML_OP_PACKAGE_METADATA_GET_CORE_PROPERTIES', 'op_key': 'package.metadata.get_core_properties', 'domain': 'package', 'partition': 'package.metadata', 'legacy_name': 'package.op:get_core_properties', 'wire_name': 'package.get_core_properties', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdPackageGetCoreProperties', 'request_c_type': 'openxml_cmd_package_get_core_properties_t', 'request_min_size': 24, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x04010002: {'op_id': 67174402, 'macro': 'OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES', 'op_key': 'package.metadata.set_core_properties', 'domain': 'package', 'partition': 'package.metadata', 'legacy_name': 'package.op:set_core_properties', 'wire_name': 'package.set_core_properties', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdPackageSetCoreProperties', 'request_c_type': 'openxml_cmd_package_set_core_properties_t', 'request_min_size': 136, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x04010003: {'op_id': 67174403, 'macro': 'OPENXML_OP_PACKAGE_METADATA_REMOVE_PERSONAL_INFO', 'op_key': 'package.metadata.remove_personal_info', 'domain': 'package', 'partition': 'package.metadata', 'legacy_name': 'package.op:remove_personal_info', 'wire_name': 'package.remove_personal_info', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdPackageRemovePersonalInfo', 'request_c_type': 'openxml_cmd_package_remove_personal_info_t', 'request_min_size': 40, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x04010004: {'op_id': 67174404, 'macro': 'OPENXML_OP_PACKAGE_METADATA_REMOVE_COMMENTS', 'op_key': 'package.metadata.remove_comments', 'domain': 'package', 'partition': 'package.metadata', 'legacy_name': 'package.op:remove_comments', 'wire_name': 'package.remove_comments', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdPackageRemoveComments', 'request_c_type': 'openxml_cmd_package_remove_comments_t', 'request_min_size': 24, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x04010005: {'op_id': 67174405, 'macro': 'OPENXML_OP_PACKAGE_METADATA_COPY_PACKAGE', 'op_key': 'package.metadata.copy_package', 'domain': 'package', 'partition': 'package.metadata', 'legacy_name': 'package.op:copy_package', 'wire_name': 'package.copy_package', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdPackageCopyPackage', 'request_c_type': 'openxml_cmd_package_copy_package_t', 'request_min_size': 48, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x04020001: {'op_id': 67239937, 'macro': 'OPENXML_OP_PACKAGE_INSPECT_VALIDATE', 'op_key': 'package.inspect.validate', 'domain': 'package', 'partition': 'package.inspect', 'legacy_name': 'package.op:validate', 'wire_name': 'package.validate', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdPackageValidate', 'request_c_type': 'openxml_cmd_package_validate_t', 'request_min_size': 48, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x04020002: {'op_id': 67239938, 'macro': 'OPENXML_OP_PACKAGE_INSPECT_SCAN_PLACEHOLDERS', 'op_key': 'package.inspect.scan_placeholders', 'domain': 'package', 'partition': 'package.inspect', 'legacy_name': 'package.op:scan_placeholders', 'wire_name': 'package.scan_placeholders', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdPackageScanPlaceholders', 'request_c_type': 'openxml_cmd_package_scan_placeholders_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x04020003: {'op_id': 67239939, 'macro': 'OPENXML_OP_PACKAGE_INSPECT_LIST_PARTS', 'op_key': 'package.inspect.list_parts', 'domain': 'package', 'partition': 'package.inspect', 'legacy_name': 'package.op:list_parts', 'wire_name': 'package.list_parts', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdPackageListParts', 'request_c_type': 'openxml_cmd_package_list_parts_t', 'request_min_size': 56, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x04020004: {'op_id': 67239940, 'macro': 'OPENXML_OP_PACKAGE_INSPECT_READ_PART_XML', 'op_key': 'package.inspect.read_part_xml', 'domain': 'package', 'partition': 'package.inspect', 'legacy_name': 'package.op:read_part_xml', 'wire_name': 'package.read_part_xml', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdPackageReadPartXml', 'request_c_type': 'openxml_cmd_package_read_part_xml_t', 'request_min_size': 48, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x04020005: {'op_id': 67239941, 'macro': 'OPENXML_OP_PACKAGE_INSPECT_WRITE_PART_XML', 'op_key': 'package.inspect.write_part_xml', 'domain': 'package', 'partition': 'package.inspect', 'legacy_name': 'package.op:write_part_xml', 'wire_name': 'package.write_part_xml', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdPackageWritePartXml', 'request_c_type': 'openxml_cmd_package_write_part_xml_t', 'request_min_size': 80, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x04030001: {'op_id': 67305473, 'macro': 'OPENXML_OP_PACKAGE_RESOURCES_ADD_IMAGE_RESOURCE', 'op_key': 'package.resources.add_image_resource', 'domain': 'package', 'partition': 'package.resources', 'legacy_name': 'package.op:add_image_resource', 'wire_name': 'package.add_image_resource', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': True, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdPackageAddImageResource', 'request_c_type': 'openxml_cmd_package_add_image_resource_t', 'request_min_size': 88, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x04040001: {'op_id': 67371009, 'macro': 'OPENXML_OP_PACKAGE_FLAT_OPEN_FLAT_OPC', 'op_key': 'package.flat.open_flat_opc', 'domain': 'package', 'partition': 'package.flat', 'legacy_name': '', 'wire_name': 'package.open_flat_opc', 'mcp_exposure': True, 'mutates': True, 'requires_read_view': False, 'has_handler': False, 'payload_class': 'A_FLAT_COMMAND', 'request_type': 'CmdPackageOpenFlatOpc', 'request_c_type': 'openxml_cmd_package_open_flat_opc_t', 'request_min_size': 48, 'min_abi_minor': 0, 'response_kind': 'edit_receipt', 'view_struct': ''},
    0x04040002: {'op_id': 67371010, 'macro': 'OPENXML_OP_PACKAGE_FLAT_SAVE_FLAT_OPC', 'op_key': 'package.flat.save_flat_opc', 'domain': 'package', 'partition': 'package.flat', 'legacy_name': '', 'wire_name': 'package.save_flat_opc', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': False, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdPackageSaveFlatOpc', 'request_c_type': 'openxml_cmd_package_save_flat_opc_t', 'request_min_size': 24, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
    0x04050001: {'op_id': 67436545, 'macro': 'OPENXML_OP_PACKAGE_LIVE_PATCH_INTENT', 'op_key': 'package.live.patch_intent', 'domain': 'package', 'partition': 'package.live', 'legacy_name': '', 'wire_name': 'package.patch_intent', 'mcp_exposure': True, 'mutates': False, 'requires_read_view': True, 'has_handler': True, 'payload_class': 'C_ARENA_RESULT', 'request_type': 'CmdPackagePatchIntent', 'request_c_type': 'openxml_cmd_package_patch_intent_t', 'request_min_size': 64, 'min_abi_minor': 0, 'response_kind': 'opaque_arena_result', 'view_struct': 'ResultView'},
}

OP_BY_NAME: dict[str, int] = {
    "word.styles.inspect": 0x01010001,
    "word.op:inspect_styles": 0x01010001,
    "word.styles.define_style": 0x01010002,
    "word.define_style": 0x01010002,
    "word.op:define_style": 0x01010002,
    "word.styles.inspect_numbering": 0x01010003,
    "word.inspect_numbering": 0x01010003,
    "word.op:inspect_numbering": 0x01010003,
    "word.styles.set_paragraph_numbering": 0x01010004,
    "word.set_paragraph_numbering": 0x01010004,
    "word.op:set_paragraph_numbering": 0x01010004,
    "word.styles.list_fields": 0x01010005,
    "word.list_fields": 0x01010005,
    "word.op:list_fields": 0x01010005,
    "word.styles.move_field": 0x01010006,
    "word.move_field": 0x01010006,
    "word.op:move_field": 0x01010006,
    "word.styles.update_field": 0x01010007,
    "word.update_field": 0x01010007,
    "word.op:update_field": 0x01010007,
    "word.styles.validate_references": 0x01010008,
    "word.validate_references": 0x01010008,
    "word.op:validate_references": 0x01010008,
    "word.styles.add_toc": 0x01010009,
    "word.add_toc": 0x01010009,
    "word.op:add_toc": 0x01010009,
    "word.styles.add_footnote": 0x0101000A,
    "word.add_footnote": 0x0101000A,
    "word.op:add_footnote": 0x0101000A,
    "word.styles.add_caption": 0x0101000B,
    "word.add_caption": 0x0101000B,
    "word.op:add_caption": 0x0101000B,
    "word.styles.inspect_notes": 0x0101000C,
    "word.inspect_notes": 0x0101000C,
    "word.styles.manage_notes": 0x0101000D,
    "word.manage_notes": 0x0101000D,
    "word.text.add_paragraph": 0x01020001,
    "word.add_paragraph": 0x01020001,
    "word.op:add_paragraph": 0x01020001,
    "word.text.add_heading": 0x01020002,
    "word.add_heading": 0x01020002,
    "word.op:add_heading": 0x01020002,
    "word.text.set_text": 0x01020003,
    "word.set_text": 0x01020003,
    "word.op:set_text": 0x01020003,
    "word.text.replace_text": 0x01020004,
    "word.replace_text": 0x01020004,
    "word.op:replace_text": 0x01020004,
    "word.text.format_text_range": 0x01020005,
    "word.format_text_range": 0x01020005,
    "word.op:format_text_range": 0x01020005,
    "word.text.apply_style": 0x01020006,
    "word.apply_style": 0x01020006,
    "word.op:apply_style": 0x01020006,
    "word.text.add_list": 0x01020007,
    "word.add_list": 0x01020007,
    "word.op:add_list": 0x01020007,
    "word.text.add_markdown": 0x01020008,
    "word.add_markdown": 0x01020008,
    "word.op:add_markdown": 0x01020008,
    "word.text.inspect_text": 0x01020009,
    "word.inspect_text": 0x01020009,
    "word.op:inspect_text": 0x01020009,
    "word.text.manage_hyperlinks": 0x0102000A,
    "word.manage_hyperlinks": 0x0102000A,
    "word.op:manage_hyperlinks": 0x0102000A,
    "word.text.replace_textbox_text": 0x0102000B,
    "word.replace_textbox_text": 0x0102000B,
    "word.tables.add_table": 0x01030001,
    "word.add_table": 0x01030001,
    "word.op:add_table": 0x01030001,
    "word.tables.inspect_table": 0x01030002,
    "word.inspect_table": 0x01030002,
    "word.op:inspect_table": 0x01030002,
    "word.tables.update_table_cells": 0x01030003,
    "word.update_table_cells": 0x01030003,
    "word.op:update_table_cells": 0x01030003,
    "word.table.insert_columns": 0x01030004,
    "word.insert_table_columns": 0x01030004,
    "word.op:insert_table_columns": 0x01030004,
    "word.tables.insert_table_rows": 0x01030005,
    "word.insert_table_rows": 0x01030005,
    "word.op:insert_table_rows": 0x01030005,
    "word.tables.delete_table_rows": 0x01030006,
    "word.delete_table_rows": 0x01030006,
    "word.op:delete_table_rows": 0x01030006,
    "word.tables.delete_table_columns": 0x01030007,
    "word.delete_table_columns": 0x01030007,
    "word.op:delete_table_columns": 0x01030007,
    "word.tables.merge_table_cells": 0x01030008,
    "word.merge_table_cells": 0x01030008,
    "word.op:merge_table_cells": 0x01030008,
    "word.tables.split_table_cell": 0x01030009,
    "word.split_table_cell": 0x01030009,
    "word.layout.set_header_footer": 0x01040001,
    "word.set_header_footer": 0x01040001,
    "word.op:set_header_footer": 0x01040001,
    "word.layout.configure_section": 0x01040002,
    "word.configure_section": 0x01040002,
    "word.op:configure_section": 0x01040002,
    "word.layout.add_page_break": 0x01040003,
    "word.add_page_break": 0x01040003,
    "word.op:add_page_break": 0x01040003,
    "word.layout.add_watermark": 0x01040004,
    "word.add_watermark": 0x01040004,
    "word.op:add_watermark": 0x01040004,
    "word.layout.inspect_layout": 0x01040005,
    "word.inspect_layout": 0x01040005,
    "word.op:inspect_layout": 0x01040005,
    "word.media.add_image": 0x01050001,
    "word.add_image": 0x01050001,
    "word.op:add_image": 0x01050001,
    "word.media.extract_images": 0x01050002,
    "word.extract_images": 0x01050002,
    "word.op:extract_images": 0x01050002,
    "word.media.add_drawing": 0x01050003,
    "word.add_drawing": 0x01050003,
    "word.op:add_drawing": 0x01050003,
    "word.media.add_chart": 0x01050004,
    "word.add_chart": 0x01050004,
    "word.op:add_chart": 0x01050004,
    "word.media.add_equation": 0x01050005,
    "word.add_equation": 0x01050005,
    "word.op:add_equation": 0x01050005,
    "word.media.add_ole_object": 0x01050006,
    "word.add_ole_object": 0x01050006,
    "word.op:add_ole_object": 0x01050006,
    "word.media.insert_drawing_tree": 0x01050007,
    "word.insert_drawing_tree": 0x01050007,
    "word.media.format_drawing": 0x01050008,
    "word.format_drawing": 0x01050008,
    "word.math.insert_omml": 0x01050009,
    "word.insert_omml": 0x01050009,
    "word.review.add_comment": 0x01060001,
    "word.add_comment": 0x01060001,
    "word.op:add_comment": 0x01060001,
    "word.review.manage_comments": 0x01060002,
    "word.manage_comments": 0x01060002,
    "word.op:manage_comments": 0x01060002,
    "word.review.set_track_revisions": 0x01060003,
    "word.set_track_revisions": 0x01060003,
    "word.op:set_track_revisions": 0x01060003,
    "word.review.manage_revisions": 0x01060004,
    "word.manage_revisions": 0x01060004,
    "word.op:manage_revisions": 0x01060004,
    "word.review.protect_document": 0x01060005,
    "word.protect_document": 0x01060005,
    "word.op:protect_document": 0x01060005,
    "word.review.add_document_task": 0x01060006,
    "word.add_document_task": 0x01060006,
    "word.review.update_document_task": 0x01060007,
    "word.update_document_task": 0x01060007,
    "word.structure.delete_block": 0x01070001,
    "word.delete_block": 0x01070001,
    "word.op:delete_block": 0x01070001,
    "word.structure.move_block": 0x01070002,
    "word.move_block": 0x01070002,
    "word.op:move_block": 0x01070002,
    "word.structure.split_paragraph": 0x01070003,
    "word.split_paragraph": 0x01070003,
    "word.op:split_paragraph": 0x01070003,
    "word.structure.list_bookmarks": 0x01070004,
    "word.list_bookmarks": 0x01070004,
    "word.op:list_bookmarks": 0x01070004,
    "word.structure.replace_bookmark_text": 0x01070005,
    "word.replace_bookmark_text": 0x01070005,
    "word.op:replace_bookmark_text": 0x01070005,
    "word.structure.set_custom_property": 0x01070006,
    "word.set_custom_property": 0x01070006,
    "word.op:set_custom_property": 0x01070006,
    "word.structure.merge_documents": 0x01070007,
    "word.merge_documents": 0x01070007,
    "word.op:merge_documents": 0x01070007,
    "word.templates.fill_content_control": 0x01080001,
    "word.fill_content_control": 0x01080001,
    "word.op:fill_content_control": 0x01080001,
    "word.templates.add_content_control": 0x01080002,
    "word.add_content_control": 0x01080002,
    "word.op:add_content_control": 0x01080002,
    "word.templates.fill_template": 0x01080003,
    "word.fill_template": 0x01080003,
    "word.op:fill_template": 0x01080003,
    "word.templates.mail_merge": 0x01080004,
    "word.mail_merge": 0x01080004,
    "word.op:mail_merge": 0x01080004,
    "word.templates.manage_custom_xml": 0x01080005,
    "word.manage_custom_xml": 0x01080005,
    "word.op:manage_custom_xml": 0x01080005,
    "word.stories.read_story": 0x01090001,
    "word.read_story": 0x01090001,
    "word.math.inspect_omml": 0x010A0001,
    "word.inspect_omml": 0x010A0001,
    "sheet.cells.append_rows": 0x02010001,
    "sheet.append_rows": 0x02010001,
    "sheet.op:append_rows": 0x02010001,
    "sheet.cells.write_matrix": 0x02010002,
    "sheet.op:set_cells": 0x02010002,
    "sheet.cells.clear_range": 0x02010003,
    "sheet.clear_range": 0x02010003,
    "sheet.op:clear_range": 0x02010003,
    "sheet.cells.unmerge_cells": 0x02010004,
    "sheet.unmerge_cells": 0x02010004,
    "sheet.op:unmerge_cells": 0x02010004,
    "sheet.cells.merge_cells": 0x02010005,
    "sheet.merge_cells": 0x02010005,
    "sheet.op:merge_cells": 0x02010005,
    "sheet.cells.copy_range": 0x02010006,
    "sheet.copy_range": 0x02010006,
    "sheet.op:copy_range": 0x02010006,
    "sheet.cells.move_range": 0x02010007,
    "sheet.move_range": 0x02010007,
    "sheet.op:move_range": 0x02010007,
    "sheet.cells.set_hyperlink": 0x02010008,
    "sheet.set_hyperlink": 0x02010008,
    "sheet.op:set_hyperlink": 0x02010008,
    "sheet.cells.read_range": 0x02010009,
    "sheet.read_range": 0x02010009,
    "sheet.op:read_range": 0x02010009,
    "sheet.cells.fill_template": 0x0201000A,
    "sheet.fill_template": 0x0201000A,
    "sheet.op:fill_template": 0x0201000A,
    "sheet.cells.replace_text": 0x0201000B,
    "sheet.replace_text": 0x0201000B,
    "sheet.op:replace_text": 0x0201000B,
    "sheet.cells.stream_write": 0x0201000C,
    "sheet.stream_write": 0x0201000C,
    "sheet.op:stream_write": 0x0201000C,
    "sheet.cells.stream_read": 0x0201000D,
    "sheet.stream_read": 0x0201000D,
    "sheet.op:stream_read": 0x0201000D,
    "sheet.workbook.add_sheet": 0x02020001,
    "sheet.add_sheet": 0x02020001,
    "sheet.op:add_sheet": 0x02020001,
    "sheet.workbook.rename_sheet": 0x02020002,
    "sheet.rename_sheet": 0x02020002,
    "sheet.op:rename_sheet": 0x02020002,
    "sheet.workbook.delete_sheet": 0x02020003,
    "sheet.delete_sheet": 0x02020003,
    "sheet.op:delete_sheet": 0x02020003,
    "sheet.workbook.set_sheet_properties": 0x02020004,
    "sheet.set_sheet_properties": 0x02020004,
    "sheet.op:set_sheet_properties": 0x02020004,
    "sheet.workbook.set_workbook_view": 0x02020005,
    "sheet.set_workbook_view": 0x02020005,
    "sheet.op:set_workbook_view": 0x02020005,
    "sheet.workbook.move_sheet": 0x02020006,
    "sheet.move_sheet": 0x02020006,
    "sheet.op:move_sheet": 0x02020006,
    "sheet.workbook.copy_sheet": 0x02020007,
    "sheet.copy_sheet": 0x02020007,
    "sheet.op:copy_sheet": 0x02020007,
    "sheet.formulas.set_formula": 0x02030001,
    "sheet.set_formula": 0x02030001,
    "sheet.op:set_formula": 0x02030001,
    "sheet.formulas.fill_formula_down": 0x02030002,
    "sheet.fill_formula_down": 0x02030002,
    "sheet.op:fill_formula_down": 0x02030002,
    "sheet.formulas.calculate": 0x02030003,
    "sheet.calculate": 0x02030003,
    "sheet.op:calculate": 0x02030003,
    "sheet.formulas.manage_defined_names": 0x02030004,
    "sheet.manage_defined_names": 0x02030004,
    "sheet.op:manage_defined_names": 0x02030004,
    "sheet.formulas.inspect_formula": 0x02030005,
    "sheet.inspect_formula": 0x02030005,
    "sheet.op:inspect_formula": 0x02030005,
    "sheet.structure.insert_rows": 0x02040001,
    "sheet.insert_rows": 0x02040001,
    "sheet.op:insert_rows": 0x02040001,
    "sheet.structure.delete_rows": 0x02040002,
    "sheet.delete_rows": 0x02040002,
    "sheet.op:delete_rows": 0x02040002,
    "sheet.structure.set_row_col_state": 0x02040003,
    "sheet.set_row_col_state": 0x02040003,
    "sheet.op:set_row_col_state": 0x02040003,
    "sheet.structure.insert_columns": 0x02040004,
    "sheet.insert_columns": 0x02040004,
    "sheet.op:insert_columns": 0x02040004,
    "sheet.structure.delete_columns": 0x02040005,
    "sheet.delete_columns": 0x02040005,
    "sheet.op:delete_columns": 0x02040005,
    "sheet.structure.set_dimensions": 0x02040006,
    "sheet.set_dimensions": 0x02040006,
    "sheet.op:set_dimensions": 0x02040006,
    "sheet.structure.freeze_panes": 0x02040007,
    "sheet.freeze_panes": 0x02040007,
    "sheet.op:freeze_panes": 0x02040007,
    "sheet.structure.inspect_layout": 0x02040008,
    "sheet.inspect_layout": 0x02040008,
    "sheet.op:inspect_layout": 0x02040008,
    "sheet.tables.add_table": 0x02050001,
    "sheet.add_table": 0x02050001,
    "sheet.op:add_table": 0x02050001,
    "sheet.tables.resize_table": 0x02050002,
    "sheet.resize_table": 0x02050002,
    "sheet.op:resize_table": 0x02050002,
    "sheet.tables.rename_table": 0x02050003,
    "sheet.rename_table": 0x02050003,
    "sheet.op:rename_table": 0x02050003,
    "sheet.tables.bind_table_data": 0x02050004,
    "sheet.bind_table_data": 0x02050004,
    "sheet.op:bind_table_data": 0x02050004,
    "sheet.tables.read_table_data": 0x02050005,
    "sheet.read_table_data": 0x02050005,
    "sheet.op:read_table_data": 0x02050005,
    "sheet.formatting.set_style": 0x02060001,
    "sheet.set_style": 0x02060001,
    "sheet.op:set_style": 0x02060001,
    "sheet.formatting.set_number_format": 0x02060002,
    "sheet.set_number_format": 0x02060002,
    "sheet.op:set_number_format": 0x02060002,
    "sheet.formatting.inspect_styles": 0x02060003,
    "sheet.inspect_styles": 0x02060003,
    "sheet.op:inspect_styles": 0x02060003,
    "sheet.analysis.set_autofilter": 0x02070001,
    "sheet.set_autofilter": 0x02070001,
    "sheet.op:set_autofilter": 0x02070001,
    "sheet.analysis.sort_range": 0x02070002,
    "sheet.sort_range": 0x02070002,
    "sheet.op:sort_range": 0x02070002,
    "sheet.analysis.add_data_validation": 0x02070003,
    "sheet.add_data_validation": 0x02070003,
    "sheet.op:add_data_validation": 0x02070003,
    "sheet.analysis.add_conditional_format": 0x02070004,
    "sheet.add_conditional_format": 0x02070004,
    "sheet.op:add_conditional_format": 0x02070004,
    "sheet.analysis.inspect_objects": 0x02070005,
    "sheet.inspect_objects": 0x02070005,
    "sheet.op:inspect_objects": 0x02070005,
    "sheet.print_protect.protect_sheet": 0x02080001,
    "sheet.protect_sheet": 0x02080001,
    "sheet.op:protect_sheet": 0x02080001,
    "sheet.print_protect.configure_print": 0x02080002,
    "sheet.configure_print": 0x02080002,
    "sheet.op:configure_print": 0x02080002,
    "sheet.review_media.manage_notes": 0x02090001,
    "sheet.manage_notes": 0x02090001,
    "sheet.op:manage_notes": 0x02090001,
    "sheet.review_media.manage_threaded_comments": 0x02090002,
    "sheet.manage_threaded_comments": 0x02090002,
    "sheet.op:manage_threaded_comments": 0x02090002,
    "sheet.review_media.add_chart": 0x02090003,
    "sheet.add_chart": 0x02090003,
    "sheet.op:add_chart": 0x02090003,
    "sheet.review_media.add_image": 0x02090004,
    "sheet.add_image": 0x02090004,
    "sheet.op:add_image": 0x02090004,
    "sheet.review_media.extract_images": 0x02090005,
    "sheet.extract_images": 0x02090005,
    "sheet.op:extract_images": 0x02090005,
    "sheet.review_media.inspect_chart": 0x02090006,
    "sheet.inspect_chart": 0x02090006,
    "sheet.review_media.update_chart_data": 0x02090007,
    "sheet.update_chart_data": 0x02090007,
    "sheet.pivot.add_pivot_table": 0x020A0001,
    "sheet.add_pivot_table": 0x020A0001,
    "sheet.pivot.inspect_pivot": 0x020A0002,
    "sheet.inspect_pivot": 0x020A0002,
    "sheet.pivot.refresh_pivot": 0x020A0003,
    "sheet.refresh_pivot": 0x020A0003,
    "deck.slides.add_slide": 0x03010001,
    "deck.add_slide": 0x03010001,
    "deck.op:add_slide": 0x03010001,
    "deck.slides.duplicate_slide": 0x03010002,
    "deck.duplicate_slide": 0x03010002,
    "deck.op:duplicate_slide": 0x03010002,
    "deck.slides.delete_slide": 0x03010003,
    "deck.delete_slide": 0x03010003,
    "deck.op:delete_slide": 0x03010003,
    "deck.slides.move_slide": 0x03010004,
    "deck.move_slide": 0x03010004,
    "deck.op:move_slide": 0x03010004,
    "deck.slides.import_slide": 0x03010005,
    "deck.import_slide": 0x03010005,
    "deck.op:import_slide": 0x03010005,
    "deck.slides.set_slide_size": 0x03010006,
    "deck.set_slide_size": 0x03010006,
    "deck.op:set_slide_size": 0x03010006,
    "deck.slides.set_slide_hidden": 0x03010007,
    "deck.set_slide_hidden": 0x03010007,
    "deck.op:set_slide_hidden": 0x03010007,
    "deck.slides.set_slide_background": 0x03010008,
    "deck.set_slide_background": 0x03010008,
    "deck.op:set_slide_background": 0x03010008,
    "deck.slides.list_layouts": 0x03010009,
    "deck.list_layouts": 0x03010009,
    "deck.op:list_layouts": 0x03010009,
    "deck.slides.inspect_theme": 0x0301000A,
    "deck.inspect_theme": 0x0301000A,
    "deck.op:inspect_theme": 0x0301000A,
    "deck.slides.inspect_slide": 0x0301000B,
    "deck.inspect_slide": 0x0301000B,
    "deck.op:inspect_slide": 0x0301000B,
    "deck.slides.set_theme_colors_fonts": 0x0301000C,
    "deck.set_theme_colors_fonts": 0x0301000C,
    "deck.slides.edit_master_layout": 0x0301000D,
    "deck.edit_master_layout": 0x0301000D,
    "deck.slides.clone_layout": 0x0301000E,
    "deck.clone_layout": 0x0301000E,
    "deck.text.set_placeholder_text": 0x03020001,
    "deck.set_placeholder_text": 0x03020001,
    "deck.op:set_placeholder_text": 0x03020001,
    "deck.text.set_shape_text": 0x03020002,
    "deck.set_shape_text": 0x03020002,
    "deck.op:set_shape_text": 0x03020002,
    "deck.text.read_text": 0x03020003,
    "deck.read_text": 0x03020003,
    "deck.op:read_text": 0x03020003,
    "deck.text.replace_text": 0x03020004,
    "deck.replace_text": 0x03020004,
    "deck.op:replace_text": 0x03020004,
    "deck.text.add_text_box": 0x03020005,
    "deck.add_text_box": 0x03020005,
    "deck.op:add_text_box": 0x03020005,
    "deck.text.fill_template": 0x03020006,
    "deck.fill_template": 0x03020006,
    "deck.op:fill_template": 0x03020006,
    "deck.text.bind_slide_data": 0x03020007,
    "deck.bind_slide_data": 0x03020007,
    "deck.op:bind_slide_data": 0x03020007,
    "deck.text.set_list_style": 0x03020008,
    "deck.set_list_style": 0x03020008,
    "deck.op:set_list_style": 0x03020008,
    "deck.shapes_layout.add_shape": 0x03030001,
    "deck.add_shape": 0x03030001,
    "deck.op:add_shape": 0x03030001,
    "deck.shapes_layout.set_shape_fill": 0x03030002,
    "deck.set_shape_fill": 0x03030002,
    "deck.op:set_shape_fill": 0x03030002,
    "deck.shapes_layout.set_shape_shadow": 0x03030003,
    "deck.set_shape_shadow": 0x03030003,
    "deck.op:set_shape_shadow": 0x03030003,
    "deck.shapes_layout.set_shape_geometry": 0x03030004,
    "deck.set_shape_geometry": 0x03030004,
    "deck.op:set_shape_geometry": 0x03030004,
    "deck.shapes_layout.delete_shape": 0x03030005,
    "deck.delete_shape": 0x03030005,
    "deck.op:delete_shape": 0x03030005,
    "deck.shapes_layout.group_shapes": 0x03030006,
    "deck.group_shapes": 0x03030006,
    "deck.op:group_shapes": 0x03030006,
    "deck.shapes_layout.ungroup_shape": 0x03030007,
    "deck.ungroup_shape": 0x03030007,
    "deck.op:ungroup_shape": 0x03030007,
    "deck.shapes_layout.add_connector": 0x03030008,
    "deck.add_connector": 0x03030008,
    "deck.op:add_connector": 0x03030008,
    "deck.shapes_layout.bind_connector": 0x03030009,
    "deck.bind_connector": 0x03030009,
    "deck.op:bind_connector": 0x03030009,
    "deck.shapes_layout.align_shapes": 0x0303000A,
    "deck.align_shapes": 0x0303000A,
    "deck.op:align_shapes": 0x0303000A,
    "deck.shapes_layout.set_shape_hyperlink": 0x0303000B,
    "deck.set_shape_hyperlink": 0x0303000B,
    "deck.op:set_shape_hyperlink": 0x0303000B,
    "deck.shapes_layout.set_shape_zorder": 0x0303000C,
    "deck.set_shape_zorder": 0x0303000C,
    "deck.op:set_shape_zorder": 0x0303000C,
    "deck.shapes_layout.set_shape_metadata": 0x0303000D,
    "deck.set_shape_metadata": 0x0303000D,
    "deck.op:set_shape_metadata": 0x0303000D,
    "deck.tables.add_table": 0x03040001,
    "deck.add_table": 0x03040001,
    "deck.op:add_table": 0x03040001,
    "deck.tables.update_table_cells": 0x03040002,
    "deck.update_table_cells": 0x03040002,
    "deck.op:update_table_cells": 0x03040002,
    "deck.tables.merge_table_cells": 0x03040003,
    "deck.merge_table_cells": 0x03040003,
    "deck.op:merge_table_cells": 0x03040003,
    "deck.tables.insert_table_rows": 0x03040004,
    "deck.insert_table_rows": 0x03040004,
    "deck.op:insert_table_rows": 0x03040004,
    "deck.tables.delete_table_rows": 0x03040005,
    "deck.delete_table_rows": 0x03040005,
    "deck.op:delete_table_rows": 0x03040005,
    "deck.tables.insert_table_columns": 0x03040006,
    "deck.insert_table_columns": 0x03040006,
    "deck.op:insert_table_columns": 0x03040006,
    "deck.tables.delete_table_columns": 0x03040007,
    "deck.delete_table_columns": 0x03040007,
    "deck.op:delete_table_columns": 0x03040007,
    "deck.tables.inspect_table": 0x03040008,
    "deck.inspect_table": 0x03040008,
    "deck.op:inspect_table": 0x03040008,
    "deck.media_charts.add_image": 0x03050001,
    "deck.add_image": 0x03050001,
    "deck.op:add_image": 0x03050001,
    "deck.media_charts.replace_image": 0x03050002,
    "deck.replace_image": 0x03050002,
    "deck.op:replace_image": 0x03050002,
    "deck.media_charts.set_image_crop": 0x03050003,
    "deck.set_image_crop": 0x03050003,
    "deck.op:set_image_crop": 0x03050003,
    "deck.media_charts.extract_images": 0x03050004,
    "deck.extract_images": 0x03050004,
    "deck.op:extract_images": 0x03050004,
    "deck.media_charts.add_ole_object": 0x03050005,
    "deck.add_ole_object": 0x03050005,
    "deck.op:add_ole_object": 0x03050005,
    "deck.media_charts.add_chart": 0x03050006,
    "deck.add_chart": 0x03050006,
    "deck.op:add_chart": 0x03050006,
    "deck.media_charts.update_chart_data": 0x03050007,
    "deck.update_chart_data": 0x03050007,
    "deck.op:update_chart_data": 0x03050007,
    "deck.media_charts.inspect_chart": 0x03050008,
    "deck.inspect_chart": 0x03050008,
    "deck.op:inspect_chart": 0x03050008,
    "deck.media_charts.inspect_smartart": 0x03050009,
    "deck.inspect_smartart": 0x03050009,
    "deck.media_charts.edit_smartart": 0x0305000A,
    "deck.edit_smartart": 0x0305000A,
    "deck.media_charts.add_av_media": 0x0305000B,
    "deck.add_av_media": 0x0305000B,
    "deck.review_delivery.manage_slide_notes": 0x03060001,
    "deck.manage_slide_notes": 0x03060001,
    "deck.op:manage_slide_notes": 0x03060001,
    "deck.review_delivery.set_transition": 0x03060002,
    "deck.set_transition": 0x03060002,
    "deck.op:set_transition": 0x03060002,
    "deck.review_delivery.add_animation": 0x03060003,
    "deck.add_animation": 0x03060003,
    "deck.op:add_animation": 0x03060003,
    "deck.review_delivery.manage_comments": 0x03060004,
    "deck.manage_comments": 0x03060004,
    "deck.op:manage_comments": 0x03060004,
    "deck.review_delivery.inspect_animations": 0x03060005,
    "deck.inspect_animations": 0x03060005,
    "deck.review_delivery.remove_animation": 0x03060006,
    "deck.remove_animation": 0x03060006,
    "deck.reader.read_slide": 0x03070001,
    "deck.read_slide": 0x03070001,
    "package.metadata.get_core_properties": 0x04010001,
    "package.get_core_properties": 0x04010001,
    "package.op:get_core_properties": 0x04010001,
    "package.metadata.set_core_properties": 0x04010002,
    "package.set_core_properties": 0x04010002,
    "package.op:set_core_properties": 0x04010002,
    "package.metadata.remove_personal_info": 0x04010003,
    "package.remove_personal_info": 0x04010003,
    "package.op:remove_personal_info": 0x04010003,
    "package.metadata.remove_comments": 0x04010004,
    "package.remove_comments": 0x04010004,
    "package.op:remove_comments": 0x04010004,
    "package.metadata.copy_package": 0x04010005,
    "package.copy_package": 0x04010005,
    "package.op:copy_package": 0x04010005,
    "package.inspect.validate": 0x04020001,
    "package.validate": 0x04020001,
    "package.op:validate": 0x04020001,
    "package.inspect.scan_placeholders": 0x04020002,
    "package.scan_placeholders": 0x04020002,
    "package.op:scan_placeholders": 0x04020002,
    "package.inspect.list_parts": 0x04020003,
    "package.list_parts": 0x04020003,
    "package.op:list_parts": 0x04020003,
    "package.inspect.read_part_xml": 0x04020004,
    "package.read_part_xml": 0x04020004,
    "package.op:read_part_xml": 0x04020004,
    "package.inspect.write_part_xml": 0x04020005,
    "package.write_part_xml": 0x04020005,
    "package.op:write_part_xml": 0x04020005,
    "package.resources.add_image_resource": 0x04030001,
    "package.add_image_resource": 0x04030001,
    "package.op:add_image_resource": 0x04030001,
    "package.flat.open_flat_opc": 0x04040001,
    "package.open_flat_opc": 0x04040001,
    "package.flat.save_flat_opc": 0x04040002,
    "package.save_flat_opc": 0x04040002,
    "package.live.patch_intent": 0x04050001,
    "package.patch_intent": 0x04050001,
}
