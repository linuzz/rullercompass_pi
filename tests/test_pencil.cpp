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
    EXPECT(ring.labels.empty());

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
    EXPECT(draw.labels.empty());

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
    EXPECT(ray.labels.empty());
}

PencilArea WideAround(LatLon point) { return MakeGeoBox(point.lat - 5.0, point.lat + 5.0, point.lon - 5.0, point.lon + 5.0); }

void TestCapturePersistenceAndHide() {
    ToolSession tools = LiveErbl({-15.0, 8.0}, 233.5, 2.5, true);
    const LatLon anchor = tools.ruler_anchor;
    EXPECT(SavePencilMark(tools, WideAround(tools.compass_center), 1700000000.0));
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
    EXPECT(SavePencilMark(tools, WideAround(tools.compass_center), 1700000060.0));
    EXPECT(tools.pencil_marks[1].kind == PencilKind::Separated);
    EXPECT(tools.pencil_marks[1].id == "2");

    tools.compass_center = RhumbDestination(anchor, 90.0, 0.004);
    EXPECT(SavePencilMark(tools, WideAround(tools.compass_center), 1700000120.0));
    EXPECT(tools.pencil_marks[2].kind == PencilKind::Coupled);

    tools.ruler_enabled = false;
    EXPECT(SavePencilMark(tools, WideAround(tools.compass_center), 1700000200.0));
    EXPECT(tools.pencil_marks.back().kind == PencilKind::VrmOnly);
    EXPECT(DescribePencil(tools.pencil_marks.back()).full_circle);

    tools.ruler_enabled = true;
    tools.compass_enabled = false;
    EXPECT(SavePencilMark(tools, WideAround(tools.ruler_anchor), 1700000300.0));
    EXPECT(tools.pencil_marks.back().kind == PencilKind::EblOnly);
    const PencilGeometry clipped_line = DescribePencil(tools.pencil_marks.back());
    EXPECT(!clipped_line.infinite_line);
    EXPECT(clipped_line.has_forward);
    EXPECT(clipped_line.has_back);
    EXPECT_NEAR(tools.pencil_marks.back().radius_nm, 0.0, 1e-12);

    tools.ruler_enabled = false;
    EXPECT(!SavePencilMark(tools, WideAround(tools.ruler_anchor), 1.0));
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
    EXPECT(SavePencilMark(tools, WideAround(tools.compass_center), 10.0));
    EXPECT(tools.pencil_marks[0].id != "1");

    ToolSession round = LiveErbl({12.25, -45.5}, 12.0, 1.25, false);
    round.compass_center = {12.5, -45.0};
    EXPECT(SavePencilMark(round, WideAround(round.compass_center), 1800000000.0));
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

PencilMark MarkAt(PencilKind kind, LatLon anchor, LatLon center, double bearing, double radius, const PencilArea& area) {
    PencilMark mark;
    mark.visible = true;
    mark.kind = kind;
    mark.ebl_anchor = anchor;
    mark.vrm_center = center;
    mark.bearing_deg = bearing;
    mark.radius_nm = radius;
    mark.area = area;
    mark.id = "9";
    return mark;
}

void TestAreaClip() {
    const PencilArea east = MakeGeoBox(-1.0, 1.0, 1.0, 2.0);
    PencilMark forward = MarkAt(PencilKind::EblOnly, {0.0, 0.0}, {0.0, 0.0}, 90.0, 0.0, east);
    const PencilGeometry going = DescribePencil(forward);
    EXPECT(going.has_forward);
    EXPECT(!going.has_back);
    EXPECT(!going.infinite_line);
    EXPECT_NEAR(GeodesicDistanceNm(going.foot, going.forward_end), 60.0, 0.2);
    EXPECT(going.bearing_label.find("090.0") != std::string::npos);
    EXPECT(going.bearing_label.find(',') == std::string::npos);

    const PencilArea west = MakeGeoBox(-1.0, 1.0, -2.0, -1.0);
    const PencilGeometry back = DescribePencil(MarkAt(PencilKind::EblOnly, {0.0, 0.0}, {0.0, 0.0}, 90.0, 0.0, west));
    EXPECT(!back.has_forward);
    EXPECT(back.has_back);
    EXPECT_NEAR(GeodesicDistanceNm(back.foot, back.back_end), 60.0, 0.2);
    MercatorView view;
    view.center = {0.0, -1.5};
    view.width = 800;
    view.height = 600;
    view.view_scale_ppm = 0.05;
    PencilMark dashed = MarkAt(PencilKind::EblOnly, {0.0, 0.0}, {0.0, 0.0}, 90.0, 0.0, west);
    dashed.visible = true;
    const PencilDraw dashed_draw =
        ProjectPencilMarks({dashed}, view.Frame(), [&](LatLon point) { return view.Project(point); });
    EXPECT(dashed_draw.solid.empty());
    EXPECT(!dashed_draw.dashed.empty());
    EXPECT(dashed_draw.labels.empty());

    const PencilArea both = MakeGeoBox(-1.0, 1.0, -1.0, 1.0);
    const PencilGeometry through = DescribePencil(MarkAt(PencilKind::EblOnly, {0.0, 0.0}, {0.0, 0.0}, 90.0, 0.0, both));
    EXPECT(through.has_forward);
    EXPECT(through.has_back);
    EXPECT(NearPoint(through.foot, {0.0, 0.0}, 1e-4));

    PencilMark vrm = MarkAt(PencilKind::VrmOnly, {0.0, 0.0}, {0.0, 0.0}, 0.0, 30.0, MakeGeoBox(-0.1, 0.1, -1.0, 1.0));
    const PencilGeometry arcs = DescribePencil(vrm);
    EXPECT(!arcs.full_circle);
    EXPECT(arcs.arcs.size() == 2);
    EXPECT(!arcs.has_forward);
    EXPECT(arcs.radius_label == "30 NM");

    const PencilGeometry east_arc =
        DescribePencil(MarkAt(PencilKind::VrmOnly, {0.0, 0.0}, {0.0, 0.0}, 0.0, 30.0, MakeGeoBox(-1.0, 1.0, 0.2, 1.0)));
    EXPECT(east_arc.arcs.size() == 1);
    EXPECT(!east_arc.full_circle);

    const PencilGeometry whole =
        DescribePencil(MarkAt(PencilKind::VrmOnly, {0.0, 0.0}, {0.0, 0.0}, 0.0, 10.0, MakeGeoBox(-1.0, 1.0, -1.0, 1.0)));
    EXPECT(whole.full_circle);
    EXPECT(whole.arcs.empty());

    ToolSession outside = LiveErbl({0.0, 0.0}, 90.0, 10.0, true);
    const int seq = outside.pencil_seq;
    EXPECT(!SavePencilMark(outside, MakeGeoBox(5.0, 6.0, 5.0, 6.0), 10.0));
    EXPECT(outside.pencil_marks.empty());
    EXPECT(outside.pencil_seq == seq);

    ToolSession coupled = LiveErbl({0.0, 0.0}, 90.0, 10.0, true);
    EXPECT(SavePencilMark(coupled, MakeGeoBox(-1.0, 1.0, -1.0, 1.0), 20.0));
    EXPECT(coupled.pencil_marks[0].kind == PencilKind::Coupled);
    const PencilGeometry together = DescribePencil(coupled.pencil_marks[0]);
    EXPECT(together.has_forward);
    EXPECT(together.has_back);
    EXPECT(together.full_circle || !together.arcs.empty());

    ToolSession apart = LiveErbl({0.0, 0.0}, 90.0, 10.0, false);
    apart.ruler_anchor = {1.0, 0.0};
    EXPECT(SavePencilMark(apart, MakeGeoBox(-0.3, 0.3, -0.5, 0.5), 21.0));
    EXPECT(apart.pencil_marks.back().kind == PencilKind::VrmOnly);
    EXPECT(SavePencilMark(apart, MakeGeoBox(0.7, 1.3, -0.5, 0.5), 22.0));
    EXPECT(apart.pencil_marks.back().kind == PencilKind::EblOnly);
    EXPECT(SavePencilMark(apart, MakeGeoBox(-0.2, 1.3, -0.5, 0.5), 23.0));
    EXPECT(apart.pencil_marks.back().kind == PencilKind::Separated);

    ToolSession only_line = LiveErbl({0.0, 0.0}, 45.0, 4.0, true);
    only_line.compass_enabled = false;
    EXPECT(SavePencilMark(only_line, MakeGeoBox(-0.5, 0.5, -0.5, 0.5), 24.0));
    EXPECT(only_line.pencil_marks.back().kind == PencilKind::EblOnly);
    ToolSession only_ring = LiveErbl({0.0, 0.0}, 45.0, 4.0, true);
    only_ring.ruler_enabled = false;
    EXPECT(SavePencilMark(only_ring, MakeGeoCircle({0.0, 0.0}, 8.0), 25.0));
    EXPECT(only_ring.pencil_marks.back().kind == PencilKind::VrmOnly);
    EXPECT(DescribePencil(only_ring.pencil_marks.back()).full_circle);
}

void TestCircleClipHoverAndLegacy() {
    PencilMark line = MarkAt(PencilKind::EblOnly, {0.0, 0.0}, {0.0, 0.0}, 90.0, 0.0, MakeGeoCircle({0.0, 0.0}, 10.0));
    const PencilGeometry chord = DescribePencil(line);
    EXPECT(chord.has_forward);
    EXPECT(chord.has_back);
    EXPECT_NEAR(GeodesicDistanceNm(chord.foot, chord.forward_end), 10.0, 0.05);
    EXPECT_NEAR(GeodesicDistanceNm(chord.foot, chord.back_end), 10.0, 0.05);

    const PencilGeometry bite = DescribePencil(
        MarkAt(PencilKind::VrmOnly, {0.0, 0.0}, {0.0, 0.0}, 0.0, 10.0, MakeGeoCircle(RhumbDestination({0.0, 0.0}, 90.0, 10.0), 4.0)));
    EXPECT(!bite.full_circle);
    EXPECT(bite.arcs.size() == 1);
    EXPECT(!bite.arcs[0].samples.empty());
    const LatLon mid = bite.arcs[0].samples[bite.arcs[0].samples.size() / 2];
    EXPECT_NEAR(GeodesicDistanceNm({0.0, 0.0}, mid), 10.0, 0.05);
    EXPECT(GeodesicDistanceNm(RhumbDestination({0.0, 0.0}, 90.0, 10.0), mid) < 4.0);

    ToolSession miss = LiveErbl({0.0, 0.0}, 90.0, 10.0, true);
    EXPECT(!SavePencilMark(miss, MakeGeoCircle({10.0, 10.0}, 1.0), 3.0));
    EXPECT(miss.pencil_marks.empty());
    EXPECT(!SavePencilMark(miss, MakeGeoCircle({0.0, 0.0}, 0.0), 3.0));

    PencilMark both = MarkAt(PencilKind::Coupled, {0.0, 0.0}, {0.0, 0.0}, 45.0, 2.5, MakeGeoBox(-0.5, 0.5, -0.5, 0.5));
    both.id = "hover";
    both.name = "ERBL 4";
    MercatorView view;
    view.center = {0.0, 0.0};
    view.width = 900;
    view.height = 700;
    view.view_scale_ppm = 0.08;
    auto project = [&](LatLon point) { return view.Project(point); };
    const PencilDraw draw = ProjectPencilMarks({both}, view.Frame(), project);
    EXPECT(draw.labels.empty());
    EXPECT(!draw.solid.empty());
    const PencilHit on_center = HitTestPencilMarks({both}, view.Project({0.0, 0.0}), view.Frame(), project);
    EXPECT(on_center.hit);
    EXPECT(on_center.text.find("045.0") != std::string::npos);
    EXPECT(on_center.text.find("225.0") != std::string::npos);
    EXPECT(on_center.text.find("2.5 NM") != std::string::npos);
    EXPECT(on_center.text.find(',') == std::string::npos);
    const LatLon east = RhumbDestination({0.0, 0.0}, 90.0, 2.5);
    const PencilHit on_ring = HitTestPencilMarks({both}, view.Project(east), view.Frame(), project);
    EXPECT(on_ring.hit);
    EXPECT(on_ring.id == "hover");
    const PencilHit away = HitTestPencilMarks({both}, {2.0, 2.0}, view.Frame(), project);
    EXPECT(!away.hit);

    PencilMark miles = MarkAt(PencilKind::VrmOnly, {0.0, 0.0}, {0.0, 0.0}, 0.0, 2.5, MakeGeoCircle({0.0, 0.0}, 5.0));
    const PencilHit range_only = HitTestPencilMarks({miles}, view.Project(east), view.Frame(), project);
    EXPECT(range_only.hit);
    EXPECT(range_only.text == "2.5 NM");
    EXPECT(PencilHoverText(line) == FormatBearingPair(90.0));

    const std::string legacy =
        "v1 4\n2\n1\t1\t1700000000\tcoupled\t90\t10\t0\t0\t0\t0\tERBL 1\n"
        "bad line without enough fields\n"
        "2\t0\t1700000060\tebl\t12.5\t0\t1\t2\t1\t2\tnome\n";
    std::vector<PencilMark> loaded;
    int seq = 1;
    EXPECT(DeserializePencilMarks(legacy, loaded, seq));
    EXPECT(loaded.size() == 2);
    EXPECT(loaded[0].area.kind == PencilAreaKind::Legacy);
    EXPECT(loaded[0].kind == PencilKind::Coupled);
    const PencilGeometry old = DescribePencil(loaded[0]);
    EXPECT(old.arcs.size() == 2);
    EXPECT_NEAR(GeodesicDistanceNm(old.foot, old.forward_end), 10.0 * kPencilCoupledFactor, 0.05);
    EXPECT(loaded[1].kind == PencilKind::EblOnly);
    EXPECT(DescribePencil(loaded[1]).infinite_line);
    EXPECT(seq >= 3);

    ToolSession fresh = LiveErbl({0.0, 0.0}, 90.0, 3.5, false);
    fresh.ruler_anchor = {0.2, 0.1};
    EXPECT(SavePencilMark(fresh, MakeGeoCircle({0.0, 0.0}, 6.25), 1800000000.0));
    const ConfigValues exported = ExportPluginSettings(fresh);
    const ToolSession again = ImportPluginSettings(exported);
    EXPECT(again.pencil_marks.size() == 1);
    EXPECT(again.pencil_marks[0].area.kind == PencilAreaKind::Circle);
    EXPECT_NEAR(again.pencil_marks[0].area.circle_radius_nm, 6.25, 1e-9);
    EXPECT(NearPoint(again.pencil_marks[0].area.circle_center, {0.0, 0.0}));
    EXPECT(again.pencil_marks[0].kind == PencilKind::Separated || again.pencil_marks[0].kind == PencilKind::Coupled ||
           again.pencil_marks[0].kind == PencilKind::VrmOnly || again.pencil_marks[0].kind == PencilKind::EblOnly);

    std::string blob = exported.at("PencilMarks");
    const size_t radius_at = blob.find("6.25");
    EXPECT(radius_at != std::string::npos);
    if (radius_at != std::string::npos) {
        blob.replace(radius_at, 4, "6,25");
    }
    ConfigValues comma = exported;
    comma["PencilMarks"] = blob;
    const ToolSession from_comma = ImportPluginSettings(comma);
    EXPECT(from_comma.pencil_marks.size() == 1);
    EXPECT_NEAR(from_comma.pencil_marks[0].area.circle_radius_nm, 6.25, 1e-6);
}

void TestGestureRadiusAndQuickEntry() {
    EXPECT_NEAR(PencilClickRadiusPx(96.0, 1.0), 2.0 / 2.54 * 96.0, 1e-9);
    EXPECT_NEAR(PencilClickRadiusPx(0.0, 1.0), 2.0 / 2.54 * 96.0, 1e-9);
    EXPECT_NEAR(PencilClickRadiusPx(-5.0, 2.0), 2.0 / 2.54 * 192.0, 1e-6);
    EXPECT_NEAR(PencilClickRadiusPx(5000.0, 1.0), 2.0 / 2.54 * 96.0, 1e-6);
    EXPECT_NEAR(PencilClickRadiusPx(192.0, 1.0), 2.0 / 2.54 * 192.0, 1e-6);
    const double two_cm = PencilClickRadiusPx(96.0, 1.0);
    EXPECT(two_cm > 70.0);
    EXPECT(two_cm < 80.0);

    AreaGesture gesture;
    AreaUpdate idle = AdvanceAreaGesture(gesture, AreaEvent::PointerDown, {10, 10});
    EXPECT(!idle.consume);
    EXPECT(idle.gesture.phase == AreaPhase::Idle);

    AreaUpdate armed = AdvanceAreaGesture(gesture, AreaEvent::Toggle, {});
    EXPECT(armed.consume);
    EXPECT(armed.gesture.phase == AreaPhase::Armed);
    AreaUpdate down = AdvanceAreaGesture(armed.gesture, AreaEvent::PointerDown, {20, 30});
    EXPECT(down.consume);
    EXPECT(down.gesture.phase == AreaPhase::Down);
    AreaUpdate nudge = AdvanceAreaGesture(down.gesture, AreaEvent::PointerMove, {23, 32});
    EXPECT(!nudge.gesture.moved);
    EXPECT(!nudge.preview);
    AreaUpdate tap = AdvanceAreaGesture(nudge.gesture, AreaEvent::PointerUp, {24, 33});
    EXPECT(tap.commit_circle);
    EXPECT(!tap.commit_quad);
    EXPECT(tap.gesture.phase == AreaPhase::Idle);
    EXPECT_NEAR(tap.commit_point.x, 20.0, 1e-9);

    AreaUpdate drag = AdvanceAreaGesture(down.gesture, AreaEvent::PointerMove, {40, 50});
    EXPECT(drag.gesture.moved);
    EXPECT(drag.preview);
    EXPECT(drag.preview_rect.Width() > kAreaDragSlopPx);
    AreaUpdate box = AdvanceAreaGesture(drag.gesture, AreaEvent::PointerUp, {48, 60});
    EXPECT(box.commit_quad);
    EXPECT(!box.commit_circle);
    EXPECT_NEAR(box.commit_rect.xmin, 20.0, 1e-9);
    EXPECT_NEAR(box.commit_rect.xmax, 48.0, 1e-9);
    EXPECT_NEAR(box.commit_rect.ymin, 30.0, 1e-9);
    EXPECT_NEAR(box.commit_rect.ymax, 60.0, 1e-9);

    AreaUpdate cancel = AdvanceAreaGesture(armed.gesture, AreaEvent::Cancel, {});
    EXPECT(cancel.gesture.phase == AreaPhase::Idle);
    AreaUpdate toggle_off = AdvanceAreaGesture(down.gesture, AreaEvent::Toggle, {});
    EXPECT(toggle_off.gesture.phase == AreaPhase::Idle);
    EXPECT(toggle_off.consume);

    const QuickStep begin = BeginQuickErbl();
    EXPECT(begin.focus_range);
    EXPECT(begin.select_all);
    EXPECT(!begin.focus_bearing);
    const QuickStep from_enter = QuickErblKey(QuickField::Range, true, false);
    const QuickStep from_tab = QuickErblKey(QuickField::Range, false, true);
    EXPECT(from_enter.apply_range);
    EXPECT(from_enter.focus_bearing);
    EXPECT(from_enter.select_all);
    EXPECT(from_enter.consume_key);
    EXPECT(from_tab.apply_range);
    EXPECT(from_tab.focus_bearing);
    EXPECT(from_tab.consume_key);
    const QuickStep bearing = QuickErblKey(QuickField::Bearing, true, false);
    EXPECT(bearing.apply_bearing);
    EXPECT(bearing.consume_key);
    EXPECT(!bearing.focus_range);
    const QuickStep bearing_tab = QuickErblKey(QuickField::Bearing, false, true);
    EXPECT(!bearing_tab.consume_key);
    EXPECT(!bearing_tab.apply_bearing);
    const QuickStep other = QuickErblKey(QuickField::Range, false, false);
    EXPECT(!other.consume_key);
}

}  // namespace

int RunPencilTests() {
    TestPalette();
    TestCoupledGeometry();
    TestSeparatedGeometry();
    TestVrmAndEblOnly();
    TestDashedReciprocalAndLabels();
    TestCapturePersistenceAndHide();
    TestAreaClip();
    TestCircleClipHoverAndLegacy();
    TestGestureRadiusAndQuickEntry();
    std::cout << "navtools lapis: " << g_passed << " passaram, " << g_failed << " falharam\n";
    return g_failed;
}
