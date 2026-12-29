#pragma once

// ---- C++ DLL ABI identity ---------------------------------------------------
//
// The C++ surface is a toolchain-qualified ABI, not a cross-compiler contract.
// Consumers can compare OPENXML_CPP_ABI_TAG with openxml_cpp_abi_tag() before
// enabling optional C++ plugins. The pure C ABI remains the stable FFI lane.
#define OPENXML_CPP_ABI_VERSION 1u
#define OPENXML_DETAIL_STRINGIZE_INNER(value) #value
#define OPENXML_DETAIL_STRINGIZE(value) OPENXML_DETAIL_STRINGIZE_INNER(value)

#if defined(_MSC_VER)
#define OPENXML_CPP_ABI_COMPILER "msvc-" OPENXML_DETAIL_STRINGIZE(_MSC_VER)
#elif defined(__clang__)
#define OPENXML_CPP_ABI_COMPILER "clang-" OPENXML_DETAIL_STRINGIZE(__clang_major__)
#elif defined(__GNUC__)
#define OPENXML_CPP_ABI_COMPILER "gcc-" OPENXML_DETAIL_STRINGIZE(__GNUC__)
#else
#define OPENXML_CPP_ABI_COMPILER "unknown-compiler"
#endif

#if defined(_DLL) && defined(_DEBUG)
#define OPENXML_CPP_ABI_RUNTIME "md-debug"
#elif defined(_DLL)
#define OPENXML_CPP_ABI_RUNTIME "md-release"
#elif defined(_MT) && defined(_DEBUG)
#define OPENXML_CPP_ABI_RUNTIME "mt-debug"
#elif defined(_MT)
#define OPENXML_CPP_ABI_RUNTIME "mt-release"
#else
#define OPENXML_CPP_ABI_RUNTIME "default-runtime"
#endif

#if defined(_ITERATOR_DEBUG_LEVEL)
#define OPENXML_CPP_ABI_ITERATOR "iterator-" OPENXML_DETAIL_STRINGIZE(_ITERATOR_DEBUG_LEVEL)
#elif defined(_DEBUG)
#define OPENXML_CPP_ABI_ITERATOR "iterator-2"
#else
#define OPENXML_CPP_ABI_ITERATOR "iterator-0"
#endif

#if defined(_M_X64) || defined(__x86_64__)
#define OPENXML_CPP_ABI_ARCH "x64"
#elif defined(_M_IX86) || defined(__i386__)
#define OPENXML_CPP_ABI_ARCH "x86"
#elif defined(_M_ARM64) || defined(__aarch64__)
#define OPENXML_CPP_ABI_ARCH "arm64"
#else
#define OPENXML_CPP_ABI_ARCH "unknown-arch"
#endif

#define OPENXML_CPP_ABI_TAG                                                                            \
    "openxml-cxx/1;" OPENXML_CPP_ABI_COMPILER ";" OPENXML_CPP_ABI_RUNTIME ";" OPENXML_CPP_ABI_ITERATOR \
    ";" OPENXML_CPP_ABI_ARCH

// ==============================================================================
// OpenXML-CPP Export Macros
// ==============================================================================
//
// Controls symbol visibility when building or consuming the library as a
// shared library (DLL / SO / dylib).  In static-library builds the macros
// expand to nothing.
//
// Usage in public headers:
//
//   class OPENXML_API MyClass { ... };
//   OPENXML_API void myFunction();
//
// The cmake build system automatically defines:
//   OPENXML_BUILDING_DLL  – when compiling the openxml shared library
//   openxml_EXPORTS       – (CMake-generated, same purpose)
//
// ==============================================================================

// ---- Shared-library detection ------------------------------------------------
#if defined(OPENXML_BUILD_SHARED)
// The consumer explicitly opted into the shared build.
#if defined(_WIN32) || defined(__CYGWIN__)
#define OPENXML_DLL_IMPORT __declspec(dllimport)
#define OPENXML_DLL_EXPORT __declspec(dllexport)
#elif defined(__GNUC__) || defined(__clang__)
#define OPENXML_DLL_IMPORT __attribute__((visibility("default")))
#define OPENXML_DLL_EXPORT __attribute__((visibility("default")))
#else
#define OPENXML_DLL_IMPORT
#define OPENXML_DLL_EXPORT
#endif

// When compiling the library itself, CMake defines openxml_EXPORTS.
#if defined(openxml_EXPORTS) || defined(OPENXML_BUILDING_DLL)
#define OPENXML_IMPL_EXPORT OPENXML_DLL_EXPORT
#else
#define OPENXML_IMPL_EXPORT OPENXML_DLL_IMPORT
#endif
#else
// Static build – no export/import decoration needed.
#define OPENXML_IMPL_EXPORT
#endif

// ---- Public-facing macro -----------------------------------------------------
#ifndef OPENXML_API
#define OPENXML_API OPENXML_IMPL_EXPORT
#endif

// ---- Generated-code macro ----------------------------------------------------
//
// Decorates code-generated schema classes (elements, parts).  Generated code
// ALWAYS emits this macro so a single generated tree serves both build modes;
// the decoration is selected at compile time here:
//
//   * static build, or shared build without OPENXML_EXPORT_GENERATED:
//     expands to nothing (identical to today's static SDK behaviour).
//   * shared build with OPENXML_EXPORT_GENERATED (set by CMake when
//     OPENXML_EXPORT_GENERATED=ON): the full generated DOM surface is
//     exported from openxml.dll, letting C++ consumers link the typed
//     schema classes against the DLL instead of the static modules.
#if defined(OPENXML_BUILD_SHARED) && defined(OPENXML_EXPORT_GENERATED)
#define OPENXML_GENERATED_API OPENXML_IMPL_EXPORT
#else
#define OPENXML_GENERATED_API
#endif

// ---- C ABI macro -------------------------------------------------------------
//
// Same decoration logic as OPENXML_API, but intended for the pure C ABI surface
// declared in include/openxml/c/openxml_abi.h. Those headers cannot include
// this file (they must stay pure C11), so they independently derive the macro.
// Keeping the canonical definition here as well lets C++ implementation files
// reference OPENXML_C_API through the shared header machinery if needed.
#ifndef OPENXML_C_API
#if defined(OPENXML_BUILD_SHARED)
#if defined(_WIN32) || defined(__CYGWIN__)
#ifdef OPENXML_BUILDING_DLL
#define OPENXML_C_API __declspec(dllexport)
#elif defined(OPENXML_USE_DLL)
#define OPENXML_C_API __declspec(dllimport)
#else
#define OPENXML_C_API
#endif
#elif defined(__GNUC__) || defined(__clang__)
#define OPENXML_C_API __attribute__((visibility("default")))
#else
#define OPENXML_C_API
#endif
#else
#define OPENXML_C_API
#endif
#endif

// ---- MSVC DLL warnings suppression ------------------------------------------
//
// C4251: 'member' : class 'std::xxx' needs to have dll-interface
// Supported only when DLL and consumer match OPENXML_CPP_ABI_TAG and use the
// same standard library and CRT. The policy is documented in Phase 6.6.7.
#if defined(_MSC_VER) && defined(OPENXML_BUILD_SHARED)
#pragma warning(disable : 4251)
#endif
