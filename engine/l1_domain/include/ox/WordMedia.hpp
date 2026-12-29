#pragma once
#include "ox/Engine.hpp"

#if OPENXML_ENABLE_WORD
namespace ox {

struct WordDrawingStyle {
    Text dash{}, cap{}, head{}, tail{}, align{};
    Text compound{}, head_width{}, head_length{}, tail_width{}, tail_length{};
    int32_t opacity{-1}, line_opacity{-1};
};
namespace word { auto check_style(WordDrawingStyle&) noexcept -> Expected<void>; }
struct WordDrawingBox {
    int64_t x{}, y{}, width{}, height{};
    uint8_t present{};
};
struct WordDrawingParagraph {
    WordParagraphFormat format{};
    uint32_t first{}, count{};
};
struct WordDrawing {
    Text kind{}, preset{}, name{}, alt{}, wrap{}, source{}, fallback{}, svg{};
    Text fill{}, line{}, vertical{}, alignment{}, horizontal_base{}, vertical_base{}, vertical_position{};
    WordDrawingBox box{};
    WordDrawingStyle style{};
    WordRunFormat defaults{};
    int32_t insets[4]{91440, 45720, 91440, 45720};
    int32_t crop[4]{};
    int32_t line_width{12700}, rotation{};
    uint32_t first{}, count{}, next{};
    bool behind{}, floating{true}, has_crop{}, allow_overlap{true}, layout_in_cell{true};
};
struct WordMediaEdit {
    enum class Kind { Insert, Format, Chart, Equation, Object };
    Kind kind{Kind::Insert};
    Text anchor{}, position{}, locator{};
    WordDrawingStyle style{};
    std::span<const WordDrawing> drawings{};
    std::span<const WordDrawingParagraph> paragraphs{};
    std::span<const WordRun> runs{};
    Text chart_type{}, title{}, omml{};
    std::span<const Text> categories{};
    std::span<const DrawingChartSeriesSpec> series{};
    Bytes data{};
    Text path{}, filename{}, extension{}, mime{}, object_kind{}, label{};
};
struct WordImageInfo {
    Text id{}, uri{}, mime{}, hash{}, base64{};
    uint64_t size{};
    uint32_t width{}, height{};
};
struct WordImageList {
    SlabArena strings;
    Vec<WordImageInfo> items;
    explicit WordImageList(Environment& env) noexcept :
        strings(env.memory, Budget::staging), items(env.memory, Budget::staging) {}
};
auto list_word_images(const Document&, Text id, bool extract, WordImageList&) noexcept -> Expected<void>;
} // namespace ox
#endif
