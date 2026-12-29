/// 13 - Deck Slides and Shapes: DeckBatch, alignment, hyperlinks, z-order, notes, and comments.
#include <openxml/fluent.hpp>
#include "SampleFiles.hpp"

#include <array>
#include <cstdio>
#include <expected>
#include <filesystem>
#include <string_view>

using namespace openxml::fluent;

namespace {

constexpr auto kSpeakerNote = "Speaker note for slide 1.";

auto run(const std::filesystem::path& path) -> Status {
    auto env = Env::create();
    if (!env) return std::unexpected(env.error());
    auto doc = env->create_deck();
    if (!doc) return std::unexpected(doc.error());

    const auto slide0 = loc::slide(0);
    const auto badge = loc::shape_named("BadgeShape");
    const auto note = loc::shape_named("NoteShape");
    const std::array<std::string_view, 2> aligned{badge, note};

    auto authored = doc->transact([&](Transaction& tx) -> Status {
        auto deck = tx.deck();
        if (auto rc = as_status(deck.add_slide("blank")); !rc) return rc;

        // Bind DeckBatch to "slide:0"; each step resolves that locator anew.
        if (auto batched = deck.batch(slide0)
                .set_slide_background_color(rgb(0xF8FAFC))
                .add_text_box(make_bounds_in(0.5, 0.5, 4.0, 0.9), "Fluent Presentation", "TitleBox")
                .add_shape("roundRect", make_bounds_in(0.5, 1.7, 2.4, 1.0), "BadgeShape", "C++23")
                .add_shape("rect", make_bounds_in(2.5, 3.0, 2.4, 0.8), "NoteShape", "Zero XML")
                .align_shapes(aligned, "left")
                .set_shape_hyperlink(badge, "https://example.org", "Open")
                .set_shape_zorder(badge, OPENXML_DECK_ACTION_SET_SHAPE_ZORDER_BRING_TO_FRONT)
                .set_slide_notes(kSpeakerNote)
                .set_transition("fade", "medium")
                .add_comment("Approved for release", "Reviewer")
                .finish(); !batched) {
            return batched;
        }

        // Operations without a slide_locator parameter compose directly on the facade.
        if (auto fill = as_status(deck.set_shape_fill_solid(badge, "#1F4E79", 90.0)); !fill) {
            return fill;
        }
        auto added = deck.add_slides(2, "blank");
        if (!added) return std::unexpected(added.error());
        if (added->changed != 2) return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
        return {};
    });
    if (!authored) return authored;

    if (auto saved = doc->save(path); !saved) return saved;

    auto reopened = env->open(path);
    if (!reopened) return std::unexpected(reopened.error());
    auto view = reopened->acquire_view();
    if (!view) return std::unexpected(view.error());
    auto slide = reopened->deck().inspect_slide(*view, slide0);
    if (!slide) return std::unexpected(slide.error());
    if (!(*slide)["notes"].text().contains(kSpeakerNote) ||
        (*slide)["comments"][0]["text"].text() != "Approved for release") {
        return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    }

    bool found_badge = false;
    bool found_note = false;
    const auto expected_x = in_to_emu(0.5);
    for (const auto shape : (*slide)["shapes"].children()) {
        const auto name = shape["name"].text();
        if (name == "BadgeShape") {
            const auto fill = shape["fill"];
            found_badge = fill["color"].text() == "1F4E79" &&
                          fill["alpha_pct100k"].integer() == 90000 &&
                          shape["bounds"]["x_emu"].integer() == expected_x;
        } else if (name == "NoteShape") {
            found_note = shape["bounds"]["x_emu"].integer() == expected_x;
        }
    }
    if (!found_badge || !found_note) return std::unexpected(Error::from_code(OPENXML_ERR_VALIDATION));
    return {};
}

} // namespace

int main() {
    sample::Files files;
    if (!files) {
        std::fputs("Cannot create a private sample directory\n", stderr);
        return 1;
    }
    if (auto status = run(files.path("shapes.pptx")); !status) {
        std::fprintf(stderr, "%s\n", status.error().describe().c_str());
        return 1;
    }
    std::puts("13_deck_slides_and_shapes: ok");
    return 0;
}
