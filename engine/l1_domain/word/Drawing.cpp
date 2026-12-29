#include "Media.hpp"
#include "TextFormatting.hpp"

namespace ox::word {
auto check_style(WordDrawingStyle& s) noexcept -> Expected<void> {
    if (s.cap == "round") s.cap = "rnd";
    if (s.cap == "square") s.cap = "sq";
    if (s.dash == "dash_dot") s.dash = "dashDot";
    if (s.dash == "long_dash") s.dash = "lgDash";
    if (!s.cap.empty() && !one_of(s.cap, "rnd sq flat")) return invalid;
    if (!s.dash.empty() && !one_of(s.dash, "solid dot dash lgDash dashDot lgDashDot lgDashDotDot "
        "sysDash sysDot sysDashDot sysDashDotDot")) return invalid;
    for (auto arrow : {s.head, s.tail})
        if (!arrow.empty() && !one_of(arrow, "none triangle stealth diamond oval arrow")) return invalid;
    if (!s.compound.empty() && !one_of(s.compound, "sng dbl thickThin thinThick tri")) return invalid;
    for (auto size : {s.head_width, s.head_length, s.tail_width, s.tail_length})
        if (!size.empty() && !one_of(size, "sm med lg")) return invalid;
    if (!s.align.empty() && !one_of(s.align, "left right center inside outside")) return invalid;
    if (s.opacity < -1 || s.opacity > 100000 || s.line_opacity < -1 || s.line_opacity > 100000) return invalid;
    return {};
}

namespace {
bool preset(Text value) noexcept {
    // ST_ShapeType values. Connectors and the native line are also valid
    // geometries even though they are not filled AutoShapes.
    return one_of(value,
        "accentBorderCallout1 accentBorderCallout2 accentBorderCallout3 accentCallout1 accentCallout2 "
        "accentCallout3 actionButtonBackPrevious actionButtonBeginning actionButtonBlank actionButtonDocument "
        "actionButtonEnd actionButtonForwardNext actionButtonHelp actionButtonHome actionButtonInformation "
        "actionButtonMovie actionButtonReturn actionButtonSound arc bentArrow bentConnector2 bentConnector3 "
        "bentConnector4 bentConnector5 bentUpArrow bevel blockArc borderCallout1 borderCallout2 borderCallout3 "
        "bracePair bracketPair callout1 callout2 callout3 can chartPlus chartStar chartX chevron chord "
        "circularArrow cloud cloudCallout corner cornerTabs cube curvedConnector2 curvedConnector3 "
        "curvedConnector4 curvedConnector5 curvedDownArrow curvedLeftArrow curvedRightArrow curvedUpArrow decagon"
        " diagStripe diamond dodecagon donut doubleWave downArrow downArrowCallout ellipse ellipseRibbon "
        "ellipseRibbon2 flowChartAlternateProcess flowChartCollate flowChartConnector flowChartDecision "
        "flowChartDelay flowChartDisplay flowChartDocument flowChartExtract flowChartInputOutput "
        "flowChartInternalStorage flowChartMagneticDisk flowChartMagneticDrum flowChartMagneticTape "
        "flowChartManualInput flowChartManualOperation flowChartMerge flowChartMultidocument "
        "flowChartOfflineStorage flowChartOffpageConnector flowChartOnlineStorage flowChartOr "
        "flowChartPredefinedProcess flowChartPreparation flowChartProcess flowChartPunchedCard "
        "flowChartPunchedTape flowChartSort flowChartSummingJunction flowChartTerminator foldedCorner frame "
        "funnel gear6 gear9 halfFrame heart heptagon hexagon homePlate horizontalScroll irregularSeal1 "
        "irregularSeal2 leftArrow leftArrowCallout leftBrace leftBracket leftCircularArrow leftRightArrow "
        "leftRightArrowCallout leftRightCircularArrow leftRightRibbon leftRightUpArrow leftUpArrow lightningBolt "
        "line lineInv mathDivide mathEqual mathMinus mathMultiply mathNotEqual mathPlus moon noSmoking "
        "nonIsoscelesTrapezoid notchedRightArrow octagon parallelogram pentagon pie pieWedge plaque plaqueTabs "
        "plus quadArrow quadArrowCallout rect ribbon ribbon2 rightArrow rightArrowCallout rightBrace rightBracket"
        " round1Rect round2DiagRect round2SameRect roundRect rtTriangle smileyFace snip1Rect snip2DiagRect "
        "snip2SameRect snipRoundRect squareTabs star10 star12 star16 star24 star32 star4 star5 star6 star7 star8 "
        "straightConnector1 stripedRightArrow sun swooshArrow teardrop trapezoid triangle upArrow upArrowCallout "
        "upDownArrow upDownArrowCallout uturnArrow verticalScroll wave wedgeEllipseCallout wedgeRectCallout "
        "wedgeRoundRectCallout");
}

auto paint(Writer& out, Text color, int32_t opacity) noexcept -> Expected<void> {
    if (color == "none") { out << "<a:noFill/>"; return {}; }
    if (color.starts_with('#')) color.remove_prefix(1);
    if (color.size() != 6 || color.find_first_not_of("0123456789ABCDEFabcdef") != Text::npos) return invalid;
    out << "<a:solidFill><a:srgbClr val=\"" << color << "\">";
    if (opacity >= 0) out << "<a:alpha val=\"" << opacity << "\"/>";
    out << "</a:srgbClr></a:solidFill>";
    return {};
}

void transform(Writer& out, const WordDrawing& item, bool nested, bool group) noexcept {
    const auto& b = item.box;
    out << "<a:xfrm";
    if (item.rotation) out << " rot=\"" << item.rotation << "\"";
    out << "><a:off x=\"" << (nested ? b.x : 0) << "\" y=\"" << (nested ? b.y : 0)
        << "\"/><a:ext cx=\"" << b.width << "\" cy=\"" << b.height << "\"/>";
    if (group) out << "<a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"" << b.width << "\" cy=\"" << b.height << "\"/>";
    out << "</a:xfrm>";
}

auto picture(Writer& out, DrawingContext& c, const WordDrawing& item, uint32_t id, bool nested)
    noexcept -> Expected<void> {
    Text raster, vector;
    if (auto r = c.picture_links(item, raster, vector); !r) return r;
    out << "<pic:pic><pic:nvPicPr><pic:cNvPr id=\"" << id << "\" name=\"";
    out.escape_attr(item.name.empty() ? Text("Picture") : item.name);
    out << "\"/><pic:cNvPicPr><a:picLocks noChangeAspect=\"1\"/></pic:cNvPicPr></pic:nvPicPr>"
           "<pic:blipFill><a:blip r:embed=\"";
    out.escape_attr(raster);
    out << "\">";
    if (item.style.opacity >= 0) out << "<a:alphaModFix amt=\"" << item.style.opacity << "\"/>";
    if (!vector.empty()) {
        out << "<a:extLst><a:ext uri=\"{96DAC541-7B7A-43D3-8B79-37D633B846F1}\"><asvg:svgBlip xmlns:asvg=\""
            << svg << "\" r:embed=\"";
        out.escape_attr(vector);
        out << "\"/></a:ext></a:extLst>";
    }
    out << "</a:blip>";
    if (item.has_crop) {
        if (item.crop[0] + item.crop[2] >= 100000 || item.crop[1] + item.crop[3] >= 100000) return invalid;
        out << "<a:srcRect l=\"" << item.crop[0] << "\" t=\"" << item.crop[1] << "\" r=\""
            << item.crop[2] << "\" b=\"" << item.crop[3] << "\"/>";
    }
    out << "<a:stretch><a:fillRect/></a:stretch></pic:blipFill><pic:spPr>";
    transform(out, item, nested, false);
    out << "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></pic:spPr></pic:pic>";
    return {};
}

auto shape(Writer& out, DrawingContext& c, const WordDrawing& item, uint32_t id, bool nested)
    noexcept -> Expected<void> {
    const auto& s = item.style;
    Text geometry = item.preset.empty() ? Text("rect") : item.preset;
    if (geometry == "round_rect") geometry = "roundRect";
    if (!preset(geometry)) return invalid;
    const bool textbox = item.kind == "textbox";
    out << "<wps:wsp>";
    out << "<wps:cNvPr id=\"" << id << "\" name=\"";
    out.escape_attr(item.name);
    out << "\" descr=\"";
    out.escape_attr(item.alt);
    out << "\"/>";
    out << "<wps:cNvSpPr" << (textbox ? " txBox=\"1\"" : "") << "/><wps:spPr>";
    transform(out, item, nested, false);
    out << "<a:prstGeom prst=\"" << geometry << "\"><a:avLst/></a:prstGeom>";
    const bool line = geometry == "line" || geometry == "lineInv" || geometry.contains("Connector");
    const Text fill = line ? "none" : !item.fill.empty() ? item.fill : textbox ? "FFFFFF" : "4472C4";
    if (auto r = paint(out, fill, s.opacity); !r) return r;
    if (item.line != "none") {
        out << "<a:ln w=\"" << item.line_width << "\"";
        if (!s.cap.empty()) out << " cap=\"" << s.cap << "\"";
        if (!s.compound.empty()) out << " cmpd=\"" << s.compound << "\"";
        out << ">";
        if (auto r = paint(out, item.line.empty() ? Text("1F3864") : item.line,
                           s.line_opacity < 0 && line ? s.opacity : s.line_opacity); !r) return r;
        if (!s.dash.empty()) out << "<a:prstDash val=\"" << s.dash << "\"/>";
        auto arrow = [&](Text tag, Text type, Text width, Text length) {
            if (type.empty()) return;
            out << "<a:" << tag << " type=\"" << type << "\"";
            if (!width.empty()) out << " w=\"" << width << "\"";
            if (!length.empty()) out << " len=\"" << length << "\"";
            out << "/>";
        };
        arrow("headEnd", s.head, s.head_width, s.head_length);
        arrow("tailEnd", s.tail, s.tail_width, s.tail_length);
        out << "</a:ln>";
    }
    out << "</wps:spPr>";
    if (textbox || item.count) {
        out << "<wps:txbx><w:txbxContent>";
        if (!item.count) {
            out << "<w:p";
            if (auto r = author_id(out, "w", c.story.xml.ids, c.story.xml.arena); !r) return r;
            out << "/>";
        }
        for (const auto& p : c.edit.paragraphs.subspan(item.first, item.count)) {
            out << "<w:p";
            if (auto r = author_id(out, "w", c.story.xml.ids, c.story.xml.arena); !r) return r;
            out << ">";
            if (auto r = paragraph_properties(out, c.story.xml, none, p.format); !r) return r;
            if (auto r = emit_runs(out, c.story.xml, c.edit.runs.subspan(p.first, p.count)); !r) return r;
            out << "</w:p>";
        }
        out << "</w:txbxContent></wps:txbx>";
    }
    auto anchor = item.vertical;
    if (anchor == "center" || anchor == "middle") anchor = "ctr";
    if (anchor.empty() || anchor == "top") anchor = "t";
    if (anchor == "bottom") anchor = "b";
    if (!one_of(anchor, "t ctr b just dist")) return invalid;
    out << "<wps:bodyPr wrap=\"square\" lIns=\"" << item.insets[0] << "\" tIns=\"" << item.insets[1]
        << "\" rIns=\"" << item.insets[2] << "\" bIns=\"" << item.insets[3] << "\" anchor=\"" << anchor
        << "\"><a:noAutofit/></wps:bodyPr></wps:wsp>";
    return {};
}

auto draw_node(Writer& out, DrawingContext& c, uint32_t i, WordDrawing item) noexcept -> Expected<void> {
    if (c.doc.cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (i) if (auto r = c.size_picture(item); !r) return r;
    if (item.kind == "image") return picture(out, c, item, c.id + i, i != 0);
    if (item.kind != "group") return shape(out, c, item, c.id + i, i != 0);
    const Text tag = i ? "wpg:grpSp" : "wpg:wgp";
    out << "<" << tag << ">";
    if (i) {
        out << "<wpg:cNvPr id=\"" << c.id + i << "\" name=\"";
        out.escape_attr(item.name);
        out << "\"/>";
    }
    out << "<wpg:cNvGrpSpPr/><wpg:grpSpPr>";
    transform(out, item, i != 0, true);
    out << "</wpg:grpSpPr>";
    for (auto child = i + 1; child < item.next; child = c.edit.drawings[child].next)
        if (auto r = draw_node(out, c, child, c.edit.drawings[child]); !r) return r;
    out << "</" << tag << ">";
    return {};
}

auto anchor(Writer& out, const WordDrawing& item, uint32_t id) noexcept -> Expected<void> {
    const auto& b = item.box;
    Text horizontal = item.horizontal_base.empty() ? "column" : item.horizontal_base;
    Text vertical = item.vertical_base.empty() ? "paragraph" : item.vertical_base;
    if (!one_of(horizontal, "margin page column character leftMargin rightMargin insideMargin outsideMargin") ||
        !one_of(vertical, "margin page paragraph line topMargin bottomMargin insideMargin outsideMargin") ||
        (!item.vertical_position.empty() && !one_of(item.vertical_position, "top bottom center inside outside")))
        return invalid;
    out << "<wp:anchor distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\" simplePos=\"0\" relativeHeight=\""
        << id << "\" behindDoc=\"" << (item.behind || item.wrap == "behind" ? 1 : 0)
        << "\" locked=\"0\" layoutInCell=\"" << (item.layout_in_cell ? 1 : 0)
        << "\" allowOverlap=\"" << (item.allow_overlap ? 1 : 0) << "\">"
           "<wp:simplePos x=\"0\" y=\"0\"/><wp:positionH relativeFrom=\"" << horizontal << "\">";
    if (!item.style.align.empty()) out << "<wp:align>" << item.style.align << "</wp:align>";
    else out << "<wp:posOffset>" << b.x << "</wp:posOffset>";
    out << "</wp:positionH><wp:positionV relativeFrom=\"" << vertical << "\">";
    if (!item.vertical_position.empty()) out << "<wp:align>" << item.vertical_position << "</wp:align>";
    else out << "<wp:posOffset>" << b.y << "</wp:posOffset>";
    out << "</wp:positionV>";
    return {};
}

auto wrap(Writer& out, Text mode) noexcept -> Expected<void> {
    if (mode.empty() || mode == "square") out << "<wp:wrapSquare wrapText=\"bothSides\"/>";
    else if (one_of(mode, "none behind in_front")) out << "<wp:wrapNone/>";
    else if (one_of(mode, "topAndBottom top_bottom top_and_bottom")) out << "<wp:wrapTopAndBottom/>";
    else if (mode == "tight" || mode == "through") {
        const Text tag = mode == "tight" ? "wrapTight" : "wrapThrough";
        out << "<wp:" << tag << " wrapText=\"bothSides\"><wp:wrapPolygon edited=\"0\">"
               "<wp:start x=\"0\" y=\"0\"/><wp:lineTo x=\"0\" y=\"21600\"/>"
               "<wp:lineTo x=\"21600\" y=\"21600\"/><wp:lineTo x=\"21600\" y=\"0\"/>"
               "<wp:lineTo x=\"0\" y=\"0\"/></wp:wrapPolygon></wp:" << tag << ">";
    } else return invalid;
    return {};
}
} // namespace

auto emit_drawing(Writer& out, DrawingContext& c, Text chart_id) noexcept -> Expected<void> {
    const bool is_chart = !chart_id.empty();
    WordDrawing chart{};
    chart.box.width = 5486400;
    chart.box.height = 3200400;
    chart.floating = false;
    chart.name = "Chart";
    auto item = is_chart ? chart : c.edit.drawings.front();
    if (auto r = c.size_picture(item); !r) return r;
    auto uri = is_chart ? c.chart_ns() : item.kind == "image" ? c.picture_ns() : item.kind == "group" ? wpg : wps;
    start_word(out, c.story.xml[0].ns, "r");
    out << "><w:drawing xmlns:wp=\"" << c.wp_ns() << "\" xmlns:a=\"" << c.drawing_ns()
        << "\" xmlns:r=\"" << c.story.office_ns() << "\" xmlns:pic=\"" << c.picture_ns()
        << "\" xmlns:wps=\"" << wps << "\" xmlns:wpg=\"" << wpg << "\">";
    if (item.floating) {
        if (auto r = anchor(out, item, c.id); !r) return r;
    } else out << "<wp:inline>";
    out << "<wp:extent cx=\"" << item.box.width << "\" cy=\"" << item.box.height << "\"/>";
    if (item.floating) if (auto r = wrap(out, item.wrap); !r) return r;
    out << "<wp:docPr id=\"" << c.id << "\" name=\"";
    if (item.name.empty()) out << "Drawing " << c.id;
    else out.escape_attr(item.name);
    out << "\"";
    if (!item.alt.empty()) {
        out << " descr=\"";
        out.escape_attr(item.alt);
        out << "\"";
    }
    out << "/><wp:cNvGraphicFramePr/><a:graphic><a:graphicData uri=\"" << uri << "\">";
    if (is_chart) {
        out << "<c:chart xmlns:c=\"" << c.chart_ns() << "\" r:id=\"";
        out.escape_attr(chart_id);
        out << "\"/>";
    } else if (auto r = draw_node(out, c, 0, item); !r) return r;
    out << "</a:graphicData></a:graphic>" << (item.floating ? "</wp:anchor>" : "</wp:inline>") << "</w:drawing></w:r>";
    return {};
}
} // namespace ox::word
