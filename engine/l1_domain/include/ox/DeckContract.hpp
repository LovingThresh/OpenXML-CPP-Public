#pragma once

/**
 * @file DeckContract.hpp
 * @brief Forward declarations for deck commands and the slide reader contract.
 */

#include "ox/PackageTypes.hpp"

namespace ox {

#if OPENXML_ENABLE_DECK
struct DeckAddSlideSpec;
struct DeckDuplicateSlideSpec;
struct DeckMoveSlideSpec;
struct DeckImportSlideSpec;
struct DeckSlideSizeSpec;
struct DeckSlideBackgroundSpec;
struct DeckInspectSlideSpec;
struct DeckSlideRect;
struct DeckPlaceholderInfo;
struct DeckLayoutInfo;
struct DeckLayoutsResult;
struct DeckKeyValue;
struct DeckTextStyleInfo;
struct DeckFillInfo;
struct DeckMasterInfo;
struct DeckThemeInspectResult;
struct DeckRunInfo;
struct DeckParagraphInfo;
struct DeckShapeInfo;
struct DeckCommentInfo;
struct DeckAnimationInfo;
struct DeckTransitionInfo;
struct DeckSlideInspectResult;
struct DeckFillSpec;
struct DeckLineSpec;
struct DeckShadowSpec;
struct DeckBulletSpec;
struct DeckRunSpec;
struct DeckParagraphSpec;
struct DeckTextBodySpec;
struct DeckPlaceholderTextSpec;
struct DeckSetShapeTextSpec;
struct DeckReadTextSpec;
struct DeckTextItemInfo;
struct DeckTextMatchInfo;
struct DeckReadTextResult;
struct DeckReplaceTextSpec;
struct DeckAddTextBoxSpec;
struct DeckTemplateKV;
struct DeckPlaceholderBind;
struct DeckBindSlideItemSpec;
struct DeckFillTemplateSpec;
struct DeckBindSlideDataSpec;
struct DeckSetListStyleSpec;
struct DeckShapeAdjustment;
struct DeckAddShapeSpec;
struct DeckSetShapeFillSpec;
struct DeckSetShapeShadowSpec;
struct DeckSetShapeGeometrySpec;
struct DeckGroupShapesSpec;
struct DeckConnectorEndpointSpec;
struct DeckAddConnectorSpec;
struct DeckBindConnectorSpec;
struct DeckAlignShapesSpec;
struct DeckSetShapeHyperlinkSpec;
struct DeckSetShapeMetadataSpec;
struct DeckThemeColorSlotEdit;
struct DeckSetThemeColorsFontsSpec;
struct DeckMasterTextStyleEdit;
struct DeckEditMasterLayoutSpec;
struct DeckCloneLayoutSpec;
struct DeckTableRowValues;
struct DeckTableCellStyleSpec;
struct DeckAddTableSpec;
struct DeckUpdateTableCellsSpec;
struct DeckMergeTableCellsSpec;
struct DeckInsertTableRowsSpec;
struct DeckDeleteTableRowsSpec;
struct DeckInsertTableColumnsSpec;
struct DeckDeleteTableColumnsSpec;
struct DeckTableCellInfo;
struct DeckTableMergeInfo;
struct DeckTableInspectResult;
struct DeckAddImageSpec;
struct DeckReplaceImageSpec;
struct DeckSetImageCropSpec;
struct DeckExtractedImageInfo;
struct DeckExtractImagesResult;
struct DeckAddOleObjectSpec;
struct DeckAddChartSpec;
struct DeckUpdateChartDataSpec;
struct DeckChartSeriesInfo;
struct DeckChartInspectResult;
struct DeckSmartArtNodeInfo;
struct DeckSmartArtInspectResult;
struct DeckEditSmartArtSpec;
struct DeckSetTransitionSpec;
struct DeckAddAnimationSpec;
struct DeckAddAvMediaSpec;
struct DeckRemoveAnimationSpec;
struct DeckTransitionInspectInfo;
struct DeckAnimationInspectEntry;
struct DeckMediaTimingInspectEntry;
struct DeckAnimationsInspectResult;
struct DeckManageCommentsSpec;

struct SlideReaderConfig {
    uint64_t max_zip_bytes{};
    uint64_t max_slide_index_bytes{};
    uint64_t max_relationship_bytes{};
    uint64_t max_slide_bytes{};
    uint64_t max_notes_bytes{};
    uint32_t start_slide0{};
    uint32_t max_slides{};
    bool include_notes{};
};

struct SlideReaderStatsData {
    uint64_t slides_read{};
    uint64_t slides_total{};
    uint64_t shapes_read{};
    uint64_t zip_bytes{};
    uint64_t uncompressed_bytes{};
    uint64_t peak_slide_bytes{};
};

struct SlideReaderShapeData {
    uint32_t id{};
    uint32_t kind{};
    uint32_t group_depth{};
    uint32_t first_paragraph{};
    uint32_t paragraph_count{};
    Text name;
};

struct SlideReaderPageData {
    SlabArena strings;
    uint32_t slide_index0{};
    uint32_t slide_id{};
    Text part_uri;
    Text name;
    Text notes;
    Vec<SlideReaderShapeData> shapes;
    Vec<Text> paragraphs;
    explicit SlideReaderPageData(Environment& env) noexcept
        : strings(env.memory, Budget::staging),
          shapes(env.memory, Budget::staging),
          paragraphs(env.memory, Budget::staging) {}
    void reset() noexcept {
        strings.reset();
        slide_index0 = 0;
        slide_id = 0;
        part_uri = {};
        name = {};
        notes = {};
        shapes.clear();
        paragraphs.clear();
    }
};

class SlideReaderCursor {
    struct Impl;
    Environment* env_{};
    Impl* impl_{};
public:
    SlideReaderCursor() = default;
    SlideReaderCursor(const SlideReaderCursor&) = delete;
    auto operator=(const SlideReaderCursor&) -> SlideReaderCursor& = delete;
    ~SlideReaderCursor();

    auto open(Environment& env, Text path, const SlideReaderConfig& cfg, Cancel cancel = {}) noexcept -> Expected<void>;
    auto next(bool& has_slide, SlideReaderPageData*& out_page, Cancel cancel = {}) noexcept -> Expected<void>;
    auto skip(uint32_t count, uint32_t& out_skipped, Cancel cancel = {}) noexcept -> Expected<void>;
    auto stats() const noexcept -> SlideReaderStatsData;
    void close() noexcept;
};

struct DeckRenderQuerySpec;
struct DeckRenderThemeColorData;
struct DeckRenderThemeData;
struct DeckRenderMasterData;
struct DeckRenderLayoutData;
struct DeckRenderSlideSummaryData;
struct DeckRenderPresentationData;
struct DeckRenderShapeData;
struct DeckRenderParagraphData;
struct DeckRenderRunData;
struct DeckRenderTableData;
struct DeckRenderTableCellData;
struct DeckRenderChartSeriesData;
struct DeckRenderChartData;
struct DeckRenderResourceData;
struct DeckRenderSlideData;
#endif

} // namespace ox
