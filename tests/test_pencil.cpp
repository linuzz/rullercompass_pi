#include "nav_geometry.h"
#include "nav_session.h"
#include "pencil_mark.h"

#include <cmath>
#include <iostream>
#include <string>

namespace {

int g_passed = 0;
int g_failed = 0;

void Expect(bool condition, const char* text, int line) {
    if (!condition) {
        std::cerr << "FAIL linha " << line << ": " << text << "\n";
        ++g_failed;
    } else {
        ++g_passed;
    }
}

void ExpectNear(double actual, double expected, double eps, const char* text, int line) {
    if (!(std::fabs(actual - expected) <= eps)) {
        std::cerr << "FAIL linha " << line << ": " << text << " atual=" << actual << " esperado=" << expected
                  << " eps=" << eps << "\n";
        ++g_failed;
    } else {
        ++g_passed;
    }
}

#define EXPECT(cond) Expect((cond), #cond, __LINE__)
#define EXPECT_NEAR(actual, expected, eps) ExpectNear((actual), (expected), (eps), #actual " ~= " #expected, __LINE__)

using namespace navtools;

bool NearPoint(LatLon a, LatLon b, double eps = 1e-8) {
    return std::fabs(a.lat - b.lat) <= eps && std::fabs(NormalizeLongitude(a.lon - b.lon)) <= eps;
}

double PolylineLength(const ScreenPolyline& line) {
    double length = 0.0;
    for (size_t i = 1; i < line.points.size(); ++i) {
        length += std::hypot(line.points[i].x - line.points[i - 1].x, line.points[i].y - line.points[i - 1].y);
    }
    return length;
}

ToolSession LiveErbl(LatLon center, double bearing, double radius, bool together) {
    ToolSession tools;
    tools.panel_open = true;
    tools.ruler_enabled = true;
    tools.ruler_placed = true;
    tools.ruler_anchor = center;
    tools.ruler_bearing_deg = bearing;
    tools.compass_enabled = true;
    tools.compass_placed = true;
    tools.compass_center = center;
    tools.compass_radius_nm = radius;
    tools.keep_together = together;
    return tools;
}

void TestPalette() {
    const PencilPalette day = PencilPaletteFor(PencilScheme::Day);
    const PencilPalette dusk = PencilPaletteFor(PencilScheme::Dusk);
    const PencilPalette night = PencilPaletteFor(PencilScheme::Night);
    auto gray = [](PencilRgb color) {
        return std::abs(color.r - color.g) <= 8 && std::abs(color.g - color.b) <= 8 && color.r > 70 && color.r < 230;
    };
    EXPECT(gray(day.ink));
    EXPECT(gray(dusk.ink));
    EXPECT(gray(night.ink));
    EXPECT(day.ink.r < night.ink.r);
    EXPECT(day.ink.r != dusk.ink.r);
    EXPECT(night.label_bg.r < day.label_bg.r);
}

void TestCoupledGeometry() {
    PencilMark mark;
    mark.kind = PencilKind::Coupled;
    mark.bearing_deg = 90.0;
    mark.radius_nm = 10.0;
    mark.vrm_center = {0.0, 0.0};
    mark.ebl_anchor = mark.vrm_center;
    const PencilGeometry geometry = DescribePencil(mark);
    EXPECT(geometry.has_forward);
    EXPECT(geometry.has_back);
    EXPECT(!geometry.infinite_line);
    EXPECT(!geometry.full_circle);
    EXPECT(geometry.arcs.size() == 2);
    EXPECT_NEAR(geometry.arcs[0].span_deg, kPencilArcSpanDeg, 1e-12);
    EXPECT_NEAR(geometry.arcs[1].span_deg, kPencilArcSpanDeg, 1e-12);
    EXPECT_NEAR(geometry.arcs[0].center_bearing_deg, 90.0, 1e-9);
    EXPECT_NEAR(geometry.arcs[1].center_bearing_deg, 270.0, 1e-9);
    const LatLon forward = RhumbDestination(mark.vrm_center, 90.0, 10.0 * kPencilCoupledFactor);
    const LatLon back = RhumbDestination(mark.vrm_center, 270.0, 10.0 * kPencilCoupledFactor);
    EXPECT(NearPoint(geometry.forward_end, forward));
    EXPECT(NearPoint(geometry.back_end, back));
    const double chord = 2.0 * 10.0 * std::sin((kPencilArcSpanDeg * 0.5) * kPi / 180.0);
    EXPECT_NEAR(GeodesicDistanceNm(geometry.arcs[0].samples.front(), geometry.arcs[0].samples.back()), chord, 0.05);
    EXPECT_NEAR(GeodesicDistanceNm(geometry.arcs[1].samples.front(), geometry.arcs[1].samples.back()), chord, 0.05);
    EXPECT(NearPoint(geometry.foot, mark.vrm_center));
    EXPECT_NEAR(GeodesicDistanceNm(geometry.foot, geometry.forward_end), 10.5, 0.02);
    EXPECT_NEAR(GeodesicDistanceNm(geometry.foot, geometry.back_end), 10.5, 0.02);
    EXPECT(geometry.bearing_label.find('.') != std::string::npos);
    EXPECT(geometry.bearing_label.find(',') == std::string::npos);
    EXPECT(geometry.bearing_label.find("°") != std::string::npos);
    EXPECT(geometry.radius_label.find("NM") != std::string::npos);
    EXPECT(geometry.radius_label.find(',') == std::string::npos);
    const LatLon high = RhumbDestination({60.0, 10.0}, 45.0, 10.0 * kPencilCoupledFactor);
    PencilMark north;
    north.kind = PencilKind::Coupled;
    north.bearing_deg = 45.0;
    north.radius_nm = 10.0;
    north.vrm_center = {60.0, 10.0};
    north.ebl_anchor = north.vrm_center;
    EXPECT(NearPoint(DescribePencil(north).forward_end, high));
}

void TestSeparatedGeometry() {
    const double radius = 10.0;
    const LatLon center{0.0, 0.0};
    const LatLon east_west = RhumbDestination(center, 0.0, 4.0);
    PencilMark mark;
    mark.kind = PencilKind::Separated;
    mark.bearing_deg = 90.0;
    mark.radius_nm = radius;
    mark.vrm_center = center;
    mark.ebl_anchor = east_west;
    const PencilGeometry geometry = DescribePencil(mark);
    EXPECT(NearPoint(geometry.foot, east_west, 1e-6));
    const LatLon forward = RhumbDestination(geometry.foot, 90.0, radius * kPencilSeparatedFactor);
    const LatLon back = RhumbDestination(geometry.foot, 270.0, radius * kPencilSeparatedFactor);
    EXPECT(NearPoint(geometry.forward_end, forward));
    EXPECT(NearPoint(geometry.back_end, back));
    EXPECT_NEAR(GeodesicDistanceNm(geometry.foot, geometry.forward_end), 12.5, 0.05);
    EXPECT(geometry.arcs.size() == 2);
    for (const PencilArc& arc : geometry.arcs) {
        EXPECT_NEAR(arc.span_deg, 15.0, 1e-12);
        EXPECT(!arc.samples.empty());
        EXPECT_NEAR(GeodesicDistanceNm(center, arc.samples[arc.samples.size() / 2]), radius, 0.05);
    }
    const double left = geometry.arcs[0].center_bearing_deg;
    const double right = geometry.arcs[1].center_bearing_deg;
    EXPECT((left < 180.0) != (right < 180.0));

    PencilMark tangent = mark;
    tangent.ebl_anchor = RhumbDestination(center, 0.0, radius);
    const PencilGeometry touching = DescribePencil(tangent);
    EXPECT(touching.arcs.size() == 1);
    EXPECT_NEAR(touching.arcs[0].span_deg, 15.0, 1e-12);
    EXPECT_NEAR(touching.arcs[0].center_bearing_deg, 0.0, 1.0);

    PencilMark miss = mark;
    miss.ebl_anchor = RhumbDestination(center, 0.0, 20.0);
    const PencilGeometry clear = DescribePencil(miss);
    EXPECT(clear.arcs.empty());
    EXPECT(clear.has_forward);
    EXPECT(clear.has_back);
    EXPECT(NearPoint(clear.forward_end, RhumbDestination(clear.foot, 90.0, 12.5)));

    PencilMark offset = mark;
    offset.vrm_center = {40.0, -10.0};
    offset.ebl_anchor = RhumbDestination(offset.vrm_center, 180.0, 3.0);
    offset.bearing_deg = 80.0;
    offset.radius_nm = 6.0;
    const PencilGeometry shifted = DescribePencil(offset);
    const LatLon foot = RhumbFoot(offset.ebl_anchor, offset.bearing_deg, offset.vrm_center);
    EXPECT(NearPoint(shifted.foot, foot, 1e-7));
    EXPECT(NearPoint(shifted.forward_end, RhumbDestination(foot, 80.0, 6.0 * kPencilSeparatedFactor)));
    EXPECT(NearPoint(shifted.back_end, RhumbDestination(foot, ReciprocalBearing(80.0), 6.0 * kPencilSeparatedFactor)));
}

void TestVrmAndEblOnly() {
    PencilMark vrm;
    vrm.kind = PencilKind::VrmOnly;
    vrm.radius_nm = 2.5;
    vrm.vrm_center = {-22.9, -43.2};
    const PencilGeometry circle = DescribePencil(vrm);
    EXPECT(circle.full_circle);
    EXPECT(!circle.has_forward);
    EXPECT(!circle.has_back);
    EXPECT(circle.arcs.empty());
    EXPECT(circle.bearing_label.empty());
    EXPECT(circle.radius_label == "2.5 NM");
    EXPECT(circle.radius_label.find(',') == std::string::npos);
    MercatorView view;
    PencilMark equator = vrm;
    equator.vrm_center = {0.0, 0.0};
    equator.visible = true;
    view.center = equator.vrm_center;
    view.width = 800;
    view.height = 600;
    view.view_scale_ppm = 0.04;
    const PencilDraw ring = ProjectPencilMarks({equator}, view.Frame(), [&](LatLon point) { return view.Project(point); });
    EXPECT(ring.dashed.empty());
    EXPECT(!ring.solid.empty());
    const double pixels = 2.5 * 1852.0 * view.view_scale_ppm;
    const Vec2 center_px = view.Project(equator.vrm_center);
    bool near_radius = false;
    for (const ScreenPolyline& part : ring.solid) {
        for (const Vec2& point : part.points) {
            if (std::fabs(std::hypot(point.x - center_px.x, point.y - center_px.y) - pixels) < 8.0) {
                near_radius = true;
            }
        }
    }
    EXPECT(near_radius);
    bool miles = false;
    for (const PencilDrawLabel& label : ring.labels) {
        miles = miles || label.text.find("NM") != std::string::npos;
        EXPECT(label.text.find("°") == std::string::npos);
    }
    EXPECT(miles);

    PencilMark ebl;
    ebl.kind = PencilKind::EblOnly;
    ebl.bearing_deg = 123.4;
    ebl.ebl_anchor = {10.0, -30.0};
    ebl.radius_nm = 0.0;
    const PencilGeometry line = DescribePencil(ebl);
    EXPECT(line.infinite_line);
    EXPECT(!line.full_circle);
    EXPECT(line.arcs.empty());
    EXPECT(!line.has_forward);
    EXPECT(line.radius_label.empty());
    EXPECT(line.bearing_label.find("123.4") != std::string::npos);
    EXPECT(line.bearing_label.find(',') == std::string::npos);
    EXPECT(line.bearing_label.find("°") != std::string::npos);
}

void TestDashedReciprocalAndLabels() {
    PencilMark mark;
    mark.visible = true;
    mark.kind = PencilKind::Coupled;
    mark.bearing_deg = 90.0;
    mark.radius_nm = 10.0;
    mark.vrm_center = {0.0, 0.0};
    mark.ebl_anchor = mark.vrm_center;
    MercatorView view;
    view.center = mark.vrm_center;
    view.width = 1400;
    view.height = 900;
    view.view_scale_ppm = 0.02;
    const PencilDraw draw = ProjectPencilMarks({mark}, view.Frame(), [&](LatLon point) { return view.Project(point); });
    EXPECT(!draw.solid.empty());
    EXPECT(draw.dashed.size() > 5);
    double longest_solid = 0.0;
    for (const ScreenPolyline& part : draw.solid) {
        longest_solid = std::max(longest_solid, PolylineLength(part));
    }
    EXPECT(longest_solid > 200.0);
    for (const ScreenPolyline& part : draw.dashed) {
        const double length = PolylineLength(part);
        EXPECT(length > 4.0);
        EXPECT(length < kPencilDashPx + 2.0);
    }
    if (draw.dashed.size() >= 2) {
        const Vec2 end = draw.dashed[0].points.back();
        const Vec2 next = draw.dashed[1].points.front();
        EXPECT_NEAR(std::hypot(next.x - end.x, next.y - end.y), kPencilGapPx, 1.5);
    }
    bool saw_degrees = false;
    bool saw_miles = false;
    for (const PencilDrawLabel& label : draw.labels) {
        EXPECT(label.text.find(',') == std::string::npos);
        if (label.text.find("°") != std::string::npos) {
            saw_degrees = true;
            EXPECT(label.text.find('.') != std::string::npos);
        }
        if (label.text.find("NM") != std::string::npos) {
            saw_miles = true;
        }
    }
    EXPECT(saw_degrees);
    EXPECT(saw_miles);

    PencilMark ebl;
    ebl.visible = true;
    ebl.kind = PencilKind::EblOnly;
    ebl.bearing_deg = 0.0;
    ebl.ebl_anchor = {0.0, 0.0};
    const PencilDraw ray = ProjectPencilMarks({ebl}, view.Frame(), [&](LatLon point) { return view.Project(point); });
    EXPECT(!ray.solid.empty());
    EXPECT(!ray.dashed.empty());
    const Vec2 anchor = view.Project(ebl.ebl_anchor);
    Vec2 solid_far = ray.solid.front().points.front();
    for (const ScreenPolyline& part : ray.solid) {
        for (const Vec2& point : part.points) {
            if (point.y < solid_far.y) {
                solid_far = point;
            }
        }
    }
    Vec2 dashed_far = ray.dashed.front().points.front();
    for (const ScreenPolyline& part : ray.dashed) {
        for (const Vec2& point : part.points) {
            if (point.y > dashed_far.y) {
                dashed_far = point;
            }
        }
    }
    EXPECT(solid_far.y < anchor.y - 20.0);
    EXPECT(std::fabs(solid_far.x - anchor.x) < 2.0);
    EXPECT(dashed_far.y > anchor.y + 20.0);
    bool degree = false;
    bool miles = false;
    for (const PencilDrawLabel& label : ray.labels) {
        degree = degree || label.text.find("°") != std::string::npos;
        miles = miles || label.text.find("NM") != std::string::npos;
    }
    EXPECT(degree);
    EXPECT(!miles);
}

void TestCapturePersistenceAndHide() {
    ToolSession tools = LiveErbl({-15.0, 8.0}, 233.5, 2.5, true);
    const LatLon anchor = tools.ruler_anchor;
    EXPECT(SavePencilMark(tools, 1700000000.0));
    EXPECT(tools.pencil_marks.size() == 1);
    EXPECT(tools.pencil_marks[0].kind == PencilKind::Coupled);
    EXPECT(tools.pencil_marks[0].name == "ERBL 1");
    EXPECT(tools.pencil_marks[0].visible);
    EXPECT(NearPoint(tools.pencil_marks[0].vrm_center, anchor));
    EXPECT(NearPoint(tools.ruler_anchor, anchor));
    EXPECT_NEAR(tools.ruler_bearing_deg, 233.5, 1e-12);
    EXPECT_NEAR(tools.compass_radius_nm, 2.5, 1e-12);
    EXPECT(tools.ruler_enabled);
    EXPECT(tools.compass_enabled);

    tools.keep_together = false;
    tools.compass_center = RhumbDestination(anchor, 90.0, 1.0);
    EXPECT(SavePencilMark(tools, 1700000060.0));
    EXPECT(tools.pencil_marks[1].kind == PencilKind::Separated);
    EXPECT(tools.pencil_marks[1].id == "2");

    tools.compass_center = RhumbDestination(anchor, 90.0, 0.004);
    EXPECT(SavePencilMark(tools, 1700000120.0));
    EXPECT(tools.pencil_marks[2].kind == PencilKind::Coupled);

    tools.ruler_enabled = false;
    EXPECT(SavePencilMark(tools, 1700000200.0));
    EXPECT(tools.pencil_marks.back().kind == PencilKind::VrmOnly);
    EXPECT(DescribePencil(tools.pencil_marks.back()).full_circle);

    tools.ruler_enabled = true;
    tools.compass_enabled = false;
    EXPECT(SavePencilMark(tools, 1700000300.0));
    EXPECT(tools.pencil_marks.back().kind == PencilKind::EblOnly);
    EXPECT(DescribePencil(tools.pencil_marks.back()).infinite_line);
    EXPECT_NEAR(tools.pencil_marks.back().radius_nm, 0.0, 1e-12);

    tools.ruler_enabled = false;
    EXPECT(!SavePencilMark(tools, 1.0));
    tools.ruler_enabled = true;
    tools.compass_enabled = true;
    tools.keep_together = true;
    tools.compass_center = anchor;
    tools.ruler_anchor = anchor;

    EXPECT(PencilMarksOnChart(tools).size() == tools.pencil_marks.size());
    EXPECT(SetPencilVisible(tools, "1", false));
    EXPECT(PencilMarksOnChart(tools).size() == tools.pencil_marks.size() - 1);
    const size_t stored = tools.pencil_marks.size();
    HideToolsForClosedDialog(tools);
    EXPECT(!tools.panel_open);
    EXPECT(!tools.ruler_enabled);
    EXPECT(!tools.compass_enabled);
    EXPECT(PencilMarksOnChart(tools).empty());
    EXPECT(tools.pencil_marks.size() == stored);
    EXPECT(!tools.pencil_marks[0].visible);
    EXPECT(tools.pencil_marks[1].visible);
    tools.panel_open = true;
    const std::vector<PencilMark> back = PencilMarksOnChart(tools);
    EXPECT(back.size() == stored - 1);
    EXPECT(back[0].id == "2");

    const LatLon saved_center = tools.pencil_marks[0].vrm_center;
    FollowOwnship(tools, ShipCentreMode::Centred, MakeOwnshipFix(1.0, 2.0));
    EXPECT(NearPoint(tools.ruler_anchor, {1.0, 2.0}));
    EXPECT(NearPoint(tools.pencil_marks[0].vrm_center, saved_center));

    EXPECT(RenamePencilMark(tools, "2", "  canal\nA\tB\\C  "));
    EXPECT(tools.pencil_marks[1].name == "canal\nA\tB\\C");
    EXPECT(RenamePencilMark(tools, "2", "   "));
    EXPECT(tools.pencil_marks[1].name == "ERBL");
    EXPECT(RenamePencilMark(tools, "2", "nota, 1.5"));
    const std::string summary = PencilMarkSummary(tools.pencil_marks[0]);
    EXPECT(summary.find("045") == std::string::npos || summary.find('.') != std::string::npos);
    EXPECT(PencilMarkSummary(tools.pencil_marks[0]).find("233.5") != std::string::npos);
    EXPECT(PencilMarkSummary(tools.pencil_marks[0]).find(',') == std::string::npos);
    EXPECT(FormatUtcMinute(0.0) == "1970-01-01 00:00 UTC");
    EXPECT(FormatUtcMinute(1700000000.0).find("UTC") != std::string::npos);
    EXPECT(FormatUtcMinute(1700000000.0).find(',') == std::string::npos);

    EXPECT(DeletePencilMark(tools, "4"));
    EXPECT(!DeletePencilMark(tools, "nope"));
    DeleteAllPencilMarks(tools);
    EXPECT(tools.pencil_marks.empty());
    EXPECT(tools.pencil_seq > 5);
    tools.ruler_enabled = true;
    tools.ruler_placed = true;
    tools.compass_enabled = true;
    tools.compass_placed = true;
    EXPECT(SavePencilMark(tools, 10.0));
    EXPECT(tools.pencil_marks[0].id != "1");

    ToolSession round = LiveErbl({12.25, -45.5}, 12.0, 1.25, false);
    round.compass_center = {12.5, -45.0};
    EXPECT(SavePencilMark(round, 1800000000.0));
    round.pencil_marks[0].name = "linha\ncom\ttab\\e,virgula";
    round.pencil_marks[0].visible = false;
    const ConfigValues exported = ExportPluginSettings(round);
    EXPECT(exported.count("PencilMarks") == 1);
    EXPECT(exported.at("PencilMarks").find('\n') == std::string::npos);
    EXPECT(exported.at("RulerEnabled") == "1");
    const ToolSession loaded = ImportPluginSettings(exported);
    EXPECT(loaded.pencil_marks.size() == 1);
    EXPECT(loaded.pencil_marks[0].kind == PencilKind::Separated);
    EXPECT(!loaded.pencil_marks[0].visible);
    EXPECT(loaded.pencil_marks[0].name == round.pencil_marks[0].name);
    EXPECT_NEAR(loaded.pencil_marks[0].bearing_deg, 12.0, 1e-9);
    EXPECT_NEAR(loaded.pencil_marks[0].radius_nm, 1.25, 1e-9);
    EXPECT(NearPoint(loaded.pencil_marks[0].ebl_anchor, round.ruler_anchor));
    EXPECT(NearPoint(loaded.pencil_marks[0].vrm_center, round.compass_center));
    EXPECT_NEAR(loaded.pencil_marks[0].created_unix, 1800000000.0, 1e-6);
    EXPECT(loaded.pencil_seq >= 2);
    EXPECT(loaded.keep_together == round.keep_together);

    ConfigValues comma = exported;
    std::string blob = comma["PencilMarks"];
    const std::string radius_token = "1.25";
    const size_t at = blob.find(radius_token);
    EXPECT(at != std::string::npos);
    if (at != std::string::npos) {
        blob.replace(at, radius_token.size(), "1,25");
    }
    comma["PencilMarks"] = blob;
    const ToolSession from_comma = ImportPluginSettings(comma);
    EXPECT(from_comma.pencil_marks.size() == 1);
    EXPECT_NEAR(from_comma.pencil_marks[0].radius_nm, 1.25, 1e-9);

    const ToolSession legacy = ImportPluginSettings({});
    EXPECT(legacy.pencil_marks.empty());
    EXPECT(legacy.pencil_seq == 1);
    EXPECT_NEAR(legacy.compass_radius_nm, 2.0, 1e-12);

    MercatorView view;
    view.width = 400;
    view.height = 300;
    view.view_scale_ppm = 0.05;
    PencilMark frozen;
    frozen.kind = PencilKind::Coupled;
    frozen.visible = true;
    frozen.bearing_deg = 90.0;
    frozen.radius_nm = 2.0;
    frozen.vrm_center = {0.0, 0.0};
    frozen.ebl_anchor = frozen.vrm_center;
    view.center = frozen.vrm_center;
    const PencilDraw pencil =
        ProjectPencilMarks({frozen}, view.Frame(), [&](LatLon point) { return view.Project(point); });
    ToolState live;
    live.ruler_enabled = true;
    live.ruler_anchor = {20.0, 20.0};
    live.ruler_bearing_deg = 10.0;
    live.compass_enabled = true;
    live.compass_center = {20.0, 20.0};
    live.compass_radius_nm = 1.0;
    const OverlayModel model = BuildOverlay(live, view.Frame(), [&](LatLon point) { return view.Project(point); });
    const Vec2 on_pencil = view.Project(frozen.vrm_center);
    EXPECT(!pencil.solid.empty());
    EXPECT(HitTestOverlay(model, on_pencil) == DragTarget::None);
    EXPECT(NearPoint(PencilFocus(frozen), frozen.vrm_center));
}

}  // namespace

int RunPencilTests() {
    TestPalette();
    TestCoupledGeometry();
    TestSeparatedGeometry();
    TestVrmAndEblOnly();
    TestDashedReciprocalAndLabels();
    TestCapturePersistenceAndHide();
    std::cout << "navtools lapis: " << g_passed << " passaram, " << g_failed << " falharam\n";
    return g_failed;
}
