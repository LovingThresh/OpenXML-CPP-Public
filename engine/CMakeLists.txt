# This configuration owns the C ABI and the isolated private object graph.
include(GNUInstallDirs)
enable_language(C)
find_package(pugixml CONFIG REQUIRED)
find_package(EXPAT REQUIRED)
if(EMSCRIPTEN)
    set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
    find_path(FAST_FLOAT_INCLUDE_DIR fast_float/fast_float.h REQUIRED)
    add_library(ZLIB::ZLIB INTERFACE IMPORTED)
    target_compile_options(ZLIB::ZLIB INTERFACE -sUSE_ZLIB=1)
    target_link_options(ZLIB::ZLIB INTERFACE -sUSE_ZLIB=1)
    add_link_options(-sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=4194304)
else()
    find_package(ZLIB REQUIRED)
endif()
foreach(feature WORD SHEET DECK)
    option(OPENXML_ENABLE_${feature} "Include the ${feature} domain" ON)
endforeach()
option(OPENXML_BUILD_PROTOCOL "Build the separate protocol adapter" OFF)
option(OPENXML_PYTHON_WHEEL "Link portable Linux shared libraries for Python wheel packaging" OFF)
option(OPENXML_BUILD_FUZZERS "Build libFuzzer harnesses (Clang)" OFF)
option(OPENXML_BUILD_KERNEL_BENCHMARKS "Build single-boundary kernel benchmarks" OFF)
option(OPENXML_STRICT_ZIP_OPEN "Inspect every XML part during ZIP open" OFF)
option(OPENXML_UNITY_BUILD "Group generated schema sources" OFF)
option(OPENXML_SCHEMA_PCH "Share precompiled DOM headers across non-unity schema objects" OFF)
add_library(kernel_options INTERFACE)
target_compile_features(kernel_options INTERFACE cxx_std_23)
target_compile_definitions(kernel_options INTERFACE OPENXML_PRIVATE_KERNEL
    OPENXML_ENABLE_WORD=$<BOOL:${OPENXML_ENABLE_WORD}>
    OPENXML_ENABLE_SHEET=$<BOOL:${OPENXML_ENABLE_SHEET}>
    OPENXML_ENABLE_DECK=$<BOOL:${OPENXML_ENABLE_DECK}>)
if(MSVC)
    string(REGEX REPLACE "(^| )/EH[a-zA-Z-]+" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
    target_compile_options(kernel_options INTERFACE /EHs-c- /GR- /utf-8 /bigobj)
    target_compile_definitions(kernel_options INTERFACE _HAS_EXCEPTIONS=0)
else()
    target_compile_options(kernel_options INTERFACE -fno-exceptions -fno-rtti -fvisibility=hidden -fvisibility-inlines-hidden)
    if(OPENXML_PYTHON_WHEEL AND OPENXML_BUILD_SHARED AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_compile_options(kernel_options INTERFACE -ffunction-sections -fdata-sections)
    endif()
endif()
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(root "${PROJECT_SOURCE_DIR}")
set(opc "${CMAKE_CURRENT_SOURCE_DIR}/l0_opc")
set(domain "${CMAKE_CURRENT_SOURCE_DIR}/l1_domain")
set(public "${CMAKE_CURRENT_BINARY_DIR}/public")
set(private "${CMAKE_CURRENT_BINARY_DIR}/private")
# Only expose the numeric compatibility header to both the domain and codec.
set(numeric "${CMAKE_CURRENT_BINARY_DIR}/numeric")
configure_file("${root}/src/private/openxml/compat/Charconv.hpp" "${numeric}/openxml/compat/Charconv.hpp" COPYONLY)
function(openxml_sync_private_headers src_root dst_root)
    set(_expected_rel)
    foreach(_rel_dir IN LISTS ARGN)
        if(NOT EXISTS "${src_root}/${_rel_dir}")
            continue()
        endif()
        file(GLOB_RECURSE _src_rel CONFIGURE_DEPENDS RELATIVE "${src_root}"
            "${src_root}/${_rel_dir}/*.hpp"
            "${src_root}/${_rel_dir}/*.h"
            "${src_root}/${_rel_dir}/*.ipp"
            "${src_root}/${_rel_dir}/*.inl"
            "${src_root}/${_rel_dir}/*.inc")
        foreach(_rel IN LISTS _src_rel)
            configure_file("${src_root}/${_rel}" "${dst_root}/${_rel}" COPYONLY)
        endforeach()
        list(APPEND _expected_rel ${_src_rel})
        if(EXISTS "${dst_root}/${_rel_dir}")
            file(GLOB_RECURSE _dst_rel RELATIVE "${dst_root}" "${dst_root}/${_rel_dir}/*")
            foreach(_existing IN LISTS _dst_rel)
                if(NOT _existing IN_LIST _src_rel)
                    file(REMOVE "${dst_root}/${_existing}")
                endif()
            endforeach()
        endif()
    endforeach()
endfunction()
if(EMSCRIPTEN)
    list(APPEND numeric "${FAST_FLOAT_INCLUDE_DIR}")
    # Generated schema list attributes use the same floating-point parser.
    openxml_sync_private_headers("${FAST_FLOAT_INCLUDE_DIR}" "${private}" fast_float)
endif()
# Stage only private DOM headers needed by the isolated kernel object graph.
openxml_sync_private_headers("${root}/include/openxml" "${private}/openxml"
    core features metadata diagnostics concepts drawing wordprocessing spreadsheet presentation)
configure_file("${root}/include/openxml/export.hpp" "${private}/openxml/export.hpp" COPYONLY)
add_library(openxml_core INTERFACE)
target_include_directories(openxml_core INTERFACE "${private}" "${root}/src/private" "${opc}/include")
target_link_libraries(openxml_core INTERFACE kernel_options pugixml::pugixml)
set(core "${root}/src/core")
add_library(l0_base OBJECT
    ${core}/OpenXmlElement.cpp ${core}/OpenXmlLeafElement.cpp ${core}/OpenXmlCompositeElement.cpp
    ${core}/OpenXmlMiscNode.cpp ${core}/OpenXmlUnknownElement.cpp ${core}/AlternateContent.cpp
    ${core}/XmlReader.cpp ${core}/ElementFactory.cpp)
target_link_libraries(l0_base PRIVATE openxml_core EXPAT::EXPAT ZLIB::ZLIB)
if(EMSCRIPTEN)
    # libc++ still gates the writer's std::stop_token behind this flag.
    set_source_files_properties(${core}/OpenXmlElement.cpp PROPERTIES COMPILE_OPTIONS -fexperimental-library)
endif()
target_include_directories(l0_base PRIVATE "${root}/generated/gen_include")
include("${root}/cmake/OpenXmlGeneratedLinking.cmake")
add_subdirectory("${root}/generated" "${CMAKE_CURRENT_BINARY_DIR}/schema")
get_property(objects GLOBAL PROPERTY OPENXML_SCHEMA_OBJECTS)
if(OPENXML_SCHEMA_PCH AND NOT OPENXML_UNITY_BUILD)
    target_precompile_headers(l0_schema_enums PRIVATE
        <openxml/core/OpenXmlCompositeElement.hpp> <openxml/core/OpenXmlLeafElement.hpp>
        <openxml/metadata/Metadata.hpp> <openxml/internal/XmlEscape.hpp> <pugixml.hpp>)
    foreach(object IN LISTS objects)
        if(NOT object STREQUAL "l0_schema_enums")
            target_precompile_headers(${object} REUSE_FROM l0_schema_enums)
        endif()
    endforeach()
endif()
add_custom_target(schema_objects DEPENDS l0_base ${objects})

# The C facade receives the domain contract and its value-only allocator,
# without either the private DOM tree or the protocol include path.
set(contract "${CMAKE_CURRENT_BINARY_DIR}/contract")
configure_file("${domain}/include/ox/Engine.hpp" "${contract}/ox/Engine.hpp" COPYONLY)
configure_file("${domain}/include/ox/PackageTypes.hpp" "${contract}/ox/PackageTypes.hpp" COPYONLY)
configure_file("${domain}/include/ox/SheetTypes.hpp" "${contract}/ox/SheetTypes.hpp" COPYONLY)
configure_file("${domain}/include/ox/WordTypes.hpp" "${contract}/ox/WordTypes.hpp" COPYONLY)
configure_file("${domain}/include/ox/DeckContract.hpp" "${contract}/ox/DeckContract.hpp" COPYONLY)
configure_file("${domain}/include/ox/WordMedia.hpp" "${contract}/ox/WordMedia.hpp" COPYONLY)
configure_file("${domain}/include/ox/WordStoryCursor.hpp" "${contract}/ox/WordStoryCursor.hpp" COPYONLY)
configure_file("${domain}/include/ox/SheetRenderTypes.hpp" "${contract}/ox/SheetRenderTypes.hpp" COPYONLY)
configure_file("${domain}/include/ox/WordRenderTypes.hpp" "${contract}/ox/WordRenderTypes.hpp" COPYONLY)
configure_file("${domain}/include/ox/DeckTypes.hpp" "${contract}/ox/DeckTypes.hpp" COPYONLY)
configure_file("${domain}/include/ox/DeckRenderTypes.hpp" "${contract}/ox/DeckRenderTypes.hpp" COPYONLY)
configure_file("${opc}/include/ox/Memory.hpp" "${contract}/ox/Memory.hpp" COPYONLY)
configure_file("${root}/include/openxml/c/openxml_sheet_fast.h" "${public}/openxml/c/openxml_sheet_fast.h" COPYONLY)
configure_file("${root}/include/openxml/c/openxml_stream.h" "${public}/openxml/c/openxml_stream.h" COPYONLY)
configure_file("${root}/include/openxml/c/openxml_render_view.h" "${public}/openxml/c/openxml_render_view.h" COPYONLY)
configure_file("${root}/include/openxml/c/openxml_session.h" "${public}/openxml/c/openxml_session.h" COPYONLY)
configure_file("${root}/include/openxml/c/openxml_omml_builder.h" "${public}/openxml/c/openxml_omml_builder.h" COPYONLY)
configure_file("${root}/include/openxml/c/openxml_abi.h" "${public}/openxml/c/openxml_abi.h" COPYONLY)
set(fluent "${CMAKE_CURRENT_BINARY_DIR}/fluent")
configure_file("${root}/include/openxml/fluent.hpp" "${fluent}/openxml/fluent.hpp" COPYONLY)
file(REMOVE "${fluent}/openxml/fluent/Environment.hpp")
file(REMOVE_RECURSE "${fluent}/openxml/fluent/v4")
set(fluent_legacy "${CMAKE_CURRENT_BINARY_DIR}/fluent_legacy")
configure_file("${root}/tests/abi/LegacyEnvironment.hpp" "${fluent_legacy}/openxml/fluent/Environment.hpp" COPYONLY)
set(_fluent_headers
    Error.hpp
    ErrorMacros.hpp
    Seeds.hpp
    Omml.hpp
    Core.hpp
    Operations.hpp
    Document.hpp
    Session.hpp
    Word.hpp
    Sheet.hpp
    Deck.hpp
    Batch.hpp
    Throwing.hpp
    Fluent.hpp
)
set(_fluent_staged)
foreach(_hdr IN LISTS _fluent_headers)
    configure_file("${root}/include/openxml/fluent/${_hdr}" "${fluent}/openxml/fluent/${_hdr}" COPYONLY)
    list(APPEND _fluent_staged "${fluent}/openxml/fluent/${_hdr}")
endforeach()

target_sources(l0_registry_assembly PRIVATE "${opc}/Assembly.cpp")
find_package(Python3 COMPONENTS Interpreter REQUIRED)
file(GLOB stream_inputs CONFIGURE_DEPENDS "${root}/data/schemas/*.json")
set(stream_rules "${private}/StreamSchema.inc")
add_custom_command(OUTPUT "${stream_rules}"
    COMMAND Python3::Interpreter "${root}/tools/stream_schema.py" "${stream_rules}"
    DEPENDS "${root}/tools/stream_schema.py" "${root}/data/namespaces.json" ${stream_inputs}
    VERBATIM)
set(opc_sources "${stream_rules}" l0_opc/Publication.cpp l0_opc/Validation.cpp l0_opc/Pattern.cpp l0_opc/Package.cpp l0_opc/StreamZip.cpp l0_opc/StreamXml.cpp l0_opc/XmlPull.cpp l0_opc/BlobStore.cpp l0_opc/Parts.cpp
    l0_opc/ContentTypes.cpp l0_opc/FlatOpc.cpp)
target_sources(l0_base PRIVATE ${opc_sources})
set_source_files_properties(l0_opc/Package.cpp PROPERTIES
    COMPILE_DEFINITIONS "OPENXML_STRICT_ZIP_OPEN=$<BOOL:${OPENXML_STRICT_ZIP_OPEN}>")
add_library(l1_domain OBJECT l1_domain/Commands.cpp l1_domain/Package.cpp l1_domain/PackageMetadata.cpp
    l1_domain/PackageInspect.cpp l1_domain/PackageResources.cpp l1_domain/LivePatch.cpp
    l1_domain/tx/HybridTxEngine.cpp l1_domain/tx/RenderSnapshot.cpp l1_domain/tx/ChangeSet.cpp)
if(OPENXML_ENABLE_WORD OR OPENXML_ENABLE_DECK)
    target_sources(l1_domain PRIVATE l1_domain/DrawingMedia.cpp)
endif()
if(OPENXML_ENABLE_WORD)
    set(word_style_sources
        l1_domain/word/Styles.cpp l1_domain/word/StyleParts.cpp l1_domain/word/WordNumbering.cpp
        l1_domain/word/FieldScan.cpp l1_domain/word/WordFields.cpp l1_domain/word/WordReferences.cpp)
    target_sources(l1_domain PRIVATE ${word_style_sources}
        l1_domain/word/Tables.cpp l1_domain/word/TableGrid.cpp l1_domain/word/TableMerge.cpp
        l1_domain/word/Notes.cpp
        l1_domain/word/WordXml.cpp l1_domain/word/Text.cpp l1_domain/word/TextFormatting.cpp
        l1_domain/word/TextAuthoring.cpp l1_domain/word/TextInspection.cpp
        l1_domain/word/Media.cpp l1_domain/word/Drawing.cpp l1_domain/word/DrawingEdit.cpp
        l1_domain/word/Structure.cpp l1_domain/word/Bookmarks.cpp l1_domain/word/WordParts.cpp
        l1_domain/word/Layout.cpp l1_domain/word/Headers.cpp
        l1_domain/word/ContentControls.cpp l1_domain/word/Templates.cpp l1_domain/word/MailMerge.cpp
        l1_domain/word/Comments.cpp l1_domain/word/Revisions.cpp l1_domain/word/Omml.cpp l1_domain/word/StoryReader.cpp
        l1_domain/word/RenderView.cpp l1_domain/word/RenderStyles.cpp l1_domain/word/RenderStory.cpp)
endif()
if(OPENXML_ENABLE_DECK)
    target_sources(l1_domain PRIVATE l1_domain/deck/DeckParsing.cpp l1_domain/deck/Slides.cpp
        l1_domain/deck/SlideClone.cpp l1_domain/deck/SlideInspection.cpp
        l1_domain/deck/MasterTheme.cpp l1_domain/deck/Text.cpp l1_domain/deck/ShapesLayout.cpp
        l1_domain/deck/Tables.cpp l1_domain/deck/MediaCharts.cpp l1_domain/deck/SmartArt.cpp
        l1_domain/deck/SmartArtModel.cpp l1_domain/deck/SmartArtLayout.cpp
        l1_domain/deck/ReviewDelivery.cpp
        l1_domain/deck/SlideReader.cpp l1_domain/deck/RenderView.cpp)
endif()
if(OPENXML_ENABLE_SHEET)
    target_sources(l1_domain PRIVATE l1_domain/sheet/Matrix.cpp l1_domain/sheet/Worksheet.cpp
        l1_domain/sheet/Styles.cpp l1_domain/sheet/Cells.cpp l1_domain/sheet/Stream.cpp l1_domain/sheet/StreamCursor.cpp
        l1_domain/sheet/Workbook.cpp l1_domain/sheet/WorkbookCopy.cpp l1_domain/sheet/Structure.cpp
        l1_domain/sheet/Formulas.cpp l1_domain/sheet/FormulaModel.cpp l1_domain/sheet/FormulaParser.cpp
        l1_domain/sheet/FormulaBuiltins.cpp l1_domain/sheet/FormulaText.cpp l1_domain/sheet/FormulaFunctions.cpp
        l1_domain/sheet/Tables.cpp l1_domain/sheet/PivotTables.cpp l1_domain/sheet/PivotGrid.cpp
        l1_domain/sheet/PivotRefresh.cpp l1_domain/sheet/Analysis.cpp
        l1_domain/sheet/PrintProtect.cpp l1_domain/sheet/ReviewMedia.cpp
        l1_domain/sheet/SheetDrawings.cpp l1_domain/sheet/SheetCharts.cpp l1_domain/sheet/RenderView.cpp)
endif()
target_include_directories(l1_domain PRIVATE "${domain}/include" "${opc}/include" ${numeric})
target_link_libraries(l1_domain PRIVATE kernel_options)
if(MSVC)
    target_compile_options(l1_domain PRIVATE /fp:precise)
else()
    target_compile_options(l1_domain PRIVATE -ffp-contract=off)
endif()
if(OPENXML_BUILD_SHARED)
    add_library(openxml SHARED)
else()
    add_library(openxml STATIC)
endif()
add_library(OpenXML::C ALIAS openxml)
target_sources(openxml PRIVATE c_api/FlightRecorder.cpp c_api/Commands.cpp c_api/Environment.cpp c_api/Package.cpp c_api/Transaction.cpp c_api/Stage.cpp c_api/ReadView.cpp c_api/Stream.cpp c_api/RenderView.cpp c_api/Session.cpp
    $<TARGET_OBJECTS:l0_base> $<TARGET_OBJECTS:l1_domain>)
if(OPENXML_ENABLE_WORD)
    target_sources(openxml PRIVATE c_api/WordCommands.cpp)
endif()
if(OPENXML_ENABLE_SHEET)
    target_sources(openxml PRIVATE c_api/SheetCommands.cpp c_api/SheetAnalysisCommands.cpp
        c_api/SheetMediaCommands.cpp)
endif()
if(OPENXML_ENABLE_DECK)
    target_sources(openxml PRIVATE c_api/DeckCommands.cpp c_api/DeckObjectCommands.cpp c_api/DeckQueries.cpp)
endif()
openxml_attach_schema(openxml)
set_target_properties(openxml PROPERTIES EXPORT_NAME C WINDOWS_EXPORT_ALL_SYMBOLS OFF)
target_link_libraries(openxml PRIVATE $<BUILD_INTERFACE:kernel_options> pugixml::pugixml EXPAT::EXPAT ZLIB::ZLIB)
target_include_directories(openxml PRIVATE "${contract}" PUBLIC $<BUILD_INTERFACE:${public}> $<INSTALL_INTERFACE:include>)
if(WIN32)
    # BlobStore is linked both through the C facade and directly by OPC tests.
    target_link_libraries(openxml PRIVATE bcrypt)
    target_link_libraries(openxml_core INTERFACE bcrypt)
elseif(NOT EMSCRIPTEN)
    # glibc < 2.34 (including manylinux_2_28) keeps pthreads in libpthread.
    find_package(Threads REQUIRED)
    target_link_libraries(openxml PRIVATE Threads::Threads)
    target_link_libraries(openxml_core INTERFACE Threads::Threads)
endif()
if(OPENXML_BUILD_SHARED AND WIN32)
    target_sources(openxml PRIVATE c_api/generated/exports.def)
elseif(OPENXML_BUILD_SHARED AND NOT APPLE)
    target_link_options(openxml PRIVATE "LINKER:--version-script=${CMAKE_CURRENT_SOURCE_DIR}/c_api/generated/exports.map"
                                         "LINKER:--no-undefined")
    set_property(TARGET openxml APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/c_api/generated/exports.map")
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        set_target_properties(openxml PROPERTIES INSTALL_RPATH "$ORIGIN")
        if(OPENXML_PYTHON_WHEEL)
            set_target_properties(openxml PROPERTIES BUILD_WITH_INSTALL_RPATH ON)
            target_link_options(openxml PRIVATE
                "-Wl,--gc-sections"
                "-Wl,--strip-all"
                "-static-libstdc++"
                "-static-libgcc"
                "-Wl,--exclude-libs,ALL")
        endif()
    endif()
elseif(OPENXML_BUILD_SHARED)
    file(STRINGS c_api/generated/exports.def exports REGEX "^    openxml_")
    foreach(symbol IN LISTS exports)
        string(STRIP "${symbol}" symbol)
        target_link_options(openxml PRIVATE "LINKER:-exported_symbol,_${symbol}")
    endforeach()
endif()
if(EMSCRIPTEN)
    # Link a real static consumer. Only the IDL entry points pull members
    # out of libopenxml.a, independently of the optional C++ protocol adapter.
    set(export_def "${CMAKE_CURRENT_SOURCE_DIR}/c_api/generated/exports.def")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${export_def}")
    file(STRINGS "${export_def}" exports REGEX "^    openxml_")
    list(TRANSFORM exports REPLACE "^ +" "_")
    list(APPEND exports _malloc _free)
    list(JOIN exports "\n" export_list)
    set(export_file "${CMAKE_CURRENT_BINARY_DIR}/exports.txt")
    file(GENERATE OUTPUT "${export_file}" CONTENT "${export_list}\n")
    add_executable(openxml_wasm "${public}/openxml/c/openxml_abi.h")
    set_target_properties(openxml_wasm PROPERTIES OUTPUT_NAME openxml LINKER_LANGUAGE CXX
        LINK_DEPENDS "${export_file}")
    target_link_libraries(openxml_wasm PRIVATE OpenXML::C)
    # exports.js preserves unminified C names in the Wasm export section.
    target_link_options(openxml_wasm PRIVATE --no-entry -lexports.js "-sEXPORTED_FUNCTIONS=@${export_file}"
        -sMODULARIZE=1 -sEXPORT_NAME=createOpenXML -sWASM_BIGINT=1)
    install(FILES "$<TARGET_FILE:openxml_wasm>" "$<TARGET_FILE_DIR:openxml_wasm>/openxml.wasm"
        DESTINATION ${CMAKE_INSTALL_BINDIR})
    if(OPENXML_ENABLE_WORD AND NOT OPENXML_ENABLE_SHEET AND NOT OPENXML_ENABLE_DECK)
        # A WASI reactor can also be instantiated from a precompiled Workers
        # module. Keep the same C exports without requiring Emscripten JS glue.
        add_executable(openxml_word_wasi "${public}/openxml/c/openxml_abi.h")
        set_target_properties(openxml_word_wasi PROPERTIES SUFFIX ".wasm" LINKER_LANGUAGE CXX
            LINK_DEPENDS "${export_file}")
        target_link_libraries(openxml_word_wasi PRIVATE OpenXML::C)
        target_link_options(openxml_word_wasi PRIVATE --no-entry "-sEXPORTED_FUNCTIONS=@${export_file}"
            -sPURE_WASI=1 -sWASM_BIGINT=1 -sFILESYSTEM=0)
        install(TARGETS openxml_word_wasi RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    endif()
    if(OPENXML_ENABLE_WORD AND OPENXML_ENABLE_SHEET AND OPENXML_ENABLE_DECK)
        # Full 3-domain WASI reactor (Word + Sheet + Deck) for @openxml/wasm.
        add_executable(openxml_wasi "${public}/openxml/c/openxml_abi.h")
        set_target_properties(openxml_wasi PROPERTIES SUFFIX ".wasm" LINKER_LANGUAGE CXX
            LINK_DEPENDS "${export_file}")
        target_link_libraries(openxml_wasi PRIVATE OpenXML::C)
        target_link_options(openxml_wasi PRIVATE --no-entry "-sEXPORTED_FUNCTIONS=@${export_file}"
            -sPURE_WASI=1 -sWASM_BIGINT=1 -sFILESYSTEM=0)
        install(TARGETS openxml_wasi RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    endif()
endif()
add_library(openxml_fluent INTERFACE)
add_library(OpenXML::Fluent ALIAS openxml_fluent)
target_compile_features(openxml_fluent INTERFACE cxx_std_23)
target_link_libraries(openxml_fluent INTERFACE OpenXML::C)
target_include_directories(openxml_fluent INTERFACE $<BUILD_INTERFACE:${fluent}> $<INSTALL_INTERFACE:include>)
set_target_properties(openxml_fluent PROPERTIES EXPORT_NAME Fluent)
if(OPENXML_BUILD_PROTOCOL)
    add_library(openxml_protocol STATIC
        "${root}/protocol/l3_codec/Protocol.cpp" "${root}/protocol/l3_codec/Binary.cpp"
        "${root}/protocol/l3_codec/generated/JsonAdapter.cpp" "${root}/protocol/l3_codec/Json.cpp")
    add_library(OpenXML::Protocol ALIAS openxml_protocol)
    target_compile_features(openxml_protocol PUBLIC cxx_std_23)
    target_include_directories(openxml_protocol PRIVATE ${numeric})
    target_include_directories(openxml_protocol PUBLIC
        $<BUILD_INTERFACE:${root}/protocol/l3_codec> $<INSTALL_INTERFACE:include/openxml/protocol>)
    set_target_properties(openxml_protocol PROPERTIES EXPORT_NAME Protocol)
    install(TARGETS openxml_protocol EXPORT OpenXMLTargets)
    install(FILES "${root}/protocol/l3_codec/Protocol.hpp" DESTINATION include/openxml/protocol)
    target_link_libraries(openxml_protocol PUBLIC OpenXML::C)
    if(MSVC)
        target_compile_options(openxml_protocol PRIVATE /EHsc /utf-8)
    elseif(OPENXML_PYTHON_WHEEL AND OPENXML_BUILD_SHARED AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_compile_options(openxml_protocol PRIVATE -ffunction-sections -fdata-sections)
    endif()
    if(OPENXML_BUILD_SHARED)
        add_library(openxml_protocol_c SHARED "${root}/protocol/l3_codec/ProtocolC.cpp")
        add_library(OpenXML::ProtocolC ALIAS openxml_protocol_c)
        target_compile_features(openxml_protocol_c PRIVATE cxx_std_23)
        target_compile_definitions(openxml_protocol_c PRIVATE OPENXML_PROTOCOL_C_EXPORTS)
        target_include_directories(openxml_protocol_c PUBLIC
            $<BUILD_INTERFACE:${root}/protocol/l3_codec> $<INSTALL_INTERFACE:include/openxml/protocol>)
        target_link_libraries(openxml_protocol_c PRIVATE OpenXML::Protocol OpenXML::C)
        set_target_properties(openxml_protocol_c PROPERTIES EXPORT_NAME ProtocolC WINDOWS_EXPORT_ALL_SYMBOLS OFF)
        if(WIN32)
            target_sources(openxml_protocol_c PRIVATE "${root}/protocol/l3_codec/protocol_c.def")
        elseif(NOT APPLE)
            target_link_options(openxml_protocol_c PRIVATE
                "LINKER:--version-script=${root}/protocol/l3_codec/protocol_c.map"
                "LINKER:--no-undefined")
            set_property(TARGET openxml_protocol_c APPEND PROPERTY LINK_DEPENDS
                "${root}/protocol/l3_codec/protocol_c.map")
        endif()
        if(MSVC)
            target_compile_options(openxml_protocol_c PRIVATE /EHsc /utf-8)
        else()
            target_compile_options(openxml_protocol_c PRIVATE -fvisibility=hidden -fvisibility-inlines-hidden)
            if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
                set_target_properties(openxml_protocol_c PROPERTIES
                    BUILD_RPATH "$ORIGIN"
                    INSTALL_RPATH "$ORIGIN")
                if(OPENXML_PYTHON_WHEEL)
                    target_compile_options(openxml_protocol_c PRIVATE -ffunction-sections -fdata-sections)
                    set_target_properties(openxml_protocol_c PROPERTIES BUILD_WITH_INSTALL_RPATH ON)
                    target_link_options(openxml_protocol_c PRIVATE
                        "-Wl,--gc-sections"
                        "-Wl,--strip-all"
                        "-static-libstdc++"
                        "-static-libgcc"
                        "-Wl,--exclude-libs,ALL")
                endif()
            endif()
        endif()
        install(TARGETS openxml_protocol_c EXPORT OpenXMLTargets)
        install(FILES "${root}/protocol/l3_codec/openxml_protocol.h" DESTINATION include/openxml/protocol)
    endif()
endif()

include(CMakePackageConfigHelpers)
install(TARGETS openxml openxml_fluent EXPORT OpenXMLTargets)
install(EXPORT OpenXMLTargets NAMESPACE OpenXML:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/OpenXML)
configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/OpenXMLSingleBoundaryConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/OpenXMLConfig.cmake"
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/OpenXML)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/OpenXMLConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}"
    COMPATIBILITY SameMajorVersion)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/OpenXMLConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/OpenXMLConfigVersion.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/OpenXML)
install(FILES
    "${public}/openxml/c/openxml_abi.h"
    "${public}/openxml/c/openxml_sheet_fast.h"
    "${public}/openxml/c/openxml_stream.h"
    "${public}/openxml/c/openxml_render_view.h"
    "${public}/openxml/c/openxml_session.h"
    "${public}/openxml/c/openxml_omml_builder.h"
    DESTINATION include/openxml/c)
install(FILES "${fluent}/openxml/fluent.hpp" DESTINATION include/openxml)
install(FILES ${_fluent_staged} DESTINATION include/openxml/fluent)
install(FILES
    "${PROJECT_SOURCE_DIR}/LICENSE"
    "${PROJECT_SOURCE_DIR}/LICENSE-AGPL-3.0"
    "${PROJECT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
    DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/OpenXML-CPP)
if(OPENXML_BUILD_TESTS)
    add_executable(abi_layout "${root}/tests/abi/generated/layout.c")
    target_include_directories(abi_layout PRIVATE "${public}")
    target_compile_features(abi_layout PRIVATE c_std_11)
    if(MSVC)
        target_compile_options(abi_layout PRIVATE /W4 /WX)
    else()
        target_compile_options(abi_layout PRIVATE -Wall -Wpadded -Werror)
    endif()
    add_test(NAME abi_layout COMMAND abi_layout)
    if(EMSCRIPTEN AND OPENXML_ENABLE_WORD)
        add_test(NAME wasm_module COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR}
            "${root}/tests/abi/wasm_module.cjs" "$<TARGET_FILE:openxml_wasm>")
    endif()
    add_executable(abi_commands "${root}/tests/abi/OperationCatalog.c" "${root}/tests/abi/Commands.cpp" "${root}/tests/abi/Runtime.cpp"
        "${root}/tests/abi/Editing.cpp" "${root}/tests/abi/ReadView.cpp" "${root}/tests/abi/PackageMetadata.cpp"
        "${root}/tests/abi/PackageInspect.cpp" "${root}/tests/abi/PackageResources.cpp"
        "${root}/tests/abi/SheetCellsFormatting.cpp" "${root}/tests/abi/SheetWorkbookStructure.cpp"
        "${root}/tests/abi/SheetTablesAnalysis.cpp" "${root}/tests/abi/SheetPivot.cpp"
        "${root}/tests/abi/SheetChartFormulaExt.cpp"
        "${root}/tests/abi/SheetReviewPrint.cpp" "${root}/tests/abi/SheetStreamCursor.cpp"
        "${root}/tests/abi/SheetRenderView.cpp" "${root}/tests/abi/SheetNumericDeterminism.cpp"
        "${root}/tests/abi/WordTables.cpp" "${root}/tests/abi/WordStyles.cpp" "${root}/tests/abi/WordText.cpp"
        "${root}/tests/abi/WordTableSplitNotes.cpp"
        "${root}/tests/abi/WordRenderView.cpp"
        "${root}/tests/abi/DeckSlides.cpp" "${root}/tests/abi/DeckShapesText.cpp"
        "${root}/tests/abi/DeckTablesMediaReview.cpp" "${root}/tests/abi/DeckSlideReader.cpp"
        "${root}/tests/abi/DeckRenderView.cpp" "${root}/tests/abi/DeckMasterTheme.cpp"
        "${root}/tests/abi/DeckSmartArt.cpp" "${root}/tests/abi/DeckMediaAnimations.cpp"
        "${root}/tests/abi/LiveSession.cpp")
    if(OPENXML_ENABLE_SHEET)
        target_sources(abi_commands PRIVATE
            "${root}/tests/abi/SheetFormulas.cpp" "${root}/tests/abi/SheetFormulaEvaluation.cpp"
            "${root}/tests/abi/SheetFormulaSupport.cpp")
    endif()
    target_compile_features(abi_commands PRIVATE c_std_11)
    target_link_libraries(abi_commands PRIVATE OpenXML::Fluent)
    target_include_directories(abi_commands PRIVATE "${fluent_legacy}")
    if(NOT OPENXML_BUILD_SHARED AND NOT EMSCRIPTEN AND OPENXML_ENABLE_SHEET)
        set_property(SOURCE l0_opc/StreamZip.cpp APPEND PROPERTY COMPILE_DEFINITIONS OPENXML_STREAM_PROBES)
        target_compile_definitions(abi_commands PRIVATE OPENXML_STREAM_PROBES)
        target_include_directories(abi_commands PRIVATE "${opc}")
    endif()
    if(OPENXML_BUILD_PROTOCOL)
        target_sources(abi_commands PRIVATE "${root}/tests/abi/Protocol.cpp")
        target_link_libraries(abi_commands PRIVATE OpenXML::Protocol)
        target_compile_definitions(abi_commands PRIVATE TEST_PROTOCOL)
    endif()
    foreach(feature WORD SHEET DECK)
        target_compile_definitions(abi_commands PRIVATE OPENXML_ENABLE_${feature}=$<BOOL:${OPENXML_ENABLE_${feature}}>)
    endforeach()
    add_test(NAME abi_commands COMMAND abi_commands)
    add_executable(abi_fluent "${root}/tests/abi/Fluent.cpp")
    target_link_libraries(abi_fluent PRIVATE OpenXML::Fluent)
    foreach(feature WORD SHEET DECK)
        target_compile_definitions(abi_fluent PRIVATE OPENXML_ENABLE_${feature}=$<BOOL:${OPENXML_ENABLE_${feature}}>)
    endforeach()
    if(MSVC)
        target_compile_options(abi_fluent PRIVATE /EHsc /W4 /utf-8)
    else()
        target_compile_options(abi_fluent PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME abi_fluent COMMAND abi_fluent)
    add_executable(abi_fluent_noexcept "${root}/tests/abi/FluentNoExcept.cpp")
    target_link_libraries(abi_fluent_noexcept PRIVATE OpenXML::Fluent)
    foreach(feature WORD SHEET DECK)
        target_compile_definitions(abi_fluent_noexcept PRIVATE OPENXML_ENABLE_${feature}=$<BOOL:${OPENXML_ENABLE_${feature}}>)
    endforeach()
    if(MSVC)
        target_compile_options(abi_fluent_noexcept PRIVATE /EHs-c- /GR- /W4 /utf-8)
        target_compile_definitions(abi_fluent_noexcept PRIVATE _HAS_EXCEPTIONS=0)
    else()
        target_compile_options(abi_fluent_noexcept PRIVATE -fno-exceptions -fno-rtti -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME abi_fluent_noexcept COMMAND abi_fluent_noexcept)
    add_executable(abi_fluent_scenarios "${root}/tests/abi/FluentScenarios.cpp")
    target_link_libraries(abi_fluent_scenarios PRIVATE OpenXML::Fluent)
    foreach(feature WORD SHEET DECK)
        target_compile_definitions(abi_fluent_scenarios PRIVATE OPENXML_ENABLE_${feature}=$<BOOL:${OPENXML_ENABLE_${feature}}>)
    endforeach()
    if(MSVC)
        target_compile_options(abi_fluent_scenarios PRIVATE /EHsc /W4 /utf-8)
    else()
        target_compile_options(abi_fluent_scenarios PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME abi_fluent_scenarios COMMAND abi_fluent_scenarios)
    add_executable(abi_limits_recovery "${root}/tests/abi/LimitsRecovery.cpp")
    target_link_libraries(abi_limits_recovery PRIVATE OpenXML::Fluent)
    foreach(feature WORD SHEET DECK)
        target_compile_definitions(abi_limits_recovery PRIVATE OPENXML_ENABLE_${feature}=$<BOOL:${OPENXML_ENABLE_${feature}}>)
    endforeach()
    if(MSVC)
        target_compile_options(abi_limits_recovery PRIVATE /EHsc /W4 /utf-8)
    else()
        target_compile_options(abi_limits_recovery PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME abi_limits_recovery COMMAND abi_limits_recovery)
    add_executable(abi_core_opc_regressions "${root}/tests/abi/CoreOpcRegressions.cpp")
    target_link_libraries(abi_core_opc_regressions PRIVATE OpenXML::Fluent)
    foreach(feature WORD SHEET DECK)
        target_compile_definitions(abi_core_opc_regressions PRIVATE OPENXML_ENABLE_${feature}=$<BOOL:${OPENXML_ENABLE_${feature}}>)
    endforeach()
    if(OPENXML_BUILD_PROTOCOL)
        # Link the wrapper to the same fault injector as the test, even in DLL builds.
        target_sources(abi_core_opc_regressions PRIVATE "${root}/protocol/l3_codec/ProtocolC.cpp")
        target_compile_definitions(abi_core_opc_regressions PRIVATE TEST_PROTOCOL OPENXML_PROTOCOL_C_EXPORTS)
        target_link_libraries(abi_core_opc_regressions PRIVATE OpenXML::Protocol)
    endif()
    if(MSVC)
        target_compile_options(abi_core_opc_regressions PRIVATE /EHsc /W4 /utf-8)
    else()
        target_compile_options(abi_core_opc_regressions PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME abi_core_opc_regressions COMMAND abi_core_opc_regressions)
    if(OPENXML_ENABLE_DECK)
        add_executable(abi_deck_regressions "${root}/tests/abi/DeckRegressions.cpp")
        target_link_libraries(abi_deck_regressions PRIVATE OpenXML::Fluent)
        foreach(feature WORD SHEET DECK)
            target_compile_definitions(abi_deck_regressions PRIVATE OPENXML_ENABLE_${feature}=$<BOOL:${OPENXML_ENABLE_${feature}}>)
        endforeach()
        if(OPENXML_BUILD_PROTOCOL)
            target_compile_definitions(abi_deck_regressions PRIVATE TEST_PROTOCOL)
            target_link_libraries(abi_deck_regressions PRIVATE OpenXML::Protocol)
        endif()
        if(MSVC)
            target_compile_options(abi_deck_regressions PRIVATE /EHsc /W4 /utf-8)
        else()
            target_compile_options(abi_deck_regressions PRIVATE -Wall -Wextra)
        endif()
        add_test(NAME abi_deck_regressions COMMAND abi_deck_regressions)
    endif()
    if(OPENXML_ENABLE_SHEET)
        add_executable(abi_sheet_regressions "${root}/tests/abi/SheetRegressions.cpp")
        target_link_libraries(abi_sheet_regressions PRIVATE OpenXML::Fluent)
        foreach(feature WORD SHEET DECK)
            target_compile_definitions(abi_sheet_regressions PRIVATE OPENXML_ENABLE_${feature}=$<BOOL:${OPENXML_ENABLE_${feature}}>)
        endforeach()
        if(OPENXML_BUILD_PROTOCOL)
            target_compile_definitions(abi_sheet_regressions PRIVATE TEST_PROTOCOL)
            target_link_libraries(abi_sheet_regressions PRIVATE OpenXML::Protocol)
        endif()
        if(MSVC)
            target_compile_options(abi_sheet_regressions PRIVATE /EHsc /W4 /utf-8)
        else()
            target_compile_options(abi_sheet_regressions PRIVATE -Wall -Wextra)
        endif()
        add_test(NAME abi_sheet_regressions COMMAND abi_sheet_regressions)
    endif()
    add_executable(abi_live_session_c "${root}/tests/abi/LiveSessionC.c")
    target_compile_features(abi_live_session_c PRIVATE c_std_11)
    target_link_libraries(abi_live_session_c PRIVATE OpenXML::C)
    set_target_properties(abi_live_session_c PROPERTIES LINKER_LANGUAGE CXX)
    if(MSVC)
        target_compile_options(abi_live_session_c PRIVATE /TC /W4 /WX /utf-8)
    else()
        target_compile_options(abi_live_session_c PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
    add_test(NAME abi_live_session_c COMMAND abi_live_session_c)
    if(OPENXML_ENABLE_WORD)
        add_executable(abi_word_regressions "${root}/tests/abi/WordRegressions.cpp")
        target_link_libraries(abi_word_regressions PRIVATE OpenXML::Fluent)
        foreach(feature WORD SHEET DECK)
            target_compile_definitions(abi_word_regressions PRIVATE OPENXML_ENABLE_${feature}=$<BOOL:${OPENXML_ENABLE_${feature}}>)
        endforeach()
        if(OPENXML_BUILD_PROTOCOL)
            target_compile_definitions(abi_word_regressions PRIVATE TEST_PROTOCOL)
            target_link_libraries(abi_word_regressions PRIVATE OpenXML::Protocol)
        endif()
        if(MSVC)
            target_compile_options(abi_word_regressions PRIVATE /EHsc /W4 /utf-8)
        else()
            target_compile_options(abi_word_regressions PRIVATE -Wall -Wextra)
        endif()
        add_test(NAME abi_word_regressions COMMAND abi_word_regressions)
        add_executable(abi_word_fields "${root}/tests/abi/WordFields.c")
        target_compile_features(abi_word_fields PRIVATE c_std_11)
        target_link_libraries(abi_word_fields PRIVATE OpenXML::C)
        set_target_properties(abi_word_fields PROPERTIES LINKER_LANGUAGE CXX)
        set(fields_fixture "${root}/tests/fixtures/word_fields_split_cells.docx")
        if(EMSCRIPTEN)
            target_link_options(abi_word_fields PRIVATE --embed-file "${fields_fixture}@/fields.docx")
            set_property(TARGET abi_word_fields APPEND PROPERTY LINK_DEPENDS "${fields_fixture}")
            set(fields_fixture /fields.docx)
        endif()
        add_test(NAME abi_word_fields COMMAND abi_word_fields "${fields_fixture}")
        add_executable(abi_word_templates "${root}/tests/abi/WordTemplates.c")
        target_compile_features(abi_word_templates PRIVATE c_std_11)
        target_link_libraries(abi_word_templates PRIVATE OpenXML::C)
        set_target_properties(abi_word_templates PROPERTIES LINKER_LANGUAGE CXX)
        if(OPENXML_BUILD_PROTOCOL)
            target_sources(abi_word_templates PRIVATE "${root}/tests/abi/WordTemplateProtocol.cpp")
            target_compile_definitions(abi_word_templates PRIVATE TEST_PROTOCOL)
            target_link_libraries(abi_word_templates PRIVATE OpenXML::Protocol)
        endif()
        add_test(NAME abi_word_templates COMMAND abi_word_templates)
        add_executable(abi_word_review "${root}/tests/abi/WordReview.c")
        target_compile_features(abi_word_review PRIVATE c_std_11)
        target_link_libraries(abi_word_review PRIVATE OpenXML::C)
        set_target_properties(abi_word_review PROPERTIES LINKER_LANGUAGE CXX)
        if(OPENXML_BUILD_PROTOCOL)
            target_sources(abi_word_review PRIVATE "${root}/tests/abi/WordReviewProtocol.cpp")
            target_compile_definitions(abi_word_review PRIVATE TEST_PROTOCOL)
            target_link_libraries(abi_word_review PRIVATE OpenXML::Protocol)
        endif()
        add_test(NAME abi_word_review COMMAND abi_word_review)
        add_executable(abi_word_math "${root}/tests/abi/WordMath.c")
        target_compile_features(abi_word_math PRIVATE c_std_11)
        target_link_libraries(abi_word_math PRIVATE OpenXML::C)
        set_target_properties(abi_word_math PROPERTIES LINKER_LANGUAGE CXX)
        if(OPENXML_BUILD_PROTOCOL)
            target_sources(abi_word_math PRIVATE "${root}/tests/abi/WordMathProtocol.cpp")
            target_include_directories(abi_word_math PRIVATE "${root}/bindings/cpp23")
            target_compile_definitions(abi_word_math PRIVATE TEST_PROTOCOL)
            target_link_libraries(abi_word_math PRIVATE OpenXML::Protocol)
        endif()
        add_test(NAME abi_word_math COMMAND abi_word_math)
        add_executable(abi_word_story_reader "${root}/tests/abi/WordStoryReader.c")
        target_compile_features(abi_word_story_reader PRIVATE c_std_11)
        target_link_libraries(abi_word_story_reader PRIVATE OpenXML::C)
        set_target_properties(abi_word_story_reader PROPERTIES LINKER_LANGUAGE CXX)
        if(OPENXML_BUILD_PROTOCOL)
            target_sources(abi_word_story_reader PRIVATE "${root}/tests/abi/WordStoryReaderProtocol.cpp")
            target_compile_definitions(abi_word_story_reader PRIVATE TEST_PROTOCOL)
            target_link_libraries(abi_word_story_reader PRIVATE OpenXML::Protocol)
        endif()
        add_test(NAME abi_word_story_reader COMMAND abi_word_story_reader)
        add_executable(abi_word_render_view_c "${root}/tests/abi/WordRenderViewC.c")
        target_compile_features(abi_word_render_view_c PRIVATE c_std_11)
        target_link_libraries(abi_word_render_view_c PRIVATE OpenXML::C)
        if(MSVC)
            target_compile_options(abi_word_render_view_c PRIVATE /TC /W4 /WX /utf-8)
        else()
            target_compile_options(abi_word_render_view_c PRIVATE -Wall -Wextra -Wpedantic -Werror)
        endif()
        add_test(NAME abi_word_render_view_c COMMAND abi_word_render_view_c)
        if(OPENXML_BUILD_SHARED AND NOT CMAKE_CROSSCOMPILING AND NOT EMSCRIPTEN)
            # Load purely through LoadLibraryW/dlopen so unloading actually removes the module.
            add_executable(abi_shared_lifecycle "${root}/tests/abi/SharedLibraryLifecycle.cpp")
            target_include_directories(abi_shared_lifecycle PRIVATE "${public}")
            if(NOT WIN32)
                target_link_libraries(abi_shared_lifecycle PRIVATE ${CMAKE_DL_LIBS})
                find_package(Threads REQUIRED)
                target_link_libraries(abi_shared_lifecycle PRIVATE Threads::Threads)
                target_compile_options(abi_shared_lifecycle PRIVATE -Wall -Wextra -Wpedantic)
            else()
                target_compile_options(abi_shared_lifecycle PRIVATE /EHsc /W4 /utf-8)
            endif()
            add_test(NAME abi_shared_lifecycle COMMAND abi_shared_lifecycle "$<TARGET_FILE:openxml>")
        endif()
    endif()
    if(MSVC)
        target_compile_options(abi_commands PRIVATE /EHsc /utf-8)
    endif()
    add_executable(kernel_tests "${root}/tests/kernel/Package.cpp" "${root}/tests/kernel/Transactions.cpp"
        "${root}/tests/kernel/LimitsAndSchema.cpp"
        $<TARGET_OBJECTS:l0_base> $<TARGET_OBJECTS:l1_domain>)
    target_include_directories(kernel_tests PRIVATE "${domain}/include" "${root}/generated/gen_include")
    if(OPENXML_ENABLE_WORD)
        target_sources(kernel_tests PRIVATE "${root}/tests/kernel/WordProjection.cpp")
        set_property(SOURCE ${word_style_sources} APPEND PROPERTY COMPILE_DEFINITIONS OPENXML_WORD_SCAN_PROBES)
    endif()
    openxml_attach_schema(kernel_tests)
    target_link_libraries(kernel_tests PRIVATE openxml_core EXPAT::EXPAT ZLIB::ZLIB)
    if(NOT OPENXML_BUILD_SHARED AND NOT EMSCRIPTEN)
        set_property(SOURCE l0_opc/Package.cpp APPEND PROPERTY COMPILE_DEFINITIONS OPENXML_INFLATE_PROBES)
        target_compile_definitions(kernel_tests PRIVATE OPENXML_INFLATE_PROBES)
    endif()
    add_test(NAME kernel_tests COMMAND kernel_tests)
    if(NOT CMAKE_CROSSCOMPILING)
        add_test(NAME codegen_tests
            COMMAND Python3::Interpreter -m unittest discover -s "${root}/tests/codegen"
            WORKING_DIRECTORY "${root}")
    endif()
    if(OPENXML_BUILD_SHARED AND NOT CMAKE_CROSSCOMPILING AND NOT CMAKE_CXX_FLAGS MATCHES "sanitize=")
        set(conformance_checks vectors flat_opc transactions publication recovery live_session)
        if(OPENXML_ENABLE_SHEET)
            list(APPEND conformance_checks sheet_matrix sheet_numeric sheet_pivot sheet_chart_formula)
        endif()
        if(OPENXML_ENABLE_WORD)
            list(APPEND conformance_checks word_text word_identity word_structure word_templates word_media word_review word_math word_stories word_render_view word_table_split_notes)
        endif()
        if(OPENXML_ENABLE_DECK)
            list(APPEND conformance_checks deck_master_theme deck_smartart deck_media_animations)
        endif()
        if(OPENXML_ENABLE_WORD AND OPENXML_ENABLE_SHEET AND OPENXML_ENABLE_DECK)
            list(APPEND conformance_checks domain_edits)
        endif()
        foreach(check IN LISTS conformance_checks)
            set(args "$<TARGET_FILE:openxml>")
            if(check STREQUAL "vectors")
                list(PREPEND args --library)
            endif()
            add_test(NAME conformance_${check} COMMAND Python3::Interpreter -B
                "${root}/tests/conformance/${check}.py" ${args})
        endforeach()
    endif()
endif()
if(OPENXML_BUILD_FUZZERS)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        message(FATAL_ERROR "OPENXML_BUILD_FUZZERS requires Clang with libFuzzer support")
    endif()
    add_executable(fuzz_package "${root}/tests/fuzz/fuzz_package.cpp")
    target_link_libraries(fuzz_package PRIVATE OpenXML::C)
    target_compile_options(fuzz_package PRIVATE -fsanitize=fuzzer,address,undefined -fno-omit-frame-pointer)
    target_link_options(fuzz_package PRIVATE -fsanitize=fuzzer,address,undefined)
    if(OPENXML_BUILD_PROTOCOL)
        add_executable(fuzz_commands "${root}/tests/fuzz/fuzz_commands.cpp")
        target_link_libraries(fuzz_commands PRIVATE OpenXML::Fluent OpenXML::Protocol)
        target_include_directories(fuzz_commands PRIVATE "${fluent_legacy}")
        foreach(feature WORD SHEET DECK)
            target_compile_definitions(fuzz_commands PRIVATE OPENXML_ENABLE_${feature}=$<BOOL:${OPENXML_ENABLE_${feature}}>)
        endforeach()
        target_compile_options(fuzz_commands PRIVATE -fsanitize=fuzzer,address,undefined -fno-omit-frame-pointer)
        target_link_options(fuzz_commands PRIVATE -fsanitize=fuzzer,address,undefined)
    endif()
endif()
if(OPENXML_BUILD_KERNEL_BENCHMARKS)
    # Keep timing hooks and the barrier after view pinning out of the shared ABI.
    if(NOT OPENXML_BUILD_SHARED AND NOT EMSCRIPTEN)
        add_executable(bench_handles "${root}/tests/bench_kernel/HandleBenchmarks.cpp")
        target_link_libraries(bench_handles PRIVATE OpenXML::Fluent)
        target_include_directories(bench_handles PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/c_api")
        target_compile_definitions(openxml PRIVATE OPENXML_HANDLE_PROBES)
        if(TARGET abi_commands)
            target_include_directories(abi_commands PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/c_api")
            target_compile_definitions(abi_commands PRIVATE OPENXML_HANDLE_PROBES)
        endif()
    endif()
    add_executable(bench_opc
        "${root}/tests/bench_kernel/OpcBenchmarks.cpp"
        ${opc_sources})
    target_link_libraries(bench_opc PRIVATE openxml_core EXPAT::EXPAT ZLIB::ZLIB)
    if(WIN32)
        target_link_libraries(bench_opc PRIVATE psapi)
    endif()
    add_executable(bench_kernel "${root}/tests/bench_kernel/CommandBenchmarks.cpp")
    target_link_libraries(bench_kernel PRIVATE OpenXML::Fluent)
    target_include_directories(bench_kernel PRIVATE "${fluent_legacy}")
    add_executable(bench_save "${root}/tests/bench_kernel/SaveBenchmarks.cpp")
    target_link_libraries(bench_save PRIVATE OpenXML::Fluent)
    target_include_directories(bench_save PRIVATE "${fluent_legacy}")
    if(OPENXML_BUILD_PROTOCOL)
        target_link_libraries(bench_kernel PRIVATE OpenXML::Protocol)
        target_compile_definitions(bench_kernel PRIVATE TEST_PROTOCOL)
    endif()
    foreach(feature WORD SHEET DECK)
        target_compile_definitions(bench_kernel PRIVATE OPENXML_ENABLE_${feature}=$<BOOL:${OPENXML_ENABLE_${feature}}>)
    endforeach()
    if(WIN32)
        target_link_libraries(bench_kernel PRIVATE psapi)
        target_link_libraries(bench_save PRIVATE psapi)
    endif()
    if(MSVC)
        target_compile_options(bench_kernel PRIVATE /utf-8 /EHsc)
        target_compile_options(bench_save PRIVATE /EHsc)
    endif()
endif()
