/// 14 - Deck Projections and Reader: layouts, theme, typed render views, and SlideReader.
#include <openxml/fluent.hpp>
#include "SampleFiles.hpp"

#include <cstdio>
#include <expected>
#include <filesystem>

using namespace openxml::fluent;

namespace {

auto run(const std::filesystem::path& path) -> Status {
    auto env = Env::create();
    if (!env) return std::unexpected(env.error());
    auto doc = env->create_deck();
    if (!doc) return std::unexpected(doc.error());

    auto authored = doc->transact([](Transaction& tx) -> Status {
        auto deck = tx.deck();
        if (auto rc = as_status(deck.add_slides(3, "blank")); !rc) return rc;
        return deck.batch(loc::slide(0))
            .add_text_box(make_bounds_in(0.5, 0.5, 5.0, 1.0), "Overview Slide", "TitleBox")
            .finish();
    });
    if (!authored) return authored;

    if (auto saved = doc->save(path); !saved) return saved;

    auto reopened = env->open(path);
    if (!reopened) return std::unexpected(reopened.error());
    auto view = reopened->acquire_view();
    if (!view) return std::unexpected(view.error());

    auto text = reopened->deck().read_text(*view, loc::slide(0));
    if (!text || !(*text)["text"].text().contains("Overview Slide")) {
        return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    }
    auto layouts = reopened->deck().list_layouts(*view);
    auto theme = reopened->deck().inspect_theme(*view);
    if (!layouts || (*layouts)["layouts"].child_count() == 0 ||
        !theme || (*theme)["slide_size"]["width_emu"].integer() <= 0) {
        return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    }

    // Typed render projections provide layout-ready snapshots directly over the C ABI.
    auto presentation = view->project_deck_presentation();
    auto page = view->project_deck_slide(0);
    if (!presentation || !presentation->as_deck_presentation() ||
        !page || !page->as_deck_slide()) {
        return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    }

    // Stream slide metadata sequentially to verify final slide count and ordering.
    auto reader = SlideReader::open(*env, path);
    if (!reader) return std::unexpected(reader.error());
    unsigned slides = 0;
    while (true) {
        auto next = reader->read_next();
        if (!next) return std::unexpected(next.error());
        if (!*next) break;
        if ((*next)->slide_index0 != slides) {
            return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
        }
        ++slides;
    }
    if (slides != 3) return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    return {};
}

} // namespace

int main() {
    sample::Files files;
    if (!files) {
        std::fputs("Cannot create a private sample directory\n", stderr);
        return 1;
    }
    if (auto status = run(files.path("projections.pptx")); !status) {
        std::fprintf(stderr, "%s\n", status.error().describe().c_str());
        return 1;
    }
    std::puts("14_deck_projections_and_reader: ok");
    return 0;
}
