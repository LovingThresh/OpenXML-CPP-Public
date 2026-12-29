#ifndef OPENXML_PROTOCOL_H
#define OPENXML_PROTOCOL_H

#include <openxml/c/openxml_abi.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32)
#  if defined(OPENXML_PROTOCOL_C_EXPORTS)
#    define OPENXML_PROTOCOL_API __declspec(dllexport)
#  else
#    define OPENXML_PROTOCOL_API __declspec(dllimport)
#  endif
#elif defined(__GNUC__)
#  define OPENXML_PROTOCOL_API __attribute__((visibility("default")))
#else
#  define OPENXML_PROTOCOL_API
#endif

enum {
    OPENXML_PROTOCOL_ENCODING_JSON = 0,
    OPENXML_PROTOCOL_ENCODING_CBOR = 1,
    OPENXML_PROTOCOL_ENCODING_MSGPACK = 2
};

enum {
    OPENXML_PROTOCOL_CATALOG_AGENT = 0,
    OPENXML_PROTOCOL_CATALOG_MCP = 1
};

OPENXML_PROTOCOL_API int openxml_protocol_catalog(
    int catalog_kind,
    int encoding,
    const char* pattern,
    size_t pattern_len,
    char** out_bytes,
    size_t* out_len);

OPENXML_PROTOCOL_API int openxml_protocol_validate(
    const char* op,
    size_t op_len,
    int encoding,
    const void* payload,
    size_t payload_len);

OPENXML_PROTOCOL_API int openxml_protocol_execute_encoded(
    openxml_doc_t* doc,
    const openxml_view_t* view,
    const char* op,
    size_t op_len,
    int encoding,
    const void* payload,
    size_t payload_len,
    char** out_bytes,
    size_t* out_len);

OPENXML_PROTOCOL_API int openxml_protocol_transcode(
    int from_encoding,
    int to_encoding,
    const void* payload,
    size_t payload_len,
    char** out_bytes,
    size_t* out_len);

OPENXML_PROTOCOL_API void openxml_protocol_free(void* ptr);

#ifdef __cplusplus
}
#endif

#endif /* OPENXML_PROTOCOL_H */
