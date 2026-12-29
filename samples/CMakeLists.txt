cmake_minimum_required(VERSION 3.24)
project(OpenXMLSamples LANGUAGES C CXX)

find_package(OpenXML CONFIG REQUIRED COMPONENTS C Fluent)
enable_testing()

function(ox_add_cpp_sample target source)
    add_executable(${target} "${source}")
    target_link_libraries(${target} PRIVATE OpenXML::Fluent)
    if(MSVC)
        target_compile_options(${target} PRIVATE /EHsc /W4 /utf-8)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME ${target} COMMAND ${target})
endfunction()

# Part I: First 5 Minutes - Minimal Start & Error Model
ox_add_cpp_sample(01_hello_word 01_hello_word.cpp)
ox_add_cpp_sample(02_open_and_read 02_open_and_read.cpp)
ox_add_cpp_sample(03_errors_and_diagnostics 03_errors_and_diagnostics.cpp)

# Part II: Why Transactions, MVCC & Differential Validation Exist
ox_add_cpp_sample(04_transactions_and_rollback 04_transactions_and_rollback.cpp)
ox_add_cpp_sample(05_mvcc_views_and_borrows 05_mvcc_views_and_borrows.cpp)
ox_add_cpp_sample(06_differential_validation 06_differential_validation.cpp)

# Part III: Word, Excel & PowerPoint Authoring
ox_add_cpp_sample(07_word_rich_text_and_formatting 07_word_rich_text_and_formatting.cpp)
ox_add_cpp_sample(08_word_tables_styles_and_math 08_word_tables_styles_and_math.cpp)
ox_add_cpp_sample(09_word_templates_and_streaming 09_word_templates_and_streaming.cpp)
ox_add_cpp_sample(10_excel_cells_and_formulas 10_excel_cells_and_formulas.cpp)
ox_add_cpp_sample(11_excel_styling_and_layout 11_excel_styling_and_layout.cpp)
ox_add_cpp_sample(12_excel_streaming_io 12_excel_streaming_io.cpp)
ox_add_cpp_sample(13_deck_slides_and_shapes 13_deck_slides_and_shapes.cpp)
ox_add_cpp_sample(14_deck_projections_and_reader 14_deck_projections_and_reader.cpp)

# Part IV: Production Host Architecture & Escape Hatches
ox_add_cpp_sample(15_staged_publication 15_staged_publication.cpp)
ox_add_cpp_sample(16_throwing_and_live_session 16_throwing_and_live_session.cpp)

add_executable(17_embedded_noexcept_budgets 17_embedded_noexcept_budgets.cpp)
target_link_libraries(17_embedded_noexcept_budgets PRIVATE OpenXML::Fluent)
if(MSVC)
    target_compile_options(17_embedded_noexcept_budgets PRIVATE /EHs-c- /GR- /W4 /utf-8)
    target_compile_definitions(17_embedded_noexcept_budgets PRIVATE _HAS_EXCEPTIONS=0)
else()
    target_compile_options(17_embedded_noexcept_budgets PRIVATE -fno-exceptions -fno-rtti -Wall -Wextra -Wpedantic)
endif()
add_test(NAME 17_embedded_noexcept_budgets COMMAND 17_embedded_noexcept_budgets)

add_executable(18_c11_pure_abi 18_c11_pure_abi.c)
target_link_libraries(18_c11_pure_abi PRIVATE OpenXML::C)
set_target_properties(18_c11_pure_abi PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
if(MSVC)
    target_compile_options(18_c11_pure_abi PRIVATE /TC /W4 /WX /utf-8)
else()
    target_compile_options(18_c11_pure_abi PRIVATE -std=c11 -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME 18_c11_pure_abi COMMAND 18_c11_pure_abi)
