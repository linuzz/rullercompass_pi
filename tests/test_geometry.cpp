#include "display_scale.h"
#include "erbl_icon.h"
#include "label_texture.h"
#include "mode_button_layout.h"
#include "mode_buttons.h"
#include "nav_geometry.h"
#include "nav_session.h"
#include "panel_layout.h"
#include "touch_input.h"

#include <clocale>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <limits>
#include <locale>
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

void TestLabelTextureOrientation() {
    const LabelTexCoord top_left = LabelTextureCoord(LabelScreenCorner::TopLeft);
    const LabelTexCoord top_right = LabelTextureCoord(LabelScreenCorner::TopRight);
    const LabelTexCoord bottom_right = LabelTextureCoord(LabelScreenCorner::BottomRight);
    const LabelTexCoord bottom_left = LabelTextureCoord(LabelScreenCorner::BottomLeft);

    // glTexImage2D põe a linha 0 da memória (topo do wxImage) em t = 0.
    // O topo da caixinha tem de amostrar essa linha; a base, a última.
    auto memory_row = [](float t, int height) {
        return static_cast<int>(std::lround(static_cast<double>(t) * (height - 1)));
    };
    constexpr int height = 8;
    EXPECT(memory_row(top_left.t, height) == 0);
    EXPECT(memory_row(top_right.t, height) == 0);
    EXPECT(memory_row(bottom_left.t, height) == height - 1);
    EXPECT(memory_row(bottom_right.t, height) == height - 1);

    EXPECT(top_left.s == 0.f);
    EXPECT(bottom_left.s == 0.f);
    EXPECT(top_right.s == 1.f);
    EXPECT(bottom_right.s == 1.f);
    EXPECT(top_left.t < bottom_left.t);
    EXPECT(top_left.s < top_right.s);
}

void TestAngles() {
    EXPECT_NEAR(NormalizeBearing(0), 0, 1e-12);
    EXPECT_NEAR(NormalizeBearing(360), 0, 1e-12);
    EXPECT_NEAR(NormalizeBearing(720.5), 0.5, 1e-12);
    EXPECT_NEAR(NormalizeBearing(-10), 350, 1e-12);
    EXPECT_NEAR(NormalizeBearing(-360), 0, 1e-12);
    EXPECT_NEAR(NormalizeBearing(-370), 350, 1e-9);
    EXPECT_NEAR(NormalizeBearing(359.9), 359.9, 1e-12);
    EXPECT(NormalizeBearing(std::nan("")) == 0.0);
    EXPECT(NormalizeBearing(std::numeric_limits<double>::infinity()) == 0.0);

    EXPECT_NEAR(ReciprocalBearing(0), 180, 1e-12);
    EXPECT_NEAR(ReciprocalBearing(180), 0, 1e-12);
    EXPECT_NEAR(ReciprocalBearing(45), 225, 1e-12);
    EXPECT_NEAR(ReciprocalBearing(270), 90, 1e-12);
    EXPECT_NEAR(ReciprocalBearing(359), 179, 1e-12);
    EXPECT_NEAR(ReciprocalBearing(-10), 170, 1e-12);

    EXPECT_NEAR(NormalizeLongitude(0), 0, 1e-12);
    EXPECT_NEAR(NormalizeLongitude(190), -170, 1e-12);
    EXPECT_NEAR(NormalizeLongitude(-190), 170, 1e-12);
    EXPECT_NEAR(NormalizeLongitude(360), 0, 1e-12);
    EXPECT_NEAR(NormalizeLongitude(540), -180, 1e-9);
    EXPECT_NEAR(NormalizeLongitude(-180), -180, 1e-12);

    EXPECT(FormatBearingPair(45) == "045.0\u00B0 / 225.0\u00B0");
    EXPECT(FormatBearingPair(0) == "000.0\u00B0 / 180.0\u00B0");
    EXPECT(FormatBearingPair(180) == "180.0\u00B0 / 000.0\u00B0");
    EXPECT(FormatBearingPair(9) == "009.0\u00B0 / 189.0\u00B0");
    EXPECT(FormatBearingPair(359.96) == "000.0\u00B0 / 180.0\u00B0");
    EXPECT(FormatBearingPair(-10) == "350.0\u00B0 / 170.0\u00B0");
    EXPECT(FormatBearingPair(22.24) == "022.2\u00B0 / 202.2\u00B0");
    EXPECT(FormatBearingPair(22.25) == "022.3\u00B0 / 202.3\u00B0" || FormatBearingPair(22.25) == "022.2\u00B0 / 202.2\u00B0");

    EXPECT(FormatRadiusNm(2.5) == "2.5 NM");
    EXPECT(FormatRadiusNm(2.0) == "2 NM");
    EXPECT(FormatRadiusNm(10) == "10 NM");
    EXPECT(FormatRadiusNm(0.5) == "0.5 NM");
    EXPECT(FormatRadiusNm(2.25) == "2.25 NM");
    EXPECT(FormatRadiusNm(1.1) == "1.1 NM");
    EXPECT(FormatRadiusNm(0.01) == "0.01 NM");
    EXPECT(FormatRadiusNm(-3) == "3 NM");
}

void TestRhumbAndGeodesic() {
    const LatLon equator{0, 0};
    const LatLon north = RhumbDestination(equator, 0, 60);
    EXPECT_NEAR(north.lat, 1, 1e-9);
    EXPECT_NEAR(north.lon, 0, 1e-9);

    const LatLon east = RhumbDestination(equator, 90, 60);
    EXPECT_NEAR(east.lat, 0, 1e-9);
    EXPECT_NEAR(east.lon, 1, 1e-9);

    const LatLon south = RhumbDestination({-20, 10}, 180, 120);
    EXPECT_NEAR(south.lat, -22, 1e-9);
    EXPECT_NEAR(south.lon, 10, 1e-9);

    const LatLon east_60 = RhumbDestination({60, 10}, 90, 60);
    EXPECT_NEAR(east_60.lat, 60, 1e-9);
    EXPECT_NEAR(east_60.lon, 12, 1e-8);

    const LatLon west_date = RhumbDestination({0, 179.5}, 270, 60);
    EXPECT_NEAR(west_date.lat, 0, 1e-9);
    EXPECT_NEAR(west_date.lon, 178.5, 1e-8);
    const LatLon east_date = RhumbDestination({0, 179.5}, 90, 60);
    EXPECT_NEAR(east_date.lon, -179.5, 1e-8);

    const LatLon geo_north = GeodesicDestination(equator, 0, 123.4);
    EXPECT_NEAR(geo_north.lat, 123.4 / 60.0, 1e-9);
    EXPECT_NEAR(GeodesicDistanceNm(equator, geo_north), 123.4, 1e-6);

    const LatLon geo_east = GeodesicDestination(equator, 90, 60);
    EXPECT_NEAR(geo_east.lat, 0, 1e-9);
    EXPECT_NEAR(geo_east.lon, 1, 1e-9);
    EXPECT_NEAR(GeodesicDistanceNm(equator, geo_east), 60, 1e-6);

    const LatLon high{60, -40};
    const auto circle = GeodesicCircle(high, 25, 72);
    EXPECT(circle.size() == 72);
    for (const LatLon& point : circle) {
        EXPECT_NEAR(GeodesicDistanceNm(high, point), 25, 1e-6);
    }
    EXPECT(GeodesicCircle(high, 0, 32).empty());
    EXPECT(GeodesicCircle(high, -2, 32).empty());

    const LatLon pole_side = GeodesicDestination({89, 0}, 0, 120);
    EXPECT(pole_side.lat <= 90.0);
    EXPECT_NEAR(GeodesicDistanceNm({89, 0}, pole_side), 120, 1e-4);
}

void TestDatelineSplit() {
    const std::vector<LatLon> ring{{0, 179}, {0, 179.5}, {0, -179.5}, {0, -179}};
    const auto chains = SplitRingOnDateline(ring);
    EXPECT(chains.size() == 2);
    EXPECT(chains[0].size() == 2);
    EXPECT_NEAR(chains[0][0].lon, 179, 1e-12);
    EXPECT_NEAR(chains[0][1].lon, 179.5, 1e-12);
    EXPECT(chains[1].size() == 2);
    EXPECT_NEAR(chains[1][0].lon, -179.5, 1e-12);

    const auto local = GeodesicCircle({0, 0}, 10, 36);
    const auto one = SplitRingOnDateline(local);
    EXPECT(one.size() == 1);
    EXPECT(one[0].size() == local.size());

    const auto crossing = GeodesicCircle({0, 179.9}, 30, 180);
    const auto parts = SplitRingOnDateline(crossing);
    EXPECT(parts.size() >= 2);
}

void TestClippingAndHit() {
    RectD rect{0, 0, 100, 100};
    Vec2 a;
    Vec2 b;
    EXPECT(ClipInfiniteLine({50, 50}, {1, 0}, rect, a, b));
    EXPECT_NEAR(a.y, 50, 1e-9);
    EXPECT_NEAR(b.y, 50, 1e-9);
    EXPECT_NEAR(std::min(a.x, b.x), 0, 1e-9);
    EXPECT_NEAR(std::max(a.x, b.x), 100, 1e-9);

    EXPECT(ClipInfiniteLine({10, -20}, {0, 1}, rect, a, b));
    EXPECT_NEAR(a.x, 10, 1e-9);
    EXPECT_NEAR(b.x, 10, 1e-9);
    EXPECT_NEAR(std::min(a.y, b.y), 0, 1e-9);
    EXPECT_NEAR(std::max(a.y, b.y), 100, 1e-9);

    EXPECT(!ClipInfiniteLine({-5, 50}, {0, 1}, rect, a, b));
    EXPECT(!ClipInfiniteLine({10, 10}, {0, 0}, rect, a, b));

    EXPECT(ClipInfiniteLine({0, 0}, {1, 1}, rect, a, b));
    EXPECT_NEAR(std::min(a.x, b.x), 0, 1e-9);
    EXPECT_NEAR(std::max(a.x, b.x), 100, 1e-9);

    EXPECT_NEAR(DistancePointToSegment({50, 50}, {0, 50}, {100, 50}), 0, 1e-12);
    EXPECT_NEAR(DistancePointToSegment({50, 55}, {0, 50}, {100, 50}), 5, 1e-12);
    EXPECT_NEAR(DistancePointToSegment({-10, 50}, {0, 50}, {100, 50}), 10, 1e-12);
    EXPECT_NEAR(DistancePointToSegment({50, 50}, {20, 20}, {20, 20}), std::hypot(30, 30), 1e-9);

    const std::vector<Vec2> poly{{-10, 50}, {50, 50}, {150, 50}};
    const auto clipped = ClipPolyline(poly, rect, false);
    EXPECT(clipped.size() == 1);
    EXPECT_NEAR(clipped[0].points.front().x, 0, 1e-9);
    EXPECT_NEAR(clipped[0].points.back().x, 100, 1e-9);

    OverlayModel model;
    model.ruler_visible = true;
    model.ruler_a = {0, 40};
    model.ruler_b = {200, 40};
    model.compass_visible = true;
    model.compass_center_on_screen = true;
    model.compass_center = {100, 100};
    model.compass_parts.push_back(ScreenPolyline{{{100, 70}, {130, 100}, {100, 130}, {70, 100}, {100, 70}}});

    EXPECT(HitTestOverlay(model, {100, 100}) == DragTarget::CompassCenter);
    EXPECT(HitTestOverlay(model, {100, 40}) == DragTarget::Ruler);
    EXPECT(HitTestOverlay(model, {100, 70}) == DragTarget::CompassRing);
    EXPECT(HitTestOverlay(model, {10, 10}) == DragTarget::None);
    EXPECT(HitTestOverlay(model, {100, 47}) == DragTarget::Ruler);
    EXPECT(HitTestOverlay(model, {100, 49}) == DragTarget::None);

    model.ruler_b = {200, 100};
    model.ruler_a = {0, 100};
    EXPECT(HitTestOverlay(model, {100, 100}) == DragTarget::CompassCenter);

    const Vec2 label = RulerLabelPoint({0, 50}, {100, 50}, 14, rect);
    EXPECT_NEAR(label.x, 50, 1e-9);
    EXPECT(label.y == 64 || label.y == 36);
    EXPECT(rect.Contains(label));

    EXPECT_NEAR(MovedAnchorPixel({100, 100}, {110, 100}, {110, 130}).x, 100, 1e-12);
    EXPECT_NEAR(MovedAnchorPixel({100, 100}, {110, 100}, {110, 130}).y, 130, 1e-12);
    EXPECT_NEAR(PixelSpanToNm(1852, 1), 1, 1e-12);
    EXPECT_NEAR(PixelSpanToNm(3704, 2), 1, 1e-12);
    EXPECT(PixelSpanToNm(10, 0) == 0);
}

void TestScreenDirectionAndOverlay() {
    const Vec2 north = ScreenDirectionFromTrueBearing(0, 0);
    EXPECT_NEAR(north.x, 0, 1e-12);
    EXPECT_NEAR(north.y, -1, 1e-12);
    const Vec2 east = ScreenDirectionFromTrueBearing(90, 0);
    EXPECT_NEAR(east.x, 1, 1e-12);
    EXPECT_NEAR(east.y, 0, 1e-12);
    const Vec2 ne = ScreenDirectionFromTrueBearing(45, 0);
    EXPECT_NEAR(ne.x, std::sin(kPi / 4), 1e-12);
    EXPECT_NEAR(ne.y, -std::cos(kPi / 4), 1e-12);
    const Vec2 rotated = ScreenDirectionFromTrueBearing(0, kPi / 2);
    EXPECT_NEAR(rotated.x, 1, 1e-12);
    EXPECT_NEAR(rotated.y, 0, 1e-12);

    MercatorView view;
    view.center = {0, 0};
    view.width = 400;
    view.height = 300;
    view.view_scale_ppm = 1.0 / kMetersPerNauticalMile;
    view.rotation_rad = 0;

    ToolState tools;
    tools.ruler_enabled = true;
    tools.ruler_anchor = view.center;
    tools.ruler_bearing_deg = 90;
    OverlayModel east_ruler = BuildOverlay(tools, view.Frame(), [&](LatLon ll) { return view.Project(ll); });
    EXPECT(east_ruler.ruler_visible);
    EXPECT_NEAR(east_ruler.ruler_a.y, east_ruler.ruler_b.y, 1e-6);
    EXPECT_NEAR(east_ruler.ruler_a.y, view.height / 2.0, 1e-6);
    EXPECT(east_ruler.ruler_label == "090.0\u00B0 / 270.0\u00B0");

    tools.ruler_bearing_deg = 0;
    OverlayModel north_ruler = BuildOverlay(tools, view.Frame(), [&](LatLon ll) { return view.Project(ll); });
    EXPECT(north_ruler.ruler_visible);
    EXPECT_NEAR(north_ruler.ruler_a.x, north_ruler.ruler_b.x, 1e-6);
    EXPECT_NEAR(north_ruler.ruler_a.x, view.width / 2.0, 1e-6);

    view.rotation_rad = kPi / 2.0;
    OverlayModel rotated_north = BuildOverlay(tools, view.Frame(), [&](LatLon ll) { return view.Project(ll); });
    EXPECT(rotated_north.ruler_visible);
    EXPECT_NEAR(rotated_north.ruler_a.y, rotated_north.ruler_b.y, 1e-5);

    view.rotation_rad = 0;
    view.center = {10, 10};
    const LatLon p0 = view.center;
    const LatLon p1 = RhumbDestination(p0, 37, 30);
    const LatLon p2 = RhumbDestination(p0, 37, 80);
    const Vec2 a = view.Project(p0);
    const Vec2 b = view.Project(p1);
    const Vec2 c = view.Project(p2);
    const double cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    const double scale = std::hypot(b.x - a.x, b.y - a.y) * std::hypot(c.x - a.x, c.y - a.y);
    EXPECT(std::fabs(cross) <= 1e-6 * scale);

    const double bearings[] = {0, 30, 90, 135, 180, 270, 359};
    const double rotations[] = {0, 20, -15, 90};
    const double latitudes[] = {0, 20, 60};
    for (double lat : latitudes) {
        view.center = {lat, -10};
        for (double bearing : bearings) {
            for (double rot_deg : rotations) {
                view.rotation_rad = rot_deg * kPi / 180.0;
                const LatLon sample = RhumbDestination(view.center, bearing, 2.0);
                const Vec2 from = view.Project(view.center);
                const Vec2 to = view.Project(sample);
                const Vec2 delta = to - from;
                const double length = std::hypot(delta.x, delta.y);
                EXPECT(length > 1.0);
                const Vec2 dir = delta * (1.0 / length);
                const Vec2 expect = ScreenDirectionFromTrueBearing(bearing, view.rotation_rad);
                const double dot = dir.x * expect.x + dir.y * expect.y;
                EXPECT(dot > 0.999);
            }
        }
    }

    view.center = {0, 0};
    view.rotation_rad = 0;
    view.width = 400;
    view.height = 400;
    tools.ruler_enabled = false;
    tools.compass_enabled = true;
    tools.compass_center = {0, 0};
    tools.compass_radius_nm = 30;
    OverlayModel compass = BuildOverlay(tools, view.Frame(), [&](LatLon ll) { return view.Project(ll); }, 72);
    EXPECT(compass.compass_visible);
    EXPECT(compass.compass_center_on_screen);
    EXPECT(compass.compass_label == "30 NM");
    EXPECT(HitTestOverlay(compass, compass.compass_center) == DragTarget::CompassCenter);
    const LatLon north_ll = GeodesicDestination(tools.compass_center, 0, tools.compass_radius_nm);
    const Vec2 north_px = view.Project(north_ll);
    EXPECT(north_px.y < compass.compass_center.y);
    EXPECT(HitTestOverlay(compass, north_px) == DragTarget::CompassRing);
    EXPECT(HitTestOverlay(compass, {5, 5}) == DragTarget::None);

    const Vec2 anchor_px = view.Project(tools.compass_center);
    const Vec2 grab = anchor_px + Vec2{10, 0};
    const Vec2 mouse = grab + Vec2{0, 5};
    const LatLon moved = DragGeographicAnchor(
        tools.compass_center, grab, mouse, [&](LatLon ll) { return view.Project(ll); },
        [&](Vec2 px) { return view.Unproject(px); });
    const Vec2 moved_px = view.Project(moved);
    EXPECT_NEAR(moved_px.x, anchor_px.x, 0.05);
    EXPECT_NEAR(moved_px.y, anchor_px.y + 5, 0.05);

    tools.ruler_enabled = true;
    tools.ruler_anchor = tools.compass_center;
    tools.ruler_bearing_deg = 45;
    const LatLon dragged_anchor = DragGeographicAnchor(
        tools.ruler_anchor, anchor_px, anchor_px + Vec2{12, -4}, [&](LatLon ll) { return view.Project(ll); },
        [&](Vec2 px) { return view.Unproject(px); });
    tools.ruler_anchor = dragged_anchor;
    OverlayModel after_drag = BuildOverlay(tools, view.Frame(), [&](LatLon ll) { return view.Project(ll); });
    EXPECT(after_drag.ruler_visible);
    const Vec2 along = after_drag.ruler_b - after_drag.ruler_a;
    const double along_len = std::hypot(along.x, along.y);
    const Vec2 along_dir = along * (1.0 / along_len);
    const Vec2 want = ScreenDirectionFromTrueBearing(45, 0);
    const double alignment = std::fabs(along_dir.x * want.x + along_dir.y * want.y);
    EXPECT(alignment > 0.999);

    view.view_scale_ppm = 0;
    tools.compass_enabled = false;
    tools.ruler_anchor = {0, 0};
    OverlayModel fallback = BuildOverlay(tools, view.Frame(), [&](LatLon ll) { return view.Project(ll); });
    EXPECT(fallback.ruler_visible);

    const auto wide = GeodesicCircle({0, 179.8}, 40, 90);
    EXPECT(SplitRingOnDateline(wide).size() >= 2);
    tools.ruler_enabled = false;
    tools.compass_enabled = true;
    tools.compass_center = {0, 179.8};
    tools.compass_radius_nm = 40;
    view.view_scale_ppm = 1.0 / kMetersPerNauticalMile;
    view.center = {0, 179.8};
    view.width = 500;
    view.height = 400;
    OverlayModel wrapped = BuildOverlay(tools, view.Frame(), [&](LatLon ll) { return view.Project(ll); }, 90);
    EXPECT(wrapped.compass_visible);
    for (const ScreenPolyline& part : wrapped.compass_parts) {
        EXPECT(part.points.size() >= 2);
        for (const Vec2& point : part.points) {
            EXPECT(point.x >= -1e-6 && point.x <= view.width + 1e-6);
            EXPECT(point.y >= -1e-6 && point.y <= view.height + 1e-6);
        }
    }
}

bool NearLatLon(LatLon a, LatLon b, double eps = 1e-9) {
    return std::fabs(a.lat - b.lat) <= eps && std::fabs(NormalizeLongitude(a.lon - b.lon)) <= eps;
}

bool LabelInside(Vec2 origin, LabelExtent extent, double width, double height) {
    return origin.x >= 4.0 && origin.y >= 4.0 && origin.x + extent.width <= width - 4.0 &&
           origin.y + extent.height <= height - 4.0;
}

ToolState SessionOverlayState(const ToolSession& tools) {
    ToolState state;
    state.ruler_enabled = tools.ruler_enabled && tools.ruler_placed;
    state.ruler_anchor = tools.ruler_anchor;
    state.ruler_bearing_deg = tools.ruler_bearing_deg;
    state.compass_enabled = tools.compass_enabled && tools.compass_placed;
    state.compass_center = tools.compass_center;
    state.compass_radius_nm = tools.compass_radius_nm;
    return state;
}

void TestKeepTogether() {
    ToolSession apart;
    apart.ruler_placed = true;
    apart.ruler_anchor = {12.0, -40.0};
    apart.ruler_bearing_deg = 233.0;
    apart.compass_placed = true;
    apart.compass_center = {-3.0, 10.0};
    apart.compass_radius_nm = 0.23;
    SetKeepTogether(apart, true);
    EXPECT(apart.keep_together);
    EXPECT(apart.ruler_placed);
    EXPECT(apart.compass_placed);
    EXPECT(NearLatLon(apart.ruler_anchor, apart.compass_center));
    EXPECT_NEAR(apart.ruler_anchor.lat, -3.0, 1e-12);
    EXPECT_NEAR(apart.ruler_anchor.lon, 10.0, 1e-12);
    EXPECT_NEAR(apart.ruler_bearing_deg, 233.0, 1e-12);
    EXPECT_NEAR(apart.compass_radius_nm, 0.23, 1e-12);

    ToolSession only_ruler;
    only_ruler.ruler_placed = true;
    only_ruler.ruler_anchor = {9.0, 9.0};
    only_ruler.ruler_bearing_deg = 10.0;
    only_ruler.compass_radius_nm = 2.0;
    SetKeepTogether(only_ruler, true);
    EXPECT(only_ruler.compass_placed);
    EXPECT(NearLatLon(only_ruler.compass_center, only_ruler.ruler_anchor));
    EXPECT_NEAR(only_ruler.ruler_bearing_deg, 10.0, 1e-12);
    EXPECT_NEAR(only_ruler.compass_radius_nm, 2.0, 1e-12);

    ToolSession only_compass;
    only_compass.compass_placed = true;
    only_compass.compass_center = {4.0, -7.0};
    only_compass.ruler_bearing_deg = 45.0;
    SetKeepTogether(only_compass, true);
    EXPECT(only_compass.ruler_placed);
    EXPECT(NearLatLon(only_compass.ruler_anchor, only_compass.compass_center));
    EXPECT_NEAR(only_compass.ruler_bearing_deg, 45.0, 1e-12);

    ToolSession neither;
    neither.ruler_bearing_deg = 90.0;
    neither.compass_radius_nm = 1.5;
    SetKeepTogether(neither, true);
    EXPECT(neither.keep_together);
    EXPECT(!neither.ruler_placed);
    EXPECT(!neither.compass_placed);
    EXPECT_NEAR(neither.ruler_bearing_deg, 90.0, 1e-12);
    EXPECT_NEAR(neither.compass_radius_nm, 1.5, 1e-12);

    const LatLon dragged_ruler{1.25, 2.5};
    DragCoupledAnchor(apart, DragTarget::Ruler, dragged_ruler);
    EXPECT(NearLatLon(apart.ruler_anchor, dragged_ruler));
    EXPECT(NearLatLon(apart.compass_center, dragged_ruler));
    EXPECT_NEAR(apart.compass_radius_nm, 0.23, 1e-12);
    EXPECT_NEAR(apart.ruler_bearing_deg, 233.0, 1e-12);

    const LatLon dragged_center{-8.0, 33.0};
    DragCoupledAnchor(apart, DragTarget::CompassCenter, dragged_center);
    EXPECT(NearLatLon(apart.compass_center, dragged_center));
    EXPECT(NearLatLon(apart.ruler_anchor, dragged_center));
    EXPECT_NEAR(apart.ruler_bearing_deg, 233.0, 1e-12);
    EXPECT_NEAR(apart.compass_radius_nm, 0.23, 1e-12);

    const LatLon held = apart.compass_center;
    const double resized = RadiusAfterRingDrag(apart.compass_radius_nm, 0.23, 1.25);
    EXPECT_NEAR(resized, 1.25, 1e-12);
    SetCompassRadius(apart, resized);
    EXPECT_NEAR(apart.compass_radius_nm, 1.25, 1e-12);
    EXPECT(NearLatLon(apart.compass_center, held));
    EXPECT(NearLatLon(apart.ruler_anchor, held));
    EXPECT_NEAR(apart.ruler_bearing_deg, 233.0, 1e-12);
    DragCoupledAnchor(apart, DragTarget::CompassRing, {50.0, 50.0});
    EXPECT(NearLatLon(apart.compass_center, held));
    EXPECT(NearLatLon(apart.ruler_anchor, held));
    EXPECT_NEAR(apart.compass_radius_nm, 1.25, 1e-12);

    EXPECT_NEAR(RadiusAfterRingDrag(2.0, 2.4, 3.4), 3.0, 1e-12);
    EXPECT_NEAR(RadiusAfterRingDrag(1.0, 5.0, 0.0), 0.01, 1e-12);
    EXPECT_NEAR(RadiusAfterRingDrag(9990.0, 0.0, 100.0), 9999.0, 1e-9);
    EXPECT_NEAR(RadiusAfterRingDrag(2.0, 2.0, std::nan("")), 2.0, 1e-12);

    CenterCoupledTool(apart, DragTarget::Ruler, {41.0, -71.0});
    EXPECT(apart.ruler_enabled);
    EXPECT(apart.compass_enabled);
    EXPECT(apart.ruler_placed);
    EXPECT(apart.compass_placed);
    EXPECT(NearLatLon(apart.ruler_anchor, {41.0, -71.0}));
    EXPECT(NearLatLon(apart.compass_center, {41.0, -71.0}));
    EXPECT_NEAR(apart.ruler_bearing_deg, 233.0, 1e-12);
    EXPECT_NEAR(apart.compass_radius_nm, 1.25, 1e-12);

    CenterCoupledTool(apart, DragTarget::CompassCenter, {-15.0, 8.0});
    EXPECT(NearLatLon(apart.ruler_anchor, {-15.0, 8.0}));
    EXPECT(NearLatLon(apart.compass_center, {-15.0, 8.0}));
    EXPECT_NEAR(apart.ruler_bearing_deg, 233.0, 1e-12);

    ToolSession fresh;
    fresh.keep_together = true;
    fresh.ruler_bearing_deg = 180.0;
    fresh.compass_radius_nm = 0.5;
    CenterCoupledTool(fresh, DragTarget::CompassCenter, {1.0, 2.0});
    EXPECT(fresh.ruler_enabled);
    EXPECT(fresh.compass_enabled);
    EXPECT(fresh.ruler_placed);
    EXPECT(fresh.compass_placed);
    EXPECT(NearLatLon(fresh.ruler_anchor, {1.0, 2.0}));
    EXPECT(NearLatLon(fresh.compass_center, {1.0, 2.0}));

    SetKeepTogether(apart, false);
    EXPECT(!apart.keep_together);
    EXPECT(NearLatLon(apart.ruler_anchor, apart.compass_center));
    DragCoupledAnchor(apart, DragTarget::Ruler, {0.0, 0.0});
    EXPECT(NearLatLon(apart.ruler_anchor, {0.0, 0.0}));
    EXPECT(NearLatLon(apart.compass_center, {-15.0, 8.0}));
    EXPECT_NEAR(apart.compass_radius_nm, 1.25, 1e-12);
    DragCoupledAnchor(apart, DragTarget::CompassCenter, {5.0, 5.0});
    EXPECT(NearLatLon(apart.compass_center, {5.0, 5.0}));
    EXPECT(NearLatLon(apart.ruler_anchor, {0.0, 0.0}));
    EXPECT_NEAR(apart.ruler_bearing_deg, 233.0, 1e-12);

    ToolSession split;
    split.compass_placed = true;
    split.compass_center = {8.0, 8.0};
    CenterCoupledTool(split, DragTarget::Ruler, {3.0, 3.0});
    EXPECT(split.ruler_enabled);
    EXPECT(!split.compass_enabled);
    EXPECT(NearLatLon(split.ruler_anchor, {3.0, 3.0}));
    EXPECT(NearLatLon(split.compass_center, {8.0, 8.0}));
    CenterCoupledTool(split, DragTarget::CompassCenter, {4.0, 4.0});
    EXPECT(split.compass_enabled);
    EXPECT(NearLatLon(split.ruler_anchor, {3.0, 3.0}));
    EXPECT(NearLatLon(split.compass_center, {4.0, 4.0}));

    ToolSession follow;
    follow.keep_together = true;
    follow.compass_placed = true;
    follow.compass_center = {4.0, 5.0};
    follow.ruler_enabled = true;
    PlaceIfNeeded(follow, {9.0, 9.0});
    EXPECT(NearLatLon(follow.ruler_anchor, {4.0, 5.0}));
    EXPECT(NearLatLon(follow.compass_center, {4.0, 5.0}));

    ToolSession born;
    born.keep_together = true;
    born.ruler_enabled = true;
    PlaceIfNeeded(born, {11.0, 12.0});
    EXPECT(born.ruler_placed);
    EXPECT(born.compass_placed);
    EXPECT(NearLatLon(born.ruler_anchor, {11.0, 12.0}));
    EXPECT(NearLatLon(born.compass_center, {11.0, 12.0}));

    ToolSession solo;
    solo.ruler_enabled = true;
    PlaceIfNeeded(solo, {11.0, 12.0});
    EXPECT(solo.ruler_placed);
    EXPECT(!solo.compass_placed);
    EXPECT(NearLatLon(solo.ruler_anchor, {11.0, 12.0}));

    MercatorView view;
    view.center = {0.0, 0.0};
    view.width = 800;
    view.height = 600;
    view.view_scale_ppm = 1.0 / kMetersPerNauticalMile;
    view.rotation_rad = 0.0;
    auto project = [&](LatLon ll) { return view.Project(ll); };
    auto unproject = [&](Vec2 px) { return view.Unproject(px); };

    ToolSession linked;
    linked.ruler_enabled = true;
    linked.compass_enabled = true;
    linked.ruler_placed = true;
    linked.compass_placed = true;
    linked.ruler_anchor = view.Unproject({420.0, 280.0});
    linked.compass_center = view.Unproject({360.0, 340.0});
    linked.ruler_bearing_deg = 233.0;
    linked.compass_radius_nm = 0.23;
    SetKeepTogether(linked, true);
    EXPECT(NearLatLon(linked.ruler_anchor, linked.compass_center));

    const Vec2 anchor_px = project(linked.ruler_anchor);
    const LatLon moved = DragGeographicAnchor(linked.ruler_anchor, anchor_px, anchor_px + Vec2{40.0, -25.0}, project, unproject);
    DragCoupledAnchor(linked, DragTarget::Ruler, moved);
    EXPECT(NearLatLon(linked.ruler_anchor, linked.compass_center));
    EXPECT(NearLatLon(linked.ruler_anchor, moved));
    EXPECT_NEAR(linked.compass_radius_nm, 0.23, 1e-12);
    EXPECT_NEAR(linked.ruler_bearing_deg, 233.0, 1e-12);

    OverlayModel after_ruler = BuildOverlay(SessionOverlayState(linked), view.Frame(), project);
    EXPECT(after_ruler.ruler_visible);
    EXPECT(after_ruler.compass_visible);
    EXPECT(DistancePointToSegment(after_ruler.compass_center, after_ruler.ruler_a, after_ruler.ruler_b) < 1.0);
    EXPECT(after_ruler.ruler_label == "233.0\u00B0 / 053.0\u00B0");
    EXPECT(after_ruler.compass_label == "0.23 NM");
    EXPECT(!LabelBoxesOverlap(after_ruler.ruler_label_px, EstimateLabelExtent(after_ruler.ruler_label),
                              after_ruler.compass_label_px, EstimateLabelExtent(after_ruler.compass_label), 6.0));

    const Vec2 center_px = project(linked.compass_center);
    const LatLon moved_center =
        DragGeographicAnchor(linked.compass_center, center_px, center_px + Vec2{-30.0, 18.0}, project, unproject);
    DragCoupledAnchor(linked, DragTarget::CompassCenter, moved_center);
    EXPECT(NearLatLon(linked.ruler_anchor, linked.compass_center));
    EXPECT_NEAR(linked.ruler_bearing_deg, 233.0, 1e-12);
    EXPECT_NEAR(linked.compass_radius_nm, 0.23, 1e-12);
    OverlayModel after_center = BuildOverlay(SessionOverlayState(linked), view.Frame(), project);
    EXPECT(DistancePointToSegment(after_center.compass_center, after_center.ruler_a, after_center.ruler_b) < 1.0);

    const LatLon radius_anchor = linked.compass_center;
    SetCompassRadius(linked, RadiusAfterRingDrag(linked.compass_radius_nm, 0.23, 0.8));
    EXPECT_NEAR(linked.compass_radius_nm, 0.8, 1e-12);
    EXPECT(NearLatLon(linked.compass_center, radius_anchor));
    EXPECT(NearLatLon(linked.ruler_anchor, radius_anchor));
    OverlayModel after_radius = BuildOverlay(SessionOverlayState(linked), view.Frame(), project);
    EXPECT(after_radius.compass_label == "0.8 NM");
    EXPECT(DistancePointToSegment(after_radius.compass_center, after_radius.ruler_a, after_radius.ruler_b) < 1.0);

    CenterCoupledTool(linked, DragTarget::Ruler, view.center);
    EXPECT(NearLatLon(linked.ruler_anchor, view.center));
    EXPECT(NearLatLon(linked.compass_center, view.center));
    OverlayModel centered = BuildOverlay(SessionOverlayState(linked), view.Frame(), project);
    EXPECT(centered.ruler_label == "233.0\u00B0 / 053.0\u00B0");
    EXPECT(centered.compass_label == "0.8 NM");
    EXPECT(DistancePointToSegment(centered.compass_center, centered.ruler_a, centered.ruler_b) < 1.0);
    const LabelExtent bearing_box = EstimateLabelExtent(centered.ruler_label);
    const LabelExtent radius_box = EstimateLabelExtent(centered.compass_label);
    EXPECT(!LabelBoxesOverlap(centered.ruler_label_px, bearing_box, centered.compass_label_px, radius_box, 6.0));
    EXPECT(LabelInside(centered.ruler_label_px, bearing_box, view.width, view.height));
    EXPECT(LabelInside(centered.compass_label_px, radius_box, view.width, view.height));
    EXPECT_NEAR(centered.compass_label_px.x, centered.compass_center.x + 12.0, 1e-6);
    EXPECT_NEAR(centered.compass_label_px.y, centered.compass_center.y + 10.0, 1e-6);

    SetKeepTogether(linked, false);
    const LatLon compass_left = linked.compass_center;
    const Vec2 left_px = project(linked.ruler_anchor);
    const LatLon ruler_only = DragGeographicAnchor(linked.ruler_anchor, left_px, left_px + Vec2{40.0, 0.0}, project, unproject);
    DragCoupledAnchor(linked, DragTarget::Ruler, ruler_only);
    EXPECT(NearLatLon(linked.compass_center, compass_left));
    EXPECT(!NearLatLon(linked.ruler_anchor, linked.compass_center));
    OverlayModel independent = BuildOverlay(SessionOverlayState(linked), view.Frame(), project);
    EXPECT(DistancePointToSegment(independent.compass_center, independent.ruler_a, independent.ruler_b) > 8.0);
}

void TestCoupledLabels() {
    MercatorView view;
    view.center = {0.0, 0.0};
    view.width = 800;
    view.height = 600;
    view.view_scale_ppm = 1.0 / kMetersPerNauticalMile;
    view.rotation_rad = 0.0;
    const double bearings[] = {0.0, 45.0, 90.0, 180.0, 233.0, 270.0, 315.0};
    for (double bearing : bearings) {
        ToolState tools;
        tools.ruler_enabled = true;
        tools.ruler_anchor = view.center;
        tools.ruler_bearing_deg = bearing;
        tools.compass_enabled = true;
        tools.compass_center = view.center;
        tools.compass_radius_nm = 0.23;
        OverlayModel model = BuildOverlay(tools, view.Frame(), [&](LatLon ll) { return view.Project(ll); });
        EXPECT(model.ruler_visible);
        EXPECT(model.compass_visible);
        EXPECT(model.ruler_label == FormatBearingPair(bearing));
        EXPECT(model.compass_label == "0.23 NM");
        EXPECT(DistancePointToSegment(model.compass_center, model.ruler_a, model.ruler_b) < 1.0);
        const LabelExtent bearing_box = EstimateLabelExtent(model.ruler_label);
        const LabelExtent radius_box = EstimateLabelExtent(model.compass_label);
        EXPECT(!LabelBoxesOverlap(model.ruler_label_px, bearing_box, model.compass_label_px, radius_box, 6.0));
        EXPECT(LabelInside(model.ruler_label_px, bearing_box, view.width, view.height));
        EXPECT(LabelInside(model.compass_label_px, radius_box, view.width, view.height));
        if (bearing == 233.0) {
            EXPECT(model.ruler_label == "233.0\u00B0 / 053.0\u00B0");
            EXPECT_NEAR(model.compass_label_px.x, model.compass_center.x + 12.0, 1e-6);
            EXPECT_NEAR(model.compass_label_px.y, model.compass_center.y + 10.0, 1e-6);
        }
    }

    view.view_scale_ppm = 40.0 / kMetersPerNauticalMile;
    ToolState separated;
    separated.ruler_enabled = true;
    separated.ruler_anchor = view.center;
    separated.ruler_bearing_deg = 90.0;
    separated.compass_enabled = true;
    separated.compass_center = RhumbDestination(view.center, 180.0, 1.5);
    separated.compass_radius_nm = 0.2;
    OverlayModel clear = BuildOverlay(separated, view.Frame(), [&](LatLon ll) { return view.Project(ll); });
    EXPECT(clear.ruler_visible);
    EXPECT(clear.compass_visible);
    const Vec2 expected = RulerLabelPoint(clear.ruler_a, clear.ruler_b, 14.0, view.Frame().bounds);
    EXPECT_NEAR(clear.ruler_label_px.x, expected.x, 1e-6);
    EXPECT_NEAR(clear.ruler_label_px.y, expected.y, 1e-6);
    EXPECT_NEAR(clear.compass_label_px.x, clear.compass_center.x + 12.0, 1e-6);
    EXPECT_NEAR(clear.compass_label_px.y, clear.compass_center.y + 10.0, 1e-6);
}

void TestCoupledPersistence() {
    ToolSession stored;
    stored.ruler_enabled = true;
    stored.ruler_bearing_deg = 233.0;
    stored.ruler_anchor = {-15.0, 8.0};
    stored.ruler_placed = true;
    stored.compass_enabled = true;
    stored.compass_radius_nm = 0.23;
    stored.compass_center = {-15.0, 8.0};
    stored.compass_placed = true;
    stored.panel_x = 40;
    stored.panel_y = 50;
    stored.panel_open = true;
    stored.keep_together = true;

    const ConfigValues exported = ExportPluginSettings(stored);
    for (const char* key : kPluginConfigKeys) {
        EXPECT(exported.count(key) == 1);
    }
    EXPECT(exported.at("KeepTogether") == "1");
    EXPECT(exported.at("RulerEnabled") == "1");
    EXPECT(exported.at("RulerPlaced") == "1");
    EXPECT(exported.at("CompassPlaced") == "1");
    EXPECT(exported.at("PanelOpen") == "1");
    EXPECT(exported.at("PanelX") == "40");
    EXPECT(exported.at("PanelY") == "50");

    const ToolSession loaded = ImportPluginSettings(exported);
    EXPECT(loaded.keep_together);
    EXPECT(loaded.ruler_enabled);
    EXPECT(loaded.compass_enabled);
    EXPECT(loaded.ruler_placed);
    EXPECT(loaded.compass_placed);
    EXPECT(loaded.panel_open);
    EXPECT(loaded.panel_x == 40);
    EXPECT(loaded.panel_y == 50);
    EXPECT_NEAR(loaded.ruler_bearing_deg, 233.0, 1e-9);
    EXPECT_NEAR(loaded.compass_radius_nm, 0.23, 1e-9);
    EXPECT_NEAR(loaded.ruler_anchor.lat, -15.0, 1e-9);
    EXPECT_NEAR(loaded.ruler_anchor.lon, 8.0, 1e-9);
    EXPECT_NEAR(loaded.compass_center.lat, -15.0, 1e-9);
    EXPECT_NEAR(loaded.compass_center.lon, 8.0, 1e-9);

    ConfigValues missing = exported;
    missing.erase("KeepTogether");
    const ToolSession legacy = ImportPluginSettings(missing);
    EXPECT(!legacy.keep_together);
    EXPECT_NEAR(legacy.ruler_bearing_deg, 233.0, 1e-9);
    EXPECT_NEAR(legacy.compass_radius_nm, 0.23, 1e-9);

    ToolSession independent = ImportPluginSettings(missing);
    EXPECT(!independent.keep_together);
    DragCoupledAnchor(independent, DragTarget::Ruler, {9.0, 9.0});
    EXPECT(NearLatLon(independent.ruler_anchor, {9.0, 9.0}));
    EXPECT(NearLatLon(independent.compass_center, {-15.0, 8.0}));

    ConfigValues off = exported;
    off["KeepTogether"] = "0";
    EXPECT(!ImportPluginSettings(off).keep_together);
    off["KeepTogether"] = "talvez";
    EXPECT(!ImportPluginSettings(off).keep_together);

    ConfigValues comma;
    comma["RulerBearing"] = "233,0";
    comma["CompassRadiusNm"] = "0,23";
    comma["RulerLat"] = "-15,5";
    comma["RulerLon"] = "8,25";
    comma["RulerPlaced"] = "1";
    comma["CompassLat"] = "-15,5";
    comma["CompassLon"] = "8,25";
    comma["CompassPlaced"] = "1";
    comma["KeepTogether"] = "1";
    const ToolSession decimal = ImportPluginSettings(comma);
    EXPECT(decimal.keep_together);
    EXPECT(decimal.ruler_placed);
    EXPECT(decimal.compass_placed);
    EXPECT_NEAR(decimal.ruler_bearing_deg, 233.0, 1e-9);
    EXPECT_NEAR(decimal.compass_radius_nm, 0.23, 1e-9);
    EXPECT_NEAR(decimal.ruler_anchor.lat, -15.5, 1e-9);
    EXPECT_NEAR(decimal.compass_center.lon, 8.25, 1e-9);

    const ToolSession empty = ImportPluginSettings({});
    EXPECT(!empty.keep_together);
    EXPECT(!empty.ruler_enabled);
    EXPECT(!empty.ruler_placed);
    EXPECT(!empty.compass_placed);
    EXPECT_NEAR(empty.compass_radius_nm, 2.0, 1e-12);
    EXPECT(empty.panel_x == -1);
    EXPECT(empty.panel_y == -1);

    ToolSession round = decimal;
    round.keep_together = true;
    const ToolSession again = ImportPluginSettings(ExportPluginSettings(round));
    EXPECT(again.keep_together);
    EXPECT(NearLatLon(again.ruler_anchor, round.ruler_anchor));
    EXPECT(NearLatLon(again.compass_center, round.compass_center));
    EXPECT_NEAR(again.ruler_bearing_deg, round.ruler_bearing_deg, 1e-9);
    EXPECT_NEAR(again.compass_radius_nm, round.compass_radius_nm, 1e-9);
    EXPECT(!again.snap_enabled);
    EXPECT(exported.count("ChartLock") == 0);
    EXPECT(exported.count("TravarNaCarta") == 0);
}

double Dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }

double MinRingGapPx(const MercatorView& view, LatLon center, double radius_nm, Vec2 line_origin, Vec2 normal) {
    double best = 1e300;
    for (LatLon point : GeodesicCircle(center, radius_nm, 180)) {
        const double offset = Dot(view.Project(point) - line_origin, normal);
        best = std::min(best, std::abs(offset));
    }
    return best;
}

void TestSnap() {
    const OffsetSnap at_threshold = ChooseSnapOffset(16.0, -80.0, 80.0, kSnapThresholdPx);
    EXPECT(at_threshold.snapped);
    EXPECT(at_threshold.target == SnapTarget::Center);
    const OffsetSnap outside = ChooseSnapOffset(16.1, -80.0, 80.0, kSnapThresholdPx);
    EXPECT(!outside.snapped);
    EXPECT_NEAR(outside.offset, 16.1, 1e-12);

    const OffsetSnap nearer_center = ChooseSnapOffset(5.0, -20.0, 20.0, kSnapThresholdPx);
    EXPECT(nearer_center.snapped);
    EXPECT(nearer_center.target == SnapTarget::Center);
    const OffsetSnap nearer_tangent = ChooseSnapOffset(14.0, -20.0, 20.0, kSnapThresholdPx);
    EXPECT(nearer_tangent.snapped);
    EXPECT(nearer_tangent.target == SnapTarget::MaxSide);
    EXPECT_NEAR(nearer_tangent.offset, 20.0, 1e-12);
    const OffsetSnap other_tangent = ChooseSnapOffset(-14.0, -20.0, 20.0, kSnapThresholdPx);
    EXPECT(other_tangent.target == SnapTarget::MinSide);

    std::vector<Vec2> ring;
    for (int i = 0; i < 36; ++i) {
        const double angle = (2.0 * kPi * i) / 36.0;
        ring.push_back({std::cos(angle) * 40.0, std::sin(angle) * 40.0});
    }
    ring.push_back({5000.0, -4000.0});
    const NormalSpan filtered = CircleSupportAlongNormal({0.0, 0.0}, ring, {0.0, 1.0});
    EXPECT(filtered.valid);
    EXPECT(filtered.max_offset < 50.0);
    EXPECT(filtered.min_offset > -50.0);

    MercatorView view;
    view.center = {0.0, 0.0};
    view.width = 900;
    view.height = 700;
    view.view_scale_ppm = 1.0;
    view.rotation_rad = 0.0;
    auto project = [&](LatLon ll) { return view.Project(ll); };
    auto unproject = [&](Vec2 px) { return view.Unproject(px); };

    const LatLon compass = view.center;
    const double radius_nm = 80.0 / kMetersPerNauticalMile;
    const Vec2 center_px = project(compass);
    const Vec2 direction = BearingScreenDirection(compass, 90.0, 0.0, project);
    const Vec2 normal = UnitLeftNormal(direction);
    const auto ring_px = [&] {
        std::vector<Vec2> pixels;
        for (LatLon point : GeodesicCircle(compass, radius_nm, 180)) {
            pixels.push_back(project(point));
        }
        return pixels;
    }();
    const NormalSpan span = CircleSupportAlongNormal(center_px, ring_px, normal);
    EXPECT(span.valid);
    EXPECT(span.max_offset > 70.0);
    EXPECT(span.min_offset < -70.0);

    auto ruler_offset = [&](LatLon anchor) { return Dot(project(anchor) - center_px, normal); };
    const LatLon toward_center = unproject(center_px + normal * 10.0);
    const LatLon snapped_center = SnapRulerToCompass(toward_center, 90.0, compass, radius_nm, project, unproject, 0.0);
    EXPECT(std::abs(ruler_offset(snapped_center)) < 0.75);
    EXPECT(std::abs(Dot(project(snapped_center) - project(toward_center), direction)) < 0.75);

    const LatLon toward_max = unproject(center_px + normal * (span.max_offset - 10.0));
    const LatLon snapped_max = SnapRulerToCompass(toward_max, 90.0, compass, radius_nm, project, unproject, 0.0);
    EXPECT(std::abs(ruler_offset(snapped_max) - span.max_offset) < 1.0);
    EXPECT(MinRingGapPx(view, compass, radius_nm, project(snapped_max), normal) < 1.25);

    const LatLon toward_min = unproject(center_px + normal * (span.min_offset + 10.0));
    const LatLon snapped_min = SnapRulerToCompass(toward_min, 90.0, compass, radius_nm, project, unproject, 0.0);
    EXPECT(std::abs(ruler_offset(snapped_min) - span.min_offset) < 1.0);
    EXPECT(MinRingGapPx(view, compass, radius_nm, project(snapped_min), normal) < 1.25);

    const LatLon too_far = unproject(center_px + normal * (span.max_offset + 30.0));
    const LatLon stayed = SnapRulerToCompass(too_far, 90.0, compass, radius_nm, project, unproject, 0.0);
    EXPECT(stayed.lat == too_far.lat);
    EXPECT(stayed.lon == too_far.lon);

    const double small_nm = 20.0 / kMetersPerNauticalMile;
    const NormalSpan small_span = CircleSupportAlongNormal(
        center_px,
        [&] {
            std::vector<Vec2> pixels;
            for (LatLon point : GeodesicCircle(compass, small_nm, 180)) {
                pixels.push_back(project(point));
            }
            return pixels;
        }(),
        normal);
    EXPECT(small_span.max_offset > 16.0);
    EXPECT(small_span.max_offset < 28.0);
    const LatLon prefer_center = SnapRulerToCompass(unproject(center_px + normal * 5.0), 90.0, compass, small_nm, project, unproject, 0.0);
    EXPECT(std::abs(ruler_offset(prefer_center)) < 0.75);
    const LatLon prefer_tangent =
        SnapRulerToCompass(unproject(center_px + normal * 14.0), 90.0, compass, small_nm, project, unproject, 0.0);
    EXPECT(std::abs(ruler_offset(prefer_tangent) - small_span.max_offset) < 1.0);
    EXPECT(MinRingGapPx(view, compass, small_nm, project(prefer_tangent), normal) < 1.25);

    const LatLon ruler = view.center;
    const Vec2 ruler_px = project(ruler);
    auto center_offset = [&](LatLon point) { return Dot(project(point) - ruler_px, normal); };
    const LatLon compass_near = SnapCompassToRuler(unproject(ruler_px + normal * 10.0), radius_nm, ruler, 90.0, project, unproject, 0.0);
    EXPECT(std::abs(center_offset(compass_near)) < 0.75);

    const double max_touch = -span.max_offset;
    const LatLon compass_max =
        SnapCompassToRuler(unproject(ruler_px + normal * (max_touch + 10.0)), radius_nm, ruler, 90.0, project, unproject, 0.0);
    EXPECT(std::abs(center_offset(compass_max) - max_touch) < 1.5);
    EXPECT(MinRingGapPx(view, compass_max, radius_nm, ruler_px, normal) < 1.5);

    const double min_touch = -span.min_offset;
    const LatLon compass_min =
        SnapCompassToRuler(unproject(ruler_px + normal * (min_touch - 10.0)), radius_nm, ruler, 90.0, project, unproject, 0.0);
    EXPECT(std::abs(center_offset(compass_min) - min_touch) < 1.5);
    EXPECT(MinRingGapPx(view, compass_min, radius_nm, ruler_px, normal) < 1.5);

    const LatLon compass_far = unproject(ruler_px + normal * (max_touch - 30.0));
    const LatLon compass_stayed = SnapCompassToRuler(compass_far, radius_nm, ruler, 90.0, project, unproject, 0.0);
    EXPECT(compass_stayed.lat == compass_far.lat);
    EXPECT(compass_stayed.lon == compass_far.lon);

    const LatLon compass_prefer_center =
        SnapCompassToRuler(unproject(ruler_px + normal * 5.0), small_nm, ruler, 90.0, project, unproject, 0.0);
    EXPECT(std::abs(center_offset(compass_prefer_center)) < 0.75);
    const LatLon compass_prefer_tangent =
        SnapCompassToRuler(unproject(ruler_px + normal * 14.0), small_nm, ruler, 90.0, project, unproject, 0.0);
    EXPECT(MinRingGapPx(view, compass_prefer_tangent, small_nm, ruler_px, normal) < 1.5);
    EXPECT(std::abs(center_offset(compass_prefer_tangent)) > 10.0);

    view.rotation_rad = 0.4;
    const Vec2 turned = BearingScreenDirection(compass, 233.0, view.rotation_rad, project);
    const Vec2 turned_normal = UnitLeftNormal(turned);
    const LatLon diagonal = SnapRulerToCompass(unproject(center_px + turned_normal * 8.0), 233.0, compass, radius_nm, project, unproject,
                                               view.rotation_rad);
    EXPECT(std::abs(Dot(project(diagonal) - center_px, turned_normal)) < 1.0);
    const NormalSpan turned_span = CircleSupportAlongNormal(
        center_px,
        [&] {
            std::vector<Vec2> pixels;
            for (LatLon point : GeodesicCircle(compass, radius_nm, 180)) {
                pixels.push_back(project(point));
            }
            return pixels;
        }(),
        turned_normal);
    const LatLon diagonal_tangent = SnapRulerToCompass(unproject(center_px + turned_normal * (turned_span.max_offset - 8.0)), 233.0, compass,
                                                       radius_nm, project, unproject, view.rotation_rad);
    EXPECT(MinRingGapPx(view, compass, radius_nm, project(diagonal_tangent), turned_normal) < 1.5);

    view.rotation_rad = 0.0;
    view.center = {60.0, 0.0};
    view.width = 1400;
    view.height = 1400;
    const LatLon high = view.center;
    const double high_nm = 0.05;
    const Vec2 high_px = project(high);
    const Vec2 high_normal = UnitLeftNormal(BearingScreenDirection(high, 90.0, 0.0, project));
    std::vector<Vec2> high_ring;
    for (LatLon point : GeodesicCircle(high, high_nm, 180)) {
        high_ring.push_back(project(point));
    }
    const NormalSpan high_span = CircleSupportAlongNormal(high_px, high_ring, high_normal);
    EXPECT(high_span.valid);
    const double naive_px = high_nm * kMetersPerNauticalMile * view.view_scale_ppm;
    EXPECT(std::abs(high_span.max_offset) > naive_px + 40.0);
    const LatLon high_snap =
        SnapRulerToCompass(unproject(high_px + high_normal * (high_span.max_offset - 8.0)), 90.0, high, high_nm, project, unproject, 0.0);
    EXPECT(MinRingGapPx(view, high, high_nm, project(high_snap), high_normal) < 1.5);
    EXPECT(std::abs(Dot(project(high_snap) - high_px, high_normal) - high_span.max_offset) < 2.0);

    ToolSession gesture;
    gesture.ruler_enabled = true;
    gesture.ruler_placed = true;
    gesture.compass_enabled = true;
    gesture.compass_placed = true;
    gesture.compass_radius_nm = 1.0;
    EXPECT(SnapGestureActive(gesture, true));
    EXPECT(!SnapGestureActive(gesture, false));
    gesture.snap_enabled = true;
    EXPECT(SnapGestureActive(gesture, false));
    gesture.keep_together = true;
    EXPECT(!SnapGestureActive(gesture, true));
    gesture.keep_together = false;
    gesture.compass_placed = false;
    EXPECT(!SnapGestureActive(gesture, true));

    ToolSession snap_store;
    snap_store.snap_enabled = true;
    snap_store.ruler_bearing_deg = 233.0;
    snap_store.compass_radius_nm = 0.23;
    const ConfigValues snap_values = ExportPluginSettings(snap_store);
    EXPECT(snap_values.at("SnapEnabled") == "1");
    EXPECT(ImportPluginSettings(snap_values).snap_enabled);
    EXPECT_NEAR(ImportPluginSettings(snap_values).compass_radius_nm, 0.23, 1e-9);
    ConfigValues snap_off = snap_values;
    snap_off["SnapEnabled"] = "0";
    EXPECT(!ImportPluginSettings(snap_off).snap_enabled);
    snap_off.erase("SnapEnabled");
    EXPECT(!ImportPluginSettings(snap_off).snap_enabled);
}

// Inversa que imita GetCanvasLLPix(wxPoint): o pixel fracionário vira inteiro
// antes de voltar para lat/lon.
LatLon IntegerPixelUnproject(const MercatorView& view, Vec2 pixel) {
    return view.Unproject({static_cast<double>(std::lround(pixel.x)), static_cast<double>(std::lround(pixel.y))});
}

double SignedOffset(Vec2 point, Vec2 origin, Vec2 normal) { return Dot(point - origin, normal); }

// Folga da reta infinita ao contorno desenhado (segmentos do anel, inclusive o fecho).
double DrawnRingGap(const MercatorView& view, LatLon center, double radius_nm, Vec2 line_origin, Vec2 normal) {
    const std::vector<LatLon> ring = GeodesicCircle(center, radius_nm, 180);
    double best = 1e300;
    if (ring.empty()) {
        return best;
    }
    for (size_t i = 0; i < ring.size(); ++i) {
        const Vec2 a = view.Project(ring[i]);
        const Vec2 b = view.Project(ring[(i + 1) % ring.size()]);
        const double sa = SignedOffset(a, line_origin, normal);
        const double sb = SignedOffset(b, line_origin, normal);
        double gap = std::min(std::abs(sa), std::abs(sb));
        if (sa * sb <= 0.0) {
            gap = 0.0;
        }
        best = std::min(best, gap);
    }
    return best;
}

// Quanto a inversa inteira empurra `pixel` na direção da normal. É a folga que
// o snap deixava antes de gravar a lat/lon do pixel fracionário.
double IntegerNormalGap(const MercatorView& view, Vec2 pixel, Vec2 normal) {
    const Vec2 back = view.Project(IntegerPixelUnproject(view, pixel));
    return std::abs(SignedOffset(back, pixel, normal));
}

void TestSnapHoldsAtZoomOut() {
    const double bearings[] = {0.0, 90.0, 180.0, 270.0, 233.0};
    const double rotations[] = {0.0, 0.35};
    const double latitudes[] = {0.0, -28.0, 47.0, 62.0};
    // ppm baixo: carta afastada. O raio em NM cabe em poucas dezenas de pixels.
    const double zoom_out_scales[] = {8.0e-5, 2.5e-4, 1.2e-3};
    const double zoom_in_scale = 0.04;

    auto run_scale = [&](double latitude, double ppm, double rotation, double bearing, bool require_legacy_gap) {
        MercatorView view;
        view.center = {latitude, -42.0};
        view.width = 1400;
        view.height = 1000;
        view.rotation_rad = rotation;
        view.view_scale_ppm = ppm;
        auto project = [&](LatLon ll) { return view.Project(ll); };
        auto unproject = [&](Vec2 px) { return IntegerPixelUnproject(view, px); };

        const Vec2 direction = BearingScreenDirection(view.center, bearing, rotation, project);
        const Vec2 normal = UnitLeftNormal(direction);
        const int axis = std::abs(normal.x) >= std::abs(normal.y) ? 0 : 1;
        const double axis_weight = axis == 0 ? normal.x : normal.y;

        // Raio geodésico que ocupa ~36 px no equador nesta escala. Em latitude
        // alta a Mercator estica o contorno, e o snap tem de seguir esse contorno.
        const double radius_nm = 36.0 / (ppm * kMetersPerNauticalMile);
        LatLon compass = view.Unproject({690.2, 470.4});
        NormalSpan span;
        Vec2 center_px;
        for (int nudge = 0; nudge < 6; ++nudge) {
            center_px = project(compass);
            std::vector<Vec2> ring_px;
            for (LatLon point : GeodesicCircle(compass, radius_nm, 180)) {
                ring_px.push_back(project(point));
            }
            span = CircleSupportAlongNormal(center_px, ring_px, normal);
            EXPECT(span.valid);
            const Vec2 touch = center_px + normal * span.max_offset;
            const double coord = axis == 0 ? touch.x : touch.y;
            const double shift = (std::floor(coord) + 0.5 - coord) / axis_weight;
            compass = view.Unproject(center_px + normal * shift);
        }
        center_px = project(compass);
        std::vector<Vec2> ring_px;
        for (LatLon point : GeodesicCircle(compass, radius_nm, 180)) {
            ring_px.push_back(project(point));
        }
        span = CircleSupportAlongNormal(center_px, ring_px, normal);
        EXPECT(span.valid);
        EXPECT(span.max_offset > 24.0);
        EXPECT(span.min_offset < -24.0);
        EXPECT(span.max_offset < 220.0);

        const Vec2 tangent_px = center_px + normal * span.max_offset + direction * 18.0;
        const double legacy_tangent_gap = IntegerNormalGap(view, tangent_px, normal);
        Vec2 cross_px = center_px;
        if (axis == 0) {
            cross_px.x = std::floor(cross_px.x) + 0.5;
        } else {
            cross_px.y = std::floor(cross_px.y) + 0.5;
        }
        const double legacy_center_gap = IntegerNormalGap(view, cross_px, normal);
        if (require_legacy_gap) {
            // A inversa inteira, a que o snap usava, deixa a reta fora da tangente e da cruz.
            EXPECT(legacy_tangent_gap > 0.25);
            EXPECT(legacy_center_gap > 0.25);
            EXPECT(GeodesicDistanceNm(view.Unproject(tangent_px), IntegerPixelUnproject(view, tangent_px)) > 0.2);
        }

        const double naive_px = radius_nm * kMetersPerNauticalMile * ppm;
        if (std::abs(latitude) >= 47.0 && ppm <= 2.5e-4) {
            EXPECT(std::abs(span.max_offset) > naive_px * 1.2);
        }

        auto line_offset = [&](LatLon anchor) { return SignedOffset(project(anchor), center_px, normal); };

        const LatLon toward_center =
            unproject(center_px + normal * 6.0 + direction * 9.0);
        const LatLon snapped_center =
            SnapRulerToCompass(toward_center, bearing, compass, radius_nm, project, unproject, rotation);
        EXPECT(std::abs(line_offset(snapped_center)) < 1e-4);
        ToolState center_tools;
        center_tools.ruler_enabled = true;
        center_tools.ruler_anchor = snapped_center;
        center_tools.ruler_bearing_deg = bearing;
        center_tools.compass_enabled = true;
        center_tools.compass_center = compass;
        center_tools.compass_radius_nm = radius_nm;
        const OverlayModel center_model = BuildOverlay(center_tools, view.Frame(), project);
        EXPECT(center_model.ruler_visible);
        EXPECT(DistancePointToSegment(center_px, center_model.ruler_a, center_model.ruler_b) < 1e-3);

        const LatLon toward_max = unproject(center_px + normal * (span.max_offset - 7.0) + direction * 11.0);
        const LatLon snapped_max =
            SnapRulerToCompass(toward_max, bearing, compass, radius_nm, project, unproject, rotation);
        EXPECT(std::abs(line_offset(snapped_max) - span.max_offset) < 1e-4);
        EXPECT(DrawnRingGap(view, compass, radius_nm, project(snapped_max), normal) < 1e-4);
        double highest = -1e300;
        for (LatLon point : GeodesicCircle(compass, radius_nm, 180)) {
            highest = std::max(highest, SignedOffset(project(point), project(snapped_max), normal));
        }
        EXPECT_NEAR(highest, 0.0, 1e-4);

        const LatLon toward_min = unproject(center_px + normal * (span.min_offset + 7.0) + direction * -6.0);
        const LatLon snapped_min =
            SnapRulerToCompass(toward_min, bearing, compass, radius_nm, project, unproject, rotation);
        EXPECT(std::abs(line_offset(snapped_min) - span.min_offset) < 1e-4);
        EXPECT(DrawnRingGap(view, compass, radius_nm, project(snapped_min), normal) < 1e-4);
        double lowest = 1e300;
        for (LatLon point : GeodesicCircle(compass, radius_nm, 180)) {
            lowest = std::min(lowest, SignedOffset(project(point), project(snapped_min), normal));
        }
        EXPECT_NEAR(lowest, 0.0, 1e-4);

        const LatLon cross = view.Unproject(cross_px);
        const LatLon snapped_cross =
            SnapRulerToCompass(unproject(cross_px + normal * 4.0), bearing, cross, radius_nm, project, unproject, rotation);
        EXPECT(std::abs(SignedOffset(project(snapped_cross), project(cross), normal)) < 1e-4);

        const LatLon ruler = view.Unproject(center_px + direction * 4.0);
        const Vec2 ruler_px = project(ruler);
        auto center_off = [&](LatLon point) { return SignedOffset(project(point), ruler_px, normal); };
        const LatLon compass_center_snap =
            SnapCompassToRuler(unproject(ruler_px + normal * 5.0), radius_nm, ruler, bearing, project, unproject, rotation);
        EXPECT(std::abs(center_off(compass_center_snap)) < 1e-4);
        ToolState ruler_tools;
        ruler_tools.ruler_enabled = true;
        ruler_tools.ruler_anchor = ruler;
        ruler_tools.ruler_bearing_deg = bearing;
        const OverlayModel ruler_model = BuildOverlay(ruler_tools, view.Frame(), project);
        EXPECT(ruler_model.ruler_visible);
        EXPECT(DistancePointToSegment(project(compass_center_snap), ruler_model.ruler_a, ruler_model.ruler_b) < 1e-3);

        // A tangente verdadeira depende da latitude do centro. Em zoom out o
        // raio na tela muda várias pixels entre a régua e o ponto de tangência;
        // a proposta sai dessa tangente já convergida, 8 px para dentro.
        auto converge_touch = [&](double seed_offset, bool min_side) {
            LatLon guess = view.Unproject(ruler_px + normal * seed_offset);
            for (int step = 0; step < 8; ++step) {
                const Vec2 guess_px = project(guess);
                std::vector<Vec2> pixels;
                for (LatLon point : GeodesicCircle(guess, radius_nm, 180)) {
                    pixels.push_back(project(point));
                }
                const NormalSpan there = CircleSupportAlongNormal(guess_px, pixels, normal);
                const double target = min_side ? -there.min_offset : -there.max_offset;
                guess = view.Unproject(ruler_px + normal * target);
            }
            return guess;
        };
        const LatLon min_side_center = converge_touch(-span.min_offset, true);
        const LatLon max_side_center = converge_touch(-span.max_offset, false);
        const LatLon compass_tangent = SnapCompassToRuler(unproject(project(min_side_center) - normal * 8.0), radius_nm, ruler,
                                                          bearing, project, unproject, rotation);
        EXPECT(DrawnRingGap(view, compass_tangent, radius_nm, ruler_px, normal) < 1e-4);
        double tangent_low = 1e300;
        for (LatLon point : GeodesicCircle(compass_tangent, radius_nm, 180)) {
            tangent_low = std::min(tangent_low, SignedOffset(project(point), ruler_px, normal));
        }
        EXPECT_NEAR(tangent_low, 0.0, 1e-4);

        const LatLon compass_other = SnapCompassToRuler(unproject(project(max_side_center) + normal * 8.0), radius_nm, ruler,
                                                        bearing, project, unproject, rotation);
        EXPECT(DrawnRingGap(view, compass_other, radius_nm, ruler_px, normal) < 1e-4);
        double other_high = -1e300;
        for (LatLon point : GeodesicCircle(compass_other, radius_nm, 180)) {
            other_high = std::max(other_high, SignedOffset(project(point), ruler_px, normal));
        }
        EXPECT_NEAR(other_high, 0.0, 1e-4);
    };

    for (double latitude : latitudes) {
        for (double ppm : zoom_out_scales) {
            for (double rotation : rotations) {
                for (double bearing : bearings) {
                    const bool axis_aligned = rotation == 0.0 && (bearing == 0.0 || bearing == 90.0 || bearing == 180.0 || bearing == 270.0);
                    run_scale(latitude, ppm, rotation, bearing, axis_aligned && ppm == 2.5e-4 && (latitude == 0.0 || latitude == 47.0));
                }
            }
        }
    }
    for (double latitude : latitudes) {
        for (double bearing : bearings) {
            run_scale(latitude, zoom_in_scale, 0.0, bearing, false);
        }
    }

    MercatorView coarse;
    coarse.center = {47.0, -42.0};
    coarse.width = 1400;
    coarse.height = 1000;
    coarse.view_scale_ppm = 2.5e-4;
    const Vec2 half{std::floor(coarse.width * 0.5) + 10.5, std::floor(coarse.height * 0.5) - 7.5};
    const Vec2 legacy = coarse.Project(IntegerPixelUnproject(coarse, half));
    const double legacy_px = std::hypot(legacy.x - half.x, legacy.y - half.y);
    EXPECT(legacy_px > 0.45);
    const LatLon matched = MatchProjectedPixel(half, IntegerPixelUnproject(coarse, half), [&](LatLon ll) { return coarse.Project(ll); });
    const Vec2 recovered = coarse.Project(matched);
    EXPECT(std::hypot(recovered.x - half.x, recovered.y - half.y) < 1e-4);
    EXPECT(GeodesicDistanceNm(coarse.Unproject(half), IntegerPixelUnproject(coarse, half)) > 0.5);
    EXPECT(GeodesicDistanceNm(coarse.Unproject(half), matched) < 1e-4);
}

double Cross(Vec2 a, Vec2 b) { return a.x * b.y - a.y * b.x; }

void TestRulerDirectionStableAtZoom() {
    MercatorView view;
    view.center = {41.2, -71.05};
    view.width = 1000;
    view.height = 800;
    view.rotation_rad = 0.35;
    const LatLon anchor{view.center.lat + 0.00005, view.center.lon + 0.00004};
    const double bearings[] = {0.0, 20.0, 90.0, 233.4};
    const double scales[] = {0.0002, 0.01, 0.04, 0.25, 1.0, 4.0, 20.0};
    for (double bearing : bearings) {
        ToolState tools;
        tools.ruler_enabled = true;
        tools.ruler_bearing_deg = bearing;
        tools.ruler_anchor = anchor;
        Vec2 first_dir{};
        bool have_first = false;
        for (double scale : scales) {
            view.view_scale_ppm = scale;
            auto integer_project = [&](LatLon ll) {
                const Vec2 pixel = view.Project(ll);
                return Vec2{std::round(pixel.x), std::round(pixel.y)};
            };
            const OverlayModel model = BuildOverlay(tools, view.Frame(), integer_project);
            EXPECT(model.ruler_visible);
            const Vec2 along = model.ruler_b - model.ruler_a;
            const double length = std::hypot(along.x, along.y);
            EXPECT(length > 1.0);
            const Vec2 dir = along * (1.0 / length);
            const Vec2 expect = ScreenDirectionFromTrueBearing(bearing, view.rotation_rad);
            EXPECT(std::fabs(Cross(dir, expect)) < 1e-9);
            EXPECT(std::fabs(Dot(dir, expect)) > 1.0 - 1e-9);
            const Vec2 anchor_px = integer_project(anchor);
            EXPECT(view.Frame().bounds.Contains(anchor_px));
            EXPECT(DistancePointToSegment(anchor_px, model.ruler_a, model.ruler_b) < 1e-4);
            if (!have_first) {
                first_dir = dir;
                have_first = true;
            } else {
                EXPECT(std::fabs(Dot(dir, first_dir)) > 1.0 - 1e-9);
            }
        }
    }

    view.view_scale_ppm = 0.5;
    view.rotation_rad = -0.4;
    ToolState offset;
    offset.ruler_enabled = true;
    offset.ruler_bearing_deg = 37.0;
    offset.ruler_anchor = view.Unproject({180.4, 640.7});
    auto integer_project = [&](LatLon ll) {
        const Vec2 pixel = view.Project(ll);
        return Vec2{std::round(pixel.x), std::round(pixel.y)};
    };
    const OverlayModel far = BuildOverlay(offset, view.Frame(), integer_project);
    EXPECT(far.ruler_visible);
    const Vec2 far_along = far.ruler_b - far.ruler_a;
    const double far_len = std::hypot(far_along.x, far_along.y);
    const Vec2 far_dir = far_along * (1.0 / far_len);
    const Vec2 far_expect = ScreenDirectionFromTrueBearing(37.0, view.rotation_rad);
    EXPECT(std::fabs(Cross(far_dir, far_expect)) < 1e-9);
    const Vec2 far_anchor = integer_project(offset.ruler_anchor);
    EXPECT(DistancePointToSegment(far_anchor, far.ruler_a, far.ruler_b) < 1e-4);

    const LatLon origin{10.0, 20.0};
    auto chord = [&](LatLon ll) {
        if (std::fabs(ll.lat - origin.lat) < 1e-8 && std::fabs(NormalizeLongitude(ll.lon - origin.lon)) < 1e-8) {
            return Vec2{10.0, 10.0};
        }
        return Vec2{90.0, 11.0};
    };
    MercatorView box;
    box.width = 200;
    box.height = 200;
    box.view_scale_ppm = 1.0;
    ToolState north;
    north.ruler_enabled = true;
    north.ruler_anchor = origin;
    north.ruler_bearing_deg = 0.0;
    const OverlayModel upright = BuildOverlay(north, box.Frame(), chord);
    EXPECT(upright.ruler_visible);
    EXPECT_NEAR(upright.ruler_a.x, 10.0, 1e-6);
    EXPECT_NEAR(upright.ruler_b.x, 10.0, 1e-6);
    EXPECT(std::fabs(upright.ruler_a.y - upright.ruler_b.y) > 50.0);
    const Vec2 snap = BearingScreenDirection(origin, 0.0, 0.0, chord);
    const Vec2 north_dir = ScreenDirectionFromTrueBearing(0.0, 0.0);
    EXPECT_NEAR(snap.x, north_dir.x, 1e-12);
    EXPECT_NEAR(snap.y, north_dir.y, 1e-12);

    const double rotations[] = {0.0, 0.4, -1.1, kPi / 2.0};
    const double more_bearings[] = {0.0, 37.0, 90.0, 233.0, 359.0};
    for (double rotation : rotations) {
        for (double bearing : more_bearings) {
            const Vec2 got = BearingScreenDirection(origin, bearing, rotation, chord);
            const Vec2 want = ScreenDirectionFromTrueBearing(bearing, rotation);
            EXPECT_NEAR(got.x, want.x, 1e-12);
            EXPECT_NEAR(got.y, want.y, 1e-12);
        }
    }
}

void TestPointerDragModes() {
    EXPECT(DragMotionFor(DragTarget::Ruler, false, false) == DragMotion::MoveRuler);
    EXPECT(DragMotionFor(DragTarget::Ruler, true, false) == DragMotion::AdjustBearing);
    EXPECT(DragMotionFor(DragTarget::Ruler, false, true) == DragMotion::AdjustBearing);
    EXPECT(DragMotionFor(DragTarget::Ruler, true, true) == DragMotion::AdjustBearing);
    EXPECT(DragMotionFor(DragTarget::CompassRing, false, false) == DragMotion::MoveCompass);
    EXPECT(DragMotionFor(DragTarget::CompassRing, true, false) == DragMotion::AdjustRadius);
    EXPECT(DragMotionFor(DragTarget::CompassRing, false, true) == DragMotion::AdjustRadius);
    EXPECT(DragMotionFor(DragTarget::CompassCenter, false, false) == DragMotion::MoveCompass);
    EXPECT(DragMotionFor(DragTarget::CompassCenter, true, true) == DragMotion::MoveCompass);
    EXPECT(DragMotionFor(DragTarget::None, true, true) == DragMotion::None);

    MercatorView view;
    view.center = {20.0, -15.0};
    view.width = 800;
    view.height = 600;
    view.view_scale_ppm = 2.0 / kMetersPerNauticalMile;
    view.rotation_rad = 0.0;
    auto project = [&](LatLon ll) { return view.Project(ll); };
    auto unproject = [&](Vec2 px) { return view.Unproject(px); };

    ToolSession linked;
    linked.ruler_enabled = true;
    linked.compass_enabled = true;
    linked.ruler_placed = true;
    linked.compass_placed = true;
    linked.keep_together = true;
    linked.ruler_anchor = view.center;
    linked.compass_center = view.center;
    linked.ruler_bearing_deg = 233.0;
    linked.compass_radius_nm = 2.0;

    const Vec2 center_px = project(linked.compass_center);
    const Vec2 grab = center_px + Vec2{30.0, -12.0};
    const Vec2 mouse = grab + Vec2{18.0, 7.0};
    DragSample move_ring;
    move_ring.moved_ll = DragGeographicAnchor(linked.compass_center, grab, mouse, project, unproject);
    move_ring.grab_radius_nm = linked.compass_radius_nm;
    move_ring.grab_distance_nm = 2.1;
    move_ring.pointer_distance_nm = 4.0;
    move_ring.pointer_px = mouse;
    move_ring.anchor_px = center_px;
    EXPECT(ApplyDragMotion(linked, DragTarget::CompassRing, false, move_ring) == DragFeedback::Moved);
    const Vec2 after = project(linked.compass_center);
    EXPECT_NEAR(after.x, center_px.x + 18.0, 0.05);
    EXPECT_NEAR(after.y, center_px.y + 7.0, 0.05);
    EXPECT(std::hypot(after.x - mouse.x, after.y - mouse.y) > 20.0);
    EXPECT_NEAR(linked.compass_radius_nm, 2.0, 1e-12);
    EXPECT_NEAR(linked.ruler_bearing_deg, 233.0, 1e-12);
    EXPECT(NearLatLon(linked.ruler_anchor, linked.compass_center));

    SetKeepTogether(linked, false);
    const LatLon ruler_left = linked.ruler_anchor;
    const Vec2 compass_px = project(linked.compass_center);
    const Vec2 grab_solo = compass_px + Vec2{-16.0, 9.0};
    const Vec2 mouse_solo = grab_solo + Vec2{-10.0, 4.0};
    DragSample solo;
    solo.moved_ll = DragGeographicAnchor(linked.compass_center, grab_solo, mouse_solo, project, unproject);
    solo.grab_radius_nm = linked.compass_radius_nm;
    EXPECT(ApplyDragMotion(linked, DragTarget::CompassRing, false, solo) == DragFeedback::Moved);
    EXPECT(NearLatLon(linked.ruler_anchor, ruler_left));
    EXPECT(!NearLatLon(linked.compass_center, ruler_left));
    EXPECT_NEAR(linked.compass_radius_nm, 2.0, 1e-12);
    const Vec2 solo_px = project(linked.compass_center);
    EXPECT_NEAR(solo_px.x, compass_px.x - 10.0, 0.05);
    EXPECT_NEAR(solo_px.y, compass_px.y + 4.0, 0.05);

    const LatLon held = linked.compass_center;
    const LatLon ruler_held = linked.ruler_anchor;
    DragSample resize;
    resize.grab_radius_nm = linked.compass_radius_nm;
    resize.grab_distance_nm = 2.0;
    resize.pointer_distance_nm = 3.25;
    resize.moved_ll = {50.0, 50.0};
    EXPECT(ApplyDragMotion(linked, DragTarget::CompassRing, true, resize) == DragFeedback::Radius);
    EXPECT_NEAR(linked.compass_radius_nm, 3.25, 1e-12);
    EXPECT(NearLatLon(linked.compass_center, held));
    EXPECT(NearLatLon(linked.ruler_anchor, ruler_held));

    linked.adjust_on_drag = true;
    DragSample resize_box;
    resize_box.grab_radius_nm = linked.compass_radius_nm;
    resize_box.grab_distance_nm = 3.25;
    resize_box.pointer_distance_nm = 3.75;
    resize_box.moved_ll = {80.0, 80.0};
    EXPECT(ApplyDragMotion(linked, DragTarget::CompassRing, false, resize_box) == DragFeedback::Radius);
    EXPECT_NEAR(linked.compass_radius_nm, 3.75, 1e-12);
    EXPECT(NearLatLon(linked.compass_center, held));
    EXPECT(NearLatLon(linked.ruler_anchor, ruler_held));
    linked.adjust_on_drag = false;

    const double bearing = linked.ruler_bearing_deg;
    const Vec2 ruler_px = project(linked.ruler_anchor);
    DragSample slide;
    slide.moved_ll = DragGeographicAnchor(linked.ruler_anchor, ruler_px, ruler_px + Vec2{22.0, -9.0}, project, unproject);
    slide.pointer_px = ruler_px + Vec2{80.0, 0.0};
    slide.anchor_px = ruler_px;
    EXPECT(ApplyDragMotion(linked, DragTarget::Ruler, false, slide) == DragFeedback::Moved);
    EXPECT_NEAR(linked.ruler_bearing_deg, bearing, 1e-12);
    const Vec2 slid = project(linked.ruler_anchor);
    EXPECT_NEAR(slid.x, ruler_px.x + 22.0, 0.05);
    EXPECT_NEAR(slid.y, ruler_px.y - 9.0, 0.05);
    EXPECT(NearLatLon(linked.compass_center, held));

    const LatLon pivot_ll = linked.ruler_anchor;
    const Vec2 pivot = project(pivot_ll);
    DragSample spin;
    spin.anchor_px = pivot;
    spin.pointer_px = pivot + Vec2{120.0, 0.0};
    spin.rotation_rad = 0.0;
    spin.moved_ll = {1.0, 1.0};
    linked.ruler_bearing_deg = 10.0;
    EXPECT(ApplyDragMotion(linked, DragTarget::Ruler, true, spin) == DragFeedback::Bearing);
    EXPECT_NEAR(linked.ruler_bearing_deg, 90.0, 1e-6);
    EXPECT(NearLatLon(linked.ruler_anchor, pivot_ll));
    EXPECT(NearLatLon(linked.compass_center, held));
    EXPECT_NEAR(linked.compass_radius_nm, 3.75, 1e-12);

    linked.adjust_on_drag = true;
    linked.ruler_bearing_deg = 10.0;
    DragSample turned;
    turned.anchor_px = pivot;
    turned.pointer_px = pivot + Vec2{120.0, 0.0};
    turned.rotation_rad = kPi / 2.0;
    turned.moved_ll = {4.0, 4.0};
    EXPECT(ApplyDragMotion(linked, DragTarget::Ruler, false, turned) == DragFeedback::Bearing);
    EXPECT_NEAR(linked.ruler_bearing_deg, 0.0, 1e-6);
    EXPECT(NearLatLon(linked.ruler_anchor, pivot_ll));
    EXPECT(NearLatLon(linked.compass_center, held));

    DragSample close;
    close.anchor_px = pivot;
    close.pointer_px = pivot + Vec2{1.5, -1.0};
    close.rotation_rad = 0.3;
    const double frozen = linked.ruler_bearing_deg;
    EXPECT(ApplyDragMotion(linked, DragTarget::Ruler, true, close) == DragFeedback::Bearing);
    EXPECT_NEAR(linked.ruler_bearing_deg, frozen, 1e-12);
    EXPECT(NearLatLon(linked.ruler_anchor, pivot_ll));

    DragSample reciprocal;
    reciprocal.anchor_px = pivot;
    reciprocal.pointer_px = pivot + Vec2{-100.0, 0.0};
    reciprocal.rotation_rad = 0.0;
    linked.ruler_bearing_deg = 90.0;
    ApplyDragMotion(linked, DragTarget::Ruler, true, reciprocal);
    EXPECT_NEAR(linked.ruler_bearing_deg, 90.0, 1e-6);
    EXPECT(NearLatLon(linked.ruler_anchor, pivot_ll));

    double direct = 0.0;
    EXPECT(TrueBearingFromScreenPoint(pivot, pivot + Vec2{40.0, -15.0}, 0.3, direct));
    EXPECT_NEAR(BearingAfterLineDrag(direct, pivot, pivot + Vec2{40.0, -15.0}, 0.3), direct, 1e-9);
    EXPECT(!TrueBearingFromScreenPoint(pivot, pivot + Vec2{1.0, 1.0}, 0.3, direct));

    SetKeepTogether(linked, true);
    const LatLon shared = linked.compass_center;
    EXPECT(NearLatLon(linked.ruler_anchor, shared));
    const Vec2 shared_px = project(shared);
    DragSample coupled_spin;
    coupled_spin.anchor_px = shared_px;
    coupled_spin.pointer_px = shared_px + Vec2{0.0, -90.0};
    coupled_spin.rotation_rad = 0.0;
    coupled_spin.moved_ll = {9.0, 9.0};
    linked.ruler_bearing_deg = 90.0;
    linked.adjust_on_drag = false;
    ApplyDragMotion(linked, DragTarget::Ruler, true, coupled_spin);
    EXPECT_NEAR(linked.ruler_bearing_deg, 0.0, 1e-6);
    EXPECT(NearLatLon(linked.ruler_anchor, shared));
    EXPECT(NearLatLon(linked.compass_center, shared));

    linked.adjust_on_drag = true;
    const Vec2 before_center = project(linked.compass_center);
    DragSample center;
    center.moved_ll = DragGeographicAnchor(linked.compass_center, before_center, before_center + Vec2{14.0, 6.0}, project, unproject);
    const double radius_now = linked.compass_radius_nm;
    const double bearing_now = linked.ruler_bearing_deg;
    EXPECT(ApplyDragMotion(linked, DragTarget::CompassCenter, true, center) == DragFeedback::Moved);
    const Vec2 center_after = project(linked.compass_center);
    EXPECT_NEAR(center_after.x, before_center.x + 14.0, 0.05);
    EXPECT_NEAR(center_after.y, before_center.y + 6.0, 0.05);
    EXPECT_NEAR(linked.compass_radius_nm, radius_now, 1e-12);
    EXPECT_NEAR(linked.ruler_bearing_deg, bearing_now, 1e-12);
    EXPECT(NearLatLon(linked.ruler_anchor, linked.compass_center));

    const Vec2 ring_grab = center_after + Vec2{24.0, -8.0};
    const Vec2 ring_mouse = ring_grab + Vec2{-11.0, 5.0};
    DragSample coupled_ring;
    coupled_ring.moved_ll = DragGeographicAnchor(linked.compass_center, ring_grab, ring_mouse, project, unproject);
    coupled_ring.grab_radius_nm = linked.compass_radius_nm;
    coupled_ring.grab_distance_nm = linked.compass_radius_nm;
    coupled_ring.pointer_distance_nm = linked.compass_radius_nm + 1.0;
    linked.adjust_on_drag = false;
    const double coupled_bearing = linked.ruler_bearing_deg;
    EXPECT(ApplyDragMotion(linked, DragTarget::CompassRing, false, coupled_ring) == DragFeedback::Moved);
    EXPECT(NearLatLon(linked.ruler_anchor, linked.compass_center));
    EXPECT_NEAR(linked.compass_radius_nm, radius_now, 1e-12);
    EXPECT_NEAR(linked.ruler_bearing_deg, coupled_bearing, 1e-12);
    const Vec2 coupled_after = project(linked.compass_center);
    EXPECT_NEAR(coupled_after.x, center_after.x - 11.0, 0.05);
    EXPECT_NEAR(coupled_after.y, center_after.y + 5.0, 0.05);
    EXPECT(std::hypot(coupled_after.x - ring_mouse.x, coupled_after.y - ring_mouse.y) > 20.0);

    ToolSession flagged;
    flagged.adjust_on_drag = true;
    flagged.ruler_bearing_deg = 12.5;
    flagged.compass_radius_nm = 1.5;
    flagged.snap_enabled = true;
    const ConfigValues values = ExportPluginSettings(flagged);
    EXPECT(values.at("AdjustOnDrag") == "1");
    const ToolSession loaded = ImportPluginSettings(values);
    EXPECT(loaded.adjust_on_drag);
    EXPECT(loaded.snap_enabled);
    EXPECT_NEAR(loaded.ruler_bearing_deg, 12.5, 1e-9);
    EXPECT_NEAR(loaded.compass_radius_nm, 1.5, 1e-9);
    ConfigValues absent = values;
    absent.erase("AdjustOnDrag");
    EXPECT(!ImportPluginSettings(absent).adjust_on_drag);
    EXPECT_NEAR(ImportPluginSettings(absent).ruler_bearing_deg, 12.5, 1e-9);
    absent["AdjustOnDrag"] = "0";
    EXPECT(!ImportPluginSettings(absent).adjust_on_drag);
    absent["AdjustOnDrag"] = "talvez";
    EXPECT(!ImportPluginSettings(absent).adjust_on_drag);
    EXPECT(!ImportPluginSettings({}).adjust_on_drag);
    EXPECT(ExportPluginSettings(ToolSession{}).at("AdjustOnDrag") == "0");
}

void TestFlexibleDecimal() {
    double value = 0.0;
    EXPECT(ParseFlexibleDecimal("233,5", value));
    EXPECT_NEAR(value, 233.5, 1e-12);
    EXPECT(ParseFlexibleDecimal("233.5", value));
    EXPECT_NEAR(value, 233.5, 1e-12);
    EXPECT(ParseFlexibleDecimal("0,23", value));
    EXPECT_NEAR(value, 0.23, 1e-12);
    EXPECT(ParseFlexibleDecimal("0.23", value));
    EXPECT_NEAR(value, 0.23, 1e-12);
    EXPECT(ParseFlexibleDecimal("  0,50  ", value));
    EXPECT_NEAR(value, 0.5, 1e-12);
    EXPECT(ParseFlexibleDecimal("-15,5", value));
    EXPECT_NEAR(value, -15.5, 1e-12);
    EXPECT(ParseFlexibleDecimal("+2.50", value));
    EXPECT_NEAR(value, 2.5, 1e-12);
    EXPECT(ParseFlexibleDecimal("1.234,56", value));
    EXPECT_NEAR(value, 1234.56, 1e-9);
    EXPECT(ParseFlexibleDecimal("1,234.56", value));
    EXPECT_NEAR(value, 1234.56, 1e-9);
    EXPECT(ParseFlexibleDecimal("1,5e1", value));
    EXPECT_NEAR(value, 15.0, 1e-12);
    EXPECT(!ParseFlexibleDecimal("", value));
    EXPECT(!ParseFlexibleDecimal("abc", value));
    EXPECT(!ParseFlexibleDecimal("1.2.3", value));
    EXPECT(!ParseFlexibleDecimal("12,3abc", value));
    EXPECT(!ParseFlexibleDecimal("-", value));

    EXPECT(DecimalTextForSeparator("233,5", '.') == "233.5");
    EXPECT(DecimalTextForSeparator("233.5", ',') == "233,5");
    EXPECT(DecimalTextForSeparator("0,23", '.') == "0.23");
    EXPECT(DecimalTextForSeparator("0.23", ',') == "0,23");
    EXPECT(DecimalTextForSeparator("233.5", '.') == "233.5");
    EXPECT(DecimalTextForSeparator("0,23", ',') == "0,23");
    EXPECT(DecimalTextForSeparator("233,", '.') == "233.");
    EXPECT(DecimalTextForSeparator("233.", ',') == "233,");
    EXPECT(DecimalTextForSeparator("-0,5", '.') == "-0.5");
    EXPECT(DecimalTextForSeparator("-", '.') == "-");
    EXPECT(DecimalTextForSeparator("1.234,56", '.') == "1234.56");
    EXPECT(DecimalTextForSeparator("1,234.56", ',') == "1234,56");
    EXPECT(DecimalTextForSeparator("1.2.3", ',') == "1.2.3");

    ConfigValues both;
    both["RulerBearing"] = "233.5";
    both["CompassRadiusNm"] = "0,23";
    const ToolSession loaded = ImportPluginSettings(both);
    EXPECT_NEAR(loaded.ruler_bearing_deg, 233.5, 1e-9);
    EXPECT_NEAR(loaded.compass_radius_nm, 0.23, 1e-9);
}

void TestDecimalKeystroke() {
    auto edit = [](const std::string& text, std::size_t from, std::size_t to, char typed) {
        return ApplyDecimalSeparator(text, from, to, typed);
    };
    // O valor já formatado tem separador. A vírgula entra sem seleção e sem mudar os dígitos.
    const DecimalEdit comma_end = edit("233.0", 5, 5, ',');
    EXPECT(comma_end.text == "233,0");
    EXPECT(comma_end.cursor == 5);
    const DecimalEdit comma_on_dot = edit("233.0", 3, 3, ',');
    EXPECT(comma_on_dot.text == "233,0");
    EXPECT(comma_on_dot.cursor == 3);
    const DecimalEdit comma_start = edit("0.23", 0, 0, ',');
    EXPECT(comma_start.text == "0,23");
    EXPECT(comma_start.cursor == 0);
    EXPECT(edit("2.50", 4, 4, ',').text == "2,50");
    EXPECT(edit("2.00", 1, 1, ',').text == "2,00");
    EXPECT(edit("233,0", 5, 5, '.').text == "233.0");
    EXPECT(edit("0,23", 2, 2, '.').text == "0.23");
    // A mesma vírgula de novo não duplica o separador nem é recusada.
    const DecimalEdit again = edit("233,0", 4, 4, ',');
    EXPECT(again.text == "233,0");
    EXPECT(again.cursor == 4);
    EXPECT(edit("2.50", 1, 1, '.').text == "2.50");

    const DecimalEdit inserted = edit("233", 3, 3, ',');
    EXPECT(inserted.text == "233,");
    EXPECT(inserted.cursor == 4);
    const DecimalEdit moved = edit("233", 1, 1, ',');
    EXPECT(moved.text == "2,33");
    EXPECT(moved.cursor == 2);
    EXPECT(edit("", 0, 0, ',').text == ",");

    const DecimalEdit replaced = edit("2.00", 0, 4, ',');
    EXPECT(replaced.text == ",");
    EXPECT(replaced.cursor == 1);
    const DecimalEdit only_sep = edit("12.50", 2, 3, ',');
    EXPECT(only_sep.text == "12,50");
    EXPECT(only_sep.cursor == 3);
    EXPECT(edit("1.234,56", 8, 8, '.').text == "1234.56");

    std::string pasted;
    EXPECT(DecimalPasteReplacement("233,5", pasted));
    EXPECT(pasted == "233,5");
    EXPECT(DecimalPasteReplacement("0.23", pasted));
    EXPECT(pasted == "0.23");
    EXPECT(DecimalPasteReplacement("  0,50  ", pasted));
    EXPECT(pasted == "0,50");
    EXPECT(DecimalPasteReplacement("1.234,56", pasted));
    EXPECT(pasted == "1234,56");
    EXPECT(DecimalPasteReplacement("1,234.56", pasted));
    EXPECT(pasted == "1234.56");
    EXPECT(!DecimalPasteReplacement("abc", pasted));
    EXPECT(!DecimalPasteReplacement("12,3abc", pasted));
    EXPECT(!DecimalPasteReplacement("", pasted));

    EXPECT(FormatFixedDecimal(233.0, 1, ',') == "233,0");
    EXPECT(FormatFixedDecimal(0.23, 2, '.') == "0.23");
    EXPECT(FormatFixedDecimal(2.5, 2, ',') == "2,50");
    EXPECT(FormatFixedDecimal(0.01, 2, '.') == "0.01");
    EXPECT(FormatFixedDecimal(0.0, 1, ',') == "0,0");
    EXPECT(FormatFixedDecimal(359.9, 1, '.') == "359.9");
    EXPECT(FormatFixedDecimal(9999.0, 2, ',') == "9999,00");
    EXPECT(FormatFixedDecimal(-1.5, 1, ',') == "-1,5");
    EXPECT(DecimalSeparatorIn("233.0", ',') == '.');
    EXPECT(DecimalSeparatorIn("0,23", '.') == ',');
    EXPECT(DecimalSeparatorIn("233", ',') == ',');
    EXPECT(DecimalSeparatorIn("1.234,56", '.') == ',');
}

void TestChartLock() {
    EXPECT(kChartLockSeconds == 600.0);
    ChartLockState idle;
    EXPECT(!ChartPointerBlocked(idle, false, 0.0));
    PointerDecision open = DecideChartPointer(false, idle, false, 0.0);
    EXPECT(!open.pass_to_chart);
    EXPECT(!open.end_drag);

    PointerDecision ctrl_click = DecideChartPointer(false, idle, true, 0.0);
    EXPECT(ctrl_click.pass_to_chart);
    EXPECT(!ctrl_click.end_drag);
    PointerDecision ctrl_drag = DecideChartPointer(true, idle, true, 50.0);
    EXPECT(ctrl_drag.pass_to_chart);
    EXPECT(ctrl_drag.end_drag);

    const double started = 1000.0;
    const ChartLockState armed = ArmChartLock(started);
    EXPECT(ChartLockStillChecked(armed, started));
    EXPECT(ChartLockStillChecked(armed, started + kChartLockSeconds - 0.001));
    EXPECT(!ChartLockStillChecked(armed, started + kChartLockSeconds));
    EXPECT(ChartPointerBlocked(armed, false, started + 10.0));
    PointerDecision checked_drag = DecideChartPointer(true, armed, false, started + 10.0);
    EXPECT(checked_drag.pass_to_chart);
    EXPECT(checked_drag.end_drag);
    PointerDecision checked_move = DecideChartPointer(false, armed, false, started + 10.0);
    EXPECT(checked_move.pass_to_chart);
    EXPECT(!checked_move.end_drag);

    const ChartLockState expired = AdvanceChartLock(armed, started + kChartLockSeconds);
    EXPECT(!expired.checked);
    EXPECT(!ChartPointerBlocked(expired, false, started + kChartLockSeconds));
    EXPECT(ChartPointerBlocked(expired, true, started + kChartLockSeconds));
    PointerDecision after_expiry = DecideChartPointer(true, expired, false, started + kChartLockSeconds);
    EXPECT(!after_expiry.pass_to_chart);
    EXPECT(!after_expiry.end_drag);

    const ChartLockState released = DisarmChartLock();
    EXPECT(!released.checked);
    EXPECT(!ChartLockStillChecked(AdvanceChartLock(released, started + 1.0), started + 1.0));
    EXPECT(!DecideChartPointer(true, released, false, started + 1.0).pass_to_chart);

    const double restarted_at = started + 400.0;
    const ChartLockState restarted = ArmChartLock(restarted_at);
    EXPECT(ChartLockStillChecked(restarted, started + kChartLockSeconds));
    EXPECT(ChartLockStillChecked(restarted, restarted_at + kChartLockSeconds - 1.0));
    EXPECT(!ChartLockStillChecked(restarted, restarted_at + kChartLockSeconds));
    EXPECT(!AdvanceChartLock(restarted, restarted_at + kChartLockSeconds).checked);

    ConfigValues poisoned;
    poisoned["ChartLock"] = "1";
    poisoned["TravarNaCarta"] = "1";
    poisoned["SnapEnabled"] = "1";
    const ToolSession imported = ImportPluginSettings(poisoned);
    EXPECT(imported.snap_enabled);
    EXPECT(!ChartPointerBlocked(ChartLockState{}, false, 0.0));
    const ConfigValues exported = ExportPluginSettings(imported);
    EXPECT(exported.count("ChartLock") == 0);
    EXPECT(exported.count("TravarNaCarta") == 0);
    for (const char* key : kPluginConfigKeys) {
        EXPECT(std::string(key) != "ChartLock");
        EXPECT(std::string(key) != "TravarNaCarta");
    }
}

void TestCenterErbl() {
    EXPECT(std::string(kCenterErblLabel) == "Center ERBL here");
    EXPECT(ShipCentreAfterErblCenter(ShipCentreMode::Centred) == ShipCentreMode::OffCentred);
    EXPECT(ShipCentreAfterErblCenter(ShipCentreMode::OffCentred) == ShipCentreMode::OffCentred);

    const LatLon click{-22.75, -43.15};
    const LatLon ruler_was{5.5, 6.5};
    const LatLon compass_was{1.25, -2.5};
    const LatLon view{41.0, -71.0};

    ToolSession apart;
    apart.ruler_enabled = true;
    apart.ruler_placed = true;
    apart.ruler_anchor = ruler_was;
    apart.ruler_bearing_deg = 147.5;
    apart.compass_enabled = true;
    apart.compass_placed = true;
    apart.compass_center = compass_was;
    apart.compass_radius_nm = 3.75;
    apart.keep_together = false;
    apart.panel_open = true;
    EXPECT(CenterErblHere(apart, click));
    EXPECT(apart.compass_enabled);
    EXPECT(apart.compass_placed);
    EXPECT(apart.ruler_enabled);
    EXPECT(apart.ruler_placed);
    EXPECT(apart.panel_open);
    EXPECT(NearLatLon(apart.compass_center, click));
    EXPECT(NearLatLon(apart.ruler_anchor, click));
    EXPECT(NearLatLon(apart.ruler_anchor, apart.compass_center));
    EXPECT_NEAR(apart.ruler_bearing_deg, 147.5, 1e-12);
    EXPECT_NEAR(apart.compass_radius_nm, 3.75, 1e-12);
    EXPECT(!apart.keep_together);

    ToolSession linked;
    linked.keep_together = true;
    linked.ruler_enabled = true;
    linked.ruler_placed = true;
    linked.ruler_anchor = ruler_was;
    linked.ruler_bearing_deg = 12.0;
    linked.compass_enabled = true;
    linked.compass_placed = true;
    linked.compass_center = compass_was;
    linked.compass_radius_nm = 0.5;
    EXPECT(CenterErblHere(linked, click));
    EXPECT(linked.compass_enabled);
    EXPECT(linked.compass_placed);
    EXPECT(linked.ruler_enabled);
    EXPECT(linked.ruler_placed);
    EXPECT(linked.panel_open);
    EXPECT(linked.keep_together);
    EXPECT(NearLatLon(linked.compass_center, click));
    EXPECT(NearLatLon(linked.ruler_anchor, click));
    EXPECT(NearLatLon(linked.ruler_anchor, linked.compass_center));
    EXPECT_NEAR(linked.ruler_bearing_deg, 12.0, 1e-12);
    EXPECT_NEAR(linked.compass_radius_nm, 0.5, 1e-12);

    ToolSession hidden;
    hidden.keep_together = false;
    hidden.ruler_enabled = false;
    hidden.ruler_placed = true;
    hidden.ruler_anchor = ruler_was;
    hidden.ruler_bearing_deg = 90.0;
    hidden.compass_enabled = false;
    hidden.compass_placed = false;
    hidden.compass_center = compass_was;
    hidden.compass_radius_nm = 8.0;
    hidden.panel_open = false;
    EXPECT(CenterErblHere(hidden, click));
    EXPECT(hidden.compass_enabled);
    EXPECT(hidden.compass_placed);
    EXPECT(hidden.ruler_enabled);
    EXPECT(hidden.ruler_placed);
    EXPECT(hidden.panel_open);
    EXPECT(NearLatLon(hidden.compass_center, click));
    EXPECT(NearLatLon(hidden.ruler_anchor, click));
    EXPECT_NEAR(hidden.ruler_bearing_deg, 90.0, 1e-12);
    EXPECT_NEAR(hidden.compass_radius_nm, 8.0, 1e-12);
    EXPECT(!hidden.keep_together);

    ToolSession hidden_together;
    hidden_together.keep_together = true;
    hidden_together.ruler_enabled = false;
    hidden_together.ruler_placed = false;
    hidden_together.ruler_anchor = ruler_was;
    hidden_together.ruler_bearing_deg = 200.0;
    hidden_together.compass_enabled = false;
    hidden_together.compass_radius_nm = 1.25;
    EXPECT(CenterErblHere(hidden_together, click));
    EXPECT(hidden_together.compass_enabled);
    EXPECT(hidden_together.compass_placed);
    EXPECT(hidden_together.ruler_enabled);
    EXPECT(hidden_together.ruler_placed);
    EXPECT(hidden_together.panel_open);
    EXPECT(hidden_together.keep_together);
    EXPECT(NearLatLon(hidden_together.compass_center, click));
    EXPECT(NearLatLon(hidden_together.ruler_anchor, click));
    EXPECT_NEAR(hidden_together.ruler_bearing_deg, 200.0, 1e-12);
    EXPECT_NEAR(hidden_together.compass_radius_nm, 1.25, 1e-12);

    ToolSession kept;
    kept.ruler_enabled = true;
    kept.ruler_placed = true;
    kept.ruler_anchor = ruler_was;
    kept.ruler_bearing_deg = 10.0;
    kept.compass_enabled = true;
    kept.compass_placed = true;
    kept.compass_center = compass_was;
    kept.compass_radius_nm = 4.0;
    kept.keep_together = false;
    kept.panel_open = false;
    EXPECT(!CenterErblHere(kept, {std::nan(""), 1.0}));
    EXPECT(NearLatLon(kept.compass_center, compass_was));
    EXPECT(NearLatLon(kept.ruler_anchor, ruler_was));
    EXPECT(!kept.panel_open);
    EXPECT_NEAR(kept.ruler_bearing_deg, 10.0, 1e-12);
    EXPECT_NEAR(kept.compass_radius_nm, 4.0, 1e-12);
    EXPECT(!CenterErblHere(kept, {1.0, std::numeric_limits<double>::infinity()}));
    EXPECT(NearLatLon(kept.compass_center, compass_was));
    EXPECT(NearLatLon(kept.ruler_anchor, ruler_was));

    ToolSession from_click_not_view;
    from_click_not_view.ruler_bearing_deg = 45.0;
    from_click_not_view.compass_radius_nm = 1.5;
    from_click_not_view.keep_together = false;
    from_click_not_view.panel_open = false;
    EXPECT(CenterErblHere(from_click_not_view, click));
    EXPECT(NearLatLon(from_click_not_view.ruler_anchor, click));
    EXPECT(NearLatLon(from_click_not_view.compass_center, click));
    EXPECT(from_click_not_view.panel_open);
    EXPECT(ShowToolsCentered(from_click_not_view, view));
    EXPECT(NearLatLon(from_click_not_view.ruler_anchor, view));
    EXPECT(NearLatLon(from_click_not_view.compass_center, view));
    EXPECT(!NearLatLon(from_click_not_view.ruler_anchor, click));

    // O menu abre com a carta travada ou com Ctrl: o gancho devolve o evento
    // (pass_to_chart) e mesmo assim o RightDown fica congelado. O cursor que
    // o OpenCPN atualiza a caminho do item não substitui esse ponto.
    const ChartLockState armed = ArmChartLock(50.0);
    const PointerDecision locked = DecideChartPointer(false, armed, false, 50.0);
    EXPECT(locked.pass_to_chart);
    EXPECT(!locked.end_drag);
    const PointerDecision ctrl = DecideChartPointer(false, ChartLockState{}, true, 50.0);
    EXPECT(ctrl.pass_to_chart);
    EXPECT(!ctrl.end_drag);

    const LatLon right_click{41.125, -71.5};
    const LatLon menu_cursor{40.0, -70.0};
    ChartClickCapture capture;
    BeginChartRightClick(capture);
    RememberChartRightClick(capture, right_click);
    RememberCursorLatLon(capture, right_click);
    FreezeChartClick(capture);
    RememberCursorLatLon(capture, menu_cursor);
    LatLon anchor;
    EXPECT(ChartClickAnchor(capture, anchor));
    EXPECT(NearLatLon(anchor, right_click));
    EXPECT(!NearLatLon(anchor, menu_cursor));

    ChartClickCapture before_prepare;
    BeginChartRightClick(before_prepare);
    RememberChartRightClick(before_prepare, right_click);
    RememberCursorLatLon(before_prepare, menu_cursor);
    EXPECT(ChartClickAnchor(before_prepare, anchor));
    EXPECT(NearLatLon(anchor, right_click));

    ChartClickCapture fallback;
    BeginChartRightClick(fallback);
    RememberCursorLatLon(fallback, right_click);
    FreezeChartClick(fallback);
    RememberCursorLatLon(fallback, menu_cursor);
    EXPECT(ChartClickAnchor(fallback, anchor));
    EXPECT(NearLatLon(anchor, right_click));

    ChartClickCapture live;
    RememberCursorLatLon(live, menu_cursor);
    EXPECT(ChartClickAnchor(live, anchor));
    EXPECT(NearLatLon(anchor, menu_cursor));

    ChartClickCapture replaced;
    RememberChartRightClick(replaced, menu_cursor);
    FreezeChartClick(replaced);
    BeginChartRightClick(replaced);
    RememberChartRightClick(replaced, right_click);
    RememberCursorLatLon(replaced, menu_cursor);
    FreezeChartClick(replaced);
    RememberCursorLatLon(replaced, {0.0, 0.0});
    EXPECT(ChartClickAnchor(replaced, anchor));
    EXPECT(NearLatLon(anchor, right_click));

    ChartClickCapture ignored;
    RememberChartRightClick(ignored, right_click);
    RememberCursorLatLon(ignored, {std::nan(""), 0.0});
    RememberChartRightClick(ignored, {std::nan(""), 4.0});
    EXPECT(ChartClickAnchor(ignored, anchor));
    EXPECT(NearLatLon(anchor, right_click));

    ToolSession from_menu;
    from_menu.compass_enabled = false;
    from_menu.ruler_bearing_deg = 33.0;
    from_menu.compass_radius_nm = 2.0;
    EXPECT(CenterErblHere(from_menu, anchor));
    EXPECT(from_menu.compass_enabled);
    EXPECT(from_menu.ruler_enabled);
    EXPECT(from_menu.ruler_placed);
    EXPECT(from_menu.panel_open);
    EXPECT(NearLatLon(from_menu.compass_center, right_click));
    EXPECT(NearLatLon(from_menu.ruler_anchor, right_click));
    EXPECT_NEAR(from_menu.ruler_bearing_deg, 33.0, 1e-12);
    EXPECT_NEAR(from_menu.compass_radius_nm, 2.0, 1e-12);
}

void TestDialogAndShipCentre() {
    const LatLon away{12.0, -40.0};
    const LatLon other{-3.0, 10.0};
    const LatLon view{41.0, -71.0};
    ToolSession tools;
    tools.ruler_enabled = false;
    tools.ruler_placed = true;
    tools.ruler_anchor = away;
    tools.ruler_bearing_deg = 233.0;
    tools.compass_enabled = true;
    tools.compass_placed = true;
    tools.compass_center = other;
    tools.compass_radius_nm = 0.23;
    tools.keep_together = false;
    tools.snap_enabled = true;
    tools.adjust_on_drag = true;
    tools.panel_x = 40;
    tools.panel_y = 18;
    tools.panel_open = false;

    EXPECT(!ShowToolsCentered(tools, {std::numeric_limits<double>::quiet_NaN(), 1.0}));
    EXPECT(tools.panel_open);
    EXPECT(!tools.ruler_enabled);
    EXPECT(!tools.compass_enabled);
    EXPECT(NearLatLon(tools.ruler_anchor, away));
    EXPECT(NearLatLon(tools.compass_center, other));
    EXPECT_NEAR(tools.ruler_bearing_deg, 233.0, 1e-12);
    EXPECT_NEAR(tools.compass_radius_nm, 0.23, 1e-12);

    EXPECT(ShowToolsCentered(tools, view));
    EXPECT(tools.panel_open);
    EXPECT(tools.ruler_enabled);
    EXPECT(tools.compass_enabled);
    EXPECT(tools.ruler_placed);
    EXPECT(tools.compass_placed);
    EXPECT(NearLatLon(tools.ruler_anchor, view));
    EXPECT(NearLatLon(tools.compass_center, view));
    EXPECT(!tools.keep_together);
    EXPECT(tools.snap_enabled);
    EXPECT(tools.adjust_on_drag);
    EXPECT(tools.panel_x == 40);
    EXPECT(tools.panel_y == 18);
    EXPECT_NEAR(tools.ruler_bearing_deg, 233.0, 1e-12);
    EXPECT_NEAR(tools.compass_radius_nm, 0.23, 1e-12);

    MercatorView screen;
    screen.center = view;
    screen.width = 400;
    screen.height = 300;
    screen.view_scale_ppm = 1.0 / kMetersPerNauticalMile;
    OverlayModel shown = BuildOverlay(SessionOverlayState(tools), screen.Frame(), [&](LatLon ll) { return screen.Project(ll); });
    EXPECT(shown.ruler_visible);
    EXPECT(shown.compass_visible);
    EXPECT_NEAR(shown.compass_center.x, screen.width / 2.0, 1e-6);
    EXPECT_NEAR(shown.compass_center.y, screen.height / 2.0, 1e-6);
    EXPECT(DistancePointToSegment(shown.compass_center, shown.ruler_a, shown.ruler_b) < 1.0);

    HideToolsForClosedDialog(tools);
    EXPECT(!tools.panel_open);
    EXPECT(!tools.ruler_enabled);
    EXPECT(!tools.compass_enabled);
    EXPECT(NearLatLon(tools.ruler_anchor, view));
    EXPECT_NEAR(tools.ruler_bearing_deg, 233.0, 1e-12);
    EXPECT_NEAR(tools.compass_radius_nm, 0.23, 1e-12);
    EXPECT(tools.snap_enabled);
    EXPECT(tools.keep_together == false);
    OverlayModel hidden = BuildOverlay(SessionOverlayState(tools), screen.Frame(), [&](LatLon ll) { return screen.Project(ll); });
    EXPECT(!hidden.ruler_visible);
    EXPECT(!hidden.compass_visible);
    EXPECT(HitTestOverlay(hidden, shown.compass_center) == DragTarget::None);

    const PointerDecision shut = DecideDialogPointer(false, true);
    EXPECT(shut.pass_to_chart);
    EXPECT(shut.end_drag);
    const PointerDecision shut_idle = DecideDialogPointer(false, false);
    EXPECT(shut_idle.pass_to_chart);
    EXPECT(!shut_idle.end_drag);
    const PointerDecision open_drag = DecideDialogPointer(true, true);
    EXPECT(!open_drag.pass_to_chart);
    EXPECT(!open_drag.end_drag);

    EXPECT(ShipCentreModeOnDialogOpen() == ShipCentreMode::OffCentred);
    const ConfigValues saved = ExportPluginSettings(tools);
    EXPECT(saved.count("Ownship") == 0);
    EXPECT(saved.count("ShipCentre") == 0);
    EXPECT(saved.count("CENT") == 0);
    EXPECT(saved.at("RulerEnabled") == "0");
    EXPECT(saved.at("PanelOpen") == "0");
    EXPECT_NEAR(ImportPluginSettings(saved).ruler_bearing_deg, 233.0, 1e-9);

    ToolSession ship = tools;
    ship.ruler_bearing_deg = 90.0;
    ship.compass_radius_nm = 2.5;
    ship.keep_together = true;
    const OwnshipFix missing = MakeOwnshipFix(std::numeric_limits<double>::quiet_NaN(), 0.0);
    EXPECT(!missing.valid);
    EXPECT(!EngageShipCentre(ship, missing));
    EXPECT(NearLatLon(ship.ruler_anchor, view));
    const OwnshipFix bad_lat = MakeOwnshipFix(91.0, 10.0);
    EXPECT(!bad_lat.valid);
    const OwnshipFix fix = MakeOwnshipFix(-23.5, 190.0);
    EXPECT(fix.valid);
    EXPECT_NEAR(fix.position.lon, -170.0, 1e-9);
    EXPECT(EngageShipCentre(ship, fix));
    EXPECT(ship.ruler_enabled);
    EXPECT(ship.compass_enabled);
    EXPECT(NearLatLon(ship.ruler_anchor, fix.position));
    EXPECT(NearLatLon(ship.compass_center, fix.position));
    EXPECT_NEAR(ship.ruler_bearing_deg, 90.0, 1e-12);
    EXPECT_NEAR(ship.compass_radius_nm, 2.5, 1e-12);
    EXPECT(ship.keep_together);

    ShipCentreMode mode = ShipCentreMode::Centred;
    const OwnshipFix next = MakeOwnshipFix(-23.4, -170.0);
    EXPECT(FollowOwnship(ship, mode, next));
    EXPECT(NearLatLon(ship.compass_center, next.position));
    EXPECT(NearLatLon(ship.ruler_anchor, next.position));

    EXPECT(ShipCentreAfterDrag(mode, DragMotion::MoveRuler) == ShipCentreMode::OffCentred);
    EXPECT(ShipCentreAfterDrag(mode, DragMotion::MoveCompass) == ShipCentreMode::OffCentred);
    EXPECT(ShipCentreAfterDrag(mode, DragMotion::AdjustRadius) == ShipCentreMode::Centred);
    EXPECT(ShipCentreAfterDrag(mode, DragMotion::AdjustBearing) == ShipCentreMode::Centred);
    EXPECT(ShipCentreAfterDrag(ShipCentreMode::OffCentred, DragMotion::MoveCompass) == ShipCentreMode::OffCentred);
    mode = ShipCentreAfterDrag(mode, DragMotion::MoveCompass);
    EXPECT(mode == ShipCentreMode::OffCentred);
    const LatLon dragged{1.0, 2.0};
    DragCoupledAnchor(ship, DragTarget::CompassCenter, dragged);
    EXPECT(!FollowOwnship(ship, mode, next));
    EXPECT(NearLatLon(ship.compass_center, dragged));
    EXPECT(!NearLatLon(ship.compass_center, next.position));

    EXPECT(ShipCentreModeOnDialogOpen() == ShipCentreMode::OffCentred);

    const ModeIconLayout centred = ModeIconLayoutFor(ShipCentreMode::Centred);
    EXPECT_NEAR(centred.crosshair.x, 0.0, 1e-12);
    EXPECT_NEAR(centred.crosshair.y, 0.0, 1e-12);
    EXPECT_NEAR(centred.ship.x, centred.crosshair.x, 1e-12);
    EXPECT_NEAR(centred.ship.y, centred.crosshair.y, 1e-12);
    const ModeIconLayout off = ModeIconLayoutFor(ShipCentreMode::OffCentred);
    EXPECT(off.crosshair.x < 0.0);
    EXPECT(off.crosshair.y > 0.0);
    EXPECT(off.ship.x > 0.0);
    EXPECT(off.ship.y < 0.0);
    EXPECT(off.crosshair.x < off.ship.x);
    EXPECT(off.crosshair.y > off.ship.y);

    CrosshairTick ticks[4];
    FourCrosshairTicks(centred.crosshair, ticks);
    EXPECT(ticks[0].from.y > centred.crosshair.y && ticks[0].to.y > ticks[0].from.y);
    EXPECT(ticks[1].from.y < centred.crosshair.y && ticks[1].to.y < ticks[1].from.y);
    EXPECT(ticks[2].from.x < centred.crosshair.x && ticks[2].to.x < ticks[2].from.x);
    EXPECT(ticks[3].from.x > centred.crosshair.x && ticks[3].to.x > ticks[3].from.x);
    const Vec2 bow = RotateHullToNorthEast(0.0, 1.0);
    EXPECT(bow.x > 0.0);
    EXPECT(bow.y > 0.0);
    EXPECT_NEAR(bow.x, bow.y, 1e-12);
    const Vec2 stern = RotateHullToNorthEast(0.0, -1.0);
    EXPECT(stern.x < 0.0);
    EXPECT(stern.y < 0.0);
}

int CoverageIn(const unsigned char* coverage, int x0, int y0, int x1, int y1, int threshold) {
    int count = 0;
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            if (coverage[y * navtools::kErblIconSize + x] > threshold) {
                ++count;
            }
        }
    }
    return count;
}

bool InsideButton(const ModeButtonLayout& layout, int width, int height, int margin) {
    const bool icon = layout.icon_x >= margin && layout.icon_y >= margin &&
                      layout.icon_x + layout.icon_side <= width - margin &&
                      layout.icon_y + layout.icon_side <= height - margin;
    const bool text = layout.text_x >= margin && layout.text_y >= margin &&
                      layout.text_x + layout.text_w <= width - margin &&
                      layout.text_y + layout.text_h <= height - margin;
    const bool order = layout.icon_y + layout.icon_side <= layout.text_y;
    return icon && text && order && layout.icon_side > 0;
}

void TestRoundedIconCorners() {
    constexpr int kSide = 48;
    constexpr double kRadius = 6.0;
    // Canto cortado, meio e bordas retas mantidos, mesmo corte nos quatro cantos.
    EXPECT(RoundedSquareAlpha(0, 0, kSide, kRadius) == 0);
    EXPECT(RoundedSquareAlpha(kSide - 1, 0, kSide, kRadius) == 0);
    EXPECT(RoundedSquareAlpha(0, kSide - 1, kSide, kRadius) == 0);
    EXPECT(RoundedSquareAlpha(kSide - 1, kSide - 1, kSide, kRadius) == 0);
    EXPECT(RoundedSquareAlpha(kSide / 2, kSide / 2, kSide, kRadius) == 255);
    EXPECT(RoundedSquareAlpha(kSide / 2, 0, kSide, kRadius) == 255);
    EXPECT(RoundedSquareAlpha(0, kSide / 2, kSide, kRadius) == 255);
    EXPECT(RoundedSquareAlpha(6, 6, kSide, kRadius) == 255);
    for (int y = 0; y < kSide; ++y) {
        for (int x = 0; x < kSide; ++x) {
            const int a = RoundedSquareAlpha(x, y, kSide, kRadius);
            EXPECT(a == RoundedSquareAlpha(kSide - 1 - x, y, kSide, kRadius));
            EXPECT(a == RoundedSquareAlpha(x, kSide - 1 - y, kSide, kRadius));
        }
    }
    // Borda suave: algum pixel da curva fica entre 0 e 255.
    bool partial = false;
    for (int i = 0; i < 6; ++i) {
        const int a = RoundedSquareAlpha(i, 1, kSide, kRadius);
        partial = partial || (a > 0 && a < 255);
    }
    EXPECT(partial);
    EXPECT(RoundedSquareAlpha(0, 0, kSide, 0.0) == 255);
    EXPECT(RoundedSquareAlpha(kSide, 0, kSide, kRadius) == 0);
}

void TestModeButtonAndErblIcon() {
    constexpr int kMargin = 8;
    constexpr int kGap = 4;
    constexpr int kIcon = 36;
    constexpr int kTextH = 16;
    const int wide = 70;
    const int wide_w = std::max(kIcon, wide) + 2 * kMargin;
    const int height = kIcon + kGap + kTextH + 2 * kMargin;
    const ModeButtonLayout off = LayoutModeButton(wide_w, height, wide, kTextH, kMargin, kGap, kIcon);
    EXPECT(InsideButton(off, wide_w, height, kMargin));
    EXPECT(off.icon_y == kMargin);
    EXPECT(off.text_y + off.text_h == height - kMargin);
    EXPECT(off.text_x == (wide_w - wide) / 2);
    EXPECT(off.icon_x == off.text_x + (wide - off.icon_side) / 2);
    EXPECT(off.text_y >= off.icon_y + off.icon_side + kGap);

    constexpr int kNarrow = 20;
    const int narrow_w = std::max(kIcon, kNarrow) + 2 * kMargin;
    const ModeButtonLayout cent = LayoutModeButton(narrow_w, height, kNarrow, kTextH, kMargin, kGap, kIcon);
    EXPECT(InsideButton(cent, narrow_w, height, kMargin));
    EXPECT(cent.text_x == (narrow_w - kNarrow) / 2);
    EXPECT(cent.icon_x == kMargin);

    const ModeButtonLayout tight = LayoutModeButton(40, 40, 20, 12, 4, 2, 36);
    EXPECT(InsideButton(tight, 40, 40, 4));
    EXPECT(tight.icon_side < 36);
    EXPECT(tight.text_y >= tight.icon_y + tight.icon_side);

    unsigned char coverage[navtools::kErblIconSize * navtools::kErblIconSize];
    navtools::RasterErblIcon(coverage);
    EXPECT(CoverageIn(coverage, 0, 0, 32, 8, 0) == 0);
    EXPECT(CoverageIn(coverage, 0, 24, 32, 32, 0) == 0);
    EXPECT(CoverageIn(coverage, 0, 10, 8, 22, 128) > 8);
    EXPECT(CoverageIn(coverage, 24, 10, 32, 22, 128) > 8);
    EXPECT(CoverageIn(coverage, 0, 0, 32, 32, 128) < 32 * 16);
    EXPECT(coverage[0] == 0);
    EXPECT(coverage[31] == 0);
    EXPECT(coverage[31 * 32] == 0);
    EXPECT(coverage[31 * 32 + 31] == 0);
}

}  // namespace

void TestDisplayedDecimalPoint() {
    EXPECT(kDisplayedDecimalSeparator == '.');
    EXPECT(FormatFixedDecimal(233.5, 1, kDisplayedDecimalSeparator) == "233.5");
    EXPECT(FormatBearingPair(45) == "045.0\u00B0 / 225.0\u00B0");
    EXPECT(FormatRadiusNm(2.5) == "2.5 NM");
    EXPECT(FormatBearingPair(45).find(',') == std::string::npos);
    EXPECT(FormatRadiusNm(0.5).find(',') == std::string::npos);

    ToolSession tools;
    tools.ruler_bearing_deg = 233.5;
    tools.compass_radius_nm = 0.23;
    tools.ruler_anchor = {-15.5, 8.25};
    tools.compass_center = tools.ruler_anchor;
    const char* keys[] = {"RulerBearing", "RulerLat", "RulerLon", "CompassRadiusNm", "CompassLat", "CompassLon"};
    auto check = [&] {
        const ConfigValues values = ExportPluginSettings(tools);
        for (const char* key : keys) {
            const std::string& text = values.at(key);
            EXPECT(text.find(',') == std::string::npos);
            EXPECT(text.find('.') != std::string::npos);
        }
        EXPECT(FormatBearingPair(45) == "045.0\u00B0 / 225.0\u00B0");
        EXPECT(FormatRadiusNm(2.5) == "2.5 NM");
    };
    check();

    const std::locale previous_cxx = std::locale::global(std::locale::classic());
    const char* previous_c = std::setlocale(LC_ALL, nullptr);
    const std::string saved_c = previous_c ? previous_c : "C";
    const char* names[] = {"pt_BR.UTF-8", "pt_BR.utf8", "pt_BR", "pt_PT.UTF-8", "Portuguese_Brazil.1252"};
    for (const char* name : names) {
        try {
            const std::locale loc(name);
            std::locale::global(loc);
        } catch (const std::exception&) {
            continue;
        }
        if (!std::setlocale(LC_ALL, name)) {
            continue;
        }
        check();
        break;
    }
    std::locale::global(previous_cxx);
    std::setlocale(LC_ALL, saved_c.c_str());
}

void TestTouchLayout() {
    EXPECT(navtools::ChooseMarksPanePlacement(800, 320, 280, 24) == navtools::MarksPanePlacement::Beside);
    EXPECT(navtools::ChooseMarksPanePlacement(360, 320, 280, 24) == navtools::MarksPanePlacement::Below);
    EXPECT(navtools::ChooseMarksPanePlacement(400, 200, 200, 0) == navtools::MarksPanePlacement::Beside);
    EXPECT(navtools::ChooseMarksPanePlacement(399, 200, 200, 0) == navtools::MarksPanePlacement::Below);
    EXPECT(navtools::ChooseMarksPanePlacement(0, 200, 200, 16) == navtools::MarksPanePlacement::Beside);
    EXPECT(navtools::ChooseMarksPanePlacement(-1, 10, 10, 0) == navtools::MarksPanePlacement::Beside);
    EXPECT(navtools::DecideTouchPlace(false, true, true) == navtools::TouchPlaceDecision::Pass);
    EXPECT(navtools::DecideTouchPlace(true, false, true) == navtools::TouchPlaceDecision::Pass);
    EXPECT(navtools::DecideTouchPlace(true, true, false) == navtools::TouchPlaceDecision::Pass);
    EXPECT(navtools::DecideTouchPlace(true, true, true) == navtools::TouchPlaceDecision::Place);
}

void TestDisplayScale() {
    // SM-S938B: 1080 px em 60 mm (log do OpenCPN) -> ~4,76x o desktop a 96 dpi.
    EXPECT_NEAR(navtools::TouchScaleFromDisplay(1080, 60.0), (1080.0 / 60.0) / (96.0 / 25.4), 1e-9);
    // Tela do desktop a 96 dpi: escala 1. Telas menos densas não encolhem.
    EXPECT_NEAR(navtools::TouchScaleFromDisplay(1920, 1920.0 / (96.0 / 25.4)), 1.0, 1e-9);
    EXPECT_NEAR(navtools::TouchScaleFromDisplay(1024, 400.0), 1.0, 1e-9);
    // Dados ruins voltam a 1; densidade absurda fica no teto.
    EXPECT_NEAR(navtools::TouchScaleFromDisplay(0, 60.0), 1.0, 1e-9);
    EXPECT_NEAR(navtools::TouchScaleFromDisplay(1080, 0.0), 1.0, 1e-9);
    EXPECT_NEAR(navtools::TouchScaleFromDisplay(1080, -5.0), 1.0, 1e-9);
    EXPECT_NEAR(navtools::TouchScaleFromDisplay(1080, std::numeric_limits<double>::quiet_NaN()), 1.0, 1e-9);
    EXPECT_NEAR(navtools::TouchScaleFromDisplay(100000, 10.0), navtools::kMaxTouchScale, 1e-9);

    // Dimensões: a largura atual vale quando a densidade é plausível (3 a 30 px/mm).
    EXPECT_NEAR(navtools::TouchScaleFromDisplayDims(1080, 1963, 60.96), navtools::TouchScaleFromDisplay(1080, 60.96), 1e-9);
    EXPECT_NEAR(navtools::TouchScaleFromDisplayDims(2340, 1080, 128.0), navtools::TouchScaleFromDisplay(2340, 128.0), 1e-9);
    // Paisagem com a largura física de retrato: 2340/60 = 39 px/mm, cai para o lado menor.
    EXPECT_NEAR(navtools::TouchScaleFromDisplayDims(2340, 1080, 60.96), navtools::TouchScaleFromDisplay(1080, 60.96), 1e-9);
    EXPECT_NEAR(navtools::TouchScaleFromDisplayDims(0, 1080, 60.0), 1.0, 1e-9);

    EXPECT(navtools::ScalePx(8, 1.0) == 8);
    EXPECT(navtools::ScalePx(8, 4.76) == 38);
    EXPECT(navtools::ScalePx(1, 0.1) == 1);
    EXPECT(navtools::ScalePx(-8, 2.0) == -16);
    EXPECT(navtools::ScalePx(0, 4.0) == 0);
    EXPECT(navtools::ScalePx(3, std::numeric_limits<double>::quiet_NaN()) == 3);
    EXPECT_NEAR(navtools::ScalePxF(2.f, 2.5), 5.0, 1e-6);

    // Rótulos: a mesma separação do desktop, em tamanho de tela do aparelho.
    const navtools::LabelExtent one = navtools::EstimateLabelExtent("0.23 NM");
    const navtools::LabelExtent four = navtools::EstimateLabelExtent("0.23 NM", 4.0);
    EXPECT_NEAR(four.width, one.width * 4.0, 1e-9);
    EXPECT_NEAR(four.height, one.height * 4.0, 1e-9);
    EXPECT_NEAR(navtools::EstimateLabelExtent("0.23 NM", -1.0).width, one.width, 1e-9);
    const navtools::HitThresholds hit = navtools::ScaledHit(4.0);
    EXPECT_NEAR(hit.ruler_px, 32.0, 1e-9);
    EXPECT_NEAR(hit.center_px, 56.0, 1e-9);
    EXPECT_NEAR(navtools::ScaledHit(0.0).ring_px, navtools::kDefaultHit.ring_px, 1e-9);

    // Painel embaixo: largura toda, no máximo metade da altura, preso na base.
    const navtools::PxRect phone{0, 120, 1080, 1840};
    const navtools::PxRect tall = navtools::BottomSheetRect(phone, 3000, 0.5, 400);
    EXPECT(tall.x == 0 && tall.width == 1080 && tall.height == 920 && tall.Bottom() == phone.Bottom());
    const navtools::PxRect small = navtools::BottomSheetRect(phone, 200, 0.5, 400);
    EXPECT(small.height == 400 && small.Bottom() == phone.Bottom());
    const navtools::PxRect fits = navtools::BottomSheetRect(phone, 700, 0.5, 400);
    EXPECT(fits.height == 700 && fits.y == phone.Bottom() - 700);
    const navtools::PxRect landscape{0, 100, 2200, 980};
    const navtools::PxRect side = navtools::BottomSheetRect(landscape, 3000, 0.5, 600);
    EXPECT(side.width == 2200 && side.height == 490);
    EXPECT(navtools::BottomSheetRect(navtools::PxRect{0, 0, 0, 0}, 100, 0.5, 10).width == 0);
}

int RunPencilTests();

void TestTouchSizes() {
    // SM-S938B: 1080 px em 60,96 mm = 17,7165 px/mm.
    const double s25 = navtools::TouchScaleFromDisplay(1080, 60.96);
    const double px_per_mm = 1080.0 / 60.96;
    EXPECT_NEAR(navtools::TouchPx(1.0, s25), px_per_mm, 1e-9);
    EXPECT_NEAR(navtools::TouchPx(1.0, 1.0), 96.0 / 25.4, 1e-9);
    EXPECT_NEAR(navtools::TouchPx(-3.0, s25), 0.0, 1e-9);
    EXPECT_NEAR(navtools::TouchPx(2.0, std::numeric_limits<double>::quiet_NaN()), 2.0 * 96.0 / 25.4, 1e-9);
    EXPECT(navtools::TouchPxInt(0.0, s25) == 0);
    EXPECT(navtools::TouchPxInt(0.01, 1.0) == 1);

    // Dedo: reta e circunferência a 4,5 mm, cruz a 6 mm no aparelho.
    const navtools::HitThresholds touch = navtools::TouchHit(s25);
    EXPECT_NEAR(touch.ruler_px, 4.5 * px_per_mm, 1e-6);
    EXPECT_NEAR(touch.ring_px, 4.5 * px_per_mm, 1e-6);
    EXPECT_NEAR(touch.center_px, 6.0 * px_per_mm, 1e-6);
    EXPECT(touch.ruler_px > navtools::ScaledHit(s25).ruler_px);
    // Nunca menos que as do desktop escaladas.
    const navtools::HitThresholds desk = navtools::TouchHit(1.0);
    EXPECT(desk.ruler_px >= navtools::kDefaultHit.ruler_px);
    EXPECT(desk.center_px >= navtools::kDefaultHit.center_px);

    // Controles do painel no aparelho.
    const navtools::TouchSizes sizes = navtools::TouchSizesFor(s25);
    EXPECT(sizes.check == static_cast<int>(std::lround(5.0 * px_per_mm)));
    EXPECT(sizes.button == static_cast<int>(std::lround(9.0 * px_per_mm)));
    EXPECT(sizes.scroll_bar == static_cast<int>(std::lround(8.0 * px_per_mm)));
    EXPECT(sizes.field == static_cast<int>(std::lround(18.0 * px_per_mm)));
    // Campo com − e + cabe na largura do telefone em retrato.
    EXPECT(sizes.field + 2 * sizes.button + 8 < 1080 / 2 + 200);
    const std::string sheet = navtools::TouchStyleSheet(sizes);
    EXPECT(sheet.find("QCheckBox::indicator { width: " + std::to_string(sizes.check) + "px; height: " +
                      std::to_string(sizes.check) + "px; }") != std::string::npos);
    EXPECT(sheet.find("QPushButton { min-height: " + std::to_string(sizes.button) + "px; }") != std::string::npos);
    EXPECT(sheet.find("QScrollBar:vertical { width: " + std::to_string(sizes.scroll_bar) + "px; }") != std::string::npos);
}

void TestRepeatGuard() {
    // Log do SM-S938B: a mesma caixa mudou em 0, 206, 347 e 540 ms. Só a
    // primeira vale, porque a janela anda com cada repetição.
    navtools::RepeatGuard guard;
    const std::uintptr_t box = 0x1000;
    EXPECT(!navtools::IsRepeatedTap(guard, box, 47945));
    EXPECT(navtools::IsRepeatedTap(guard, box, 48151));
    EXPECT(navtools::IsRepeatedTap(guard, box, 48292));
    EXPECT(navtools::IsRepeatedTap(guard, box, 48485));
    // Toque novo depois de uma pausa vale de novo.
    EXPECT(!navtools::IsRepeatedTap(guard, box, 49500));
    // Outro controle logo em seguida não é repetição.
    const std::uintptr_t button = 0x2000;
    EXPECT(!navtools::IsRepeatedTap(guard, button, 49600));
    EXPECT(!navtools::IsRepeatedTap(guard, box, 49700));
    // Sem controle conhecido, nada é descartado; relógio que volta também não.
    navtools::RepeatGuard other;
    EXPECT(!navtools::IsRepeatedTap(other, 0, 10));
    EXPECT(!navtools::IsRepeatedTap(other, 0, 20));
    EXPECT(!navtools::IsRepeatedTap(other, box, 1000));
    EXPECT(!navtools::IsRepeatedTap(other, box, 900));
    // Log da 1.0.16: dois toques de propósito a 422 ms valem os dois; uma
    // rajada a 339 e 175 ms conta como um toque.
    navtools::RepeatGuard taps;
    EXPECT(!navtools::IsRepeatedTap(taps, button, 47147));
    EXPECT(!navtools::IsRepeatedTap(taps, button, 47569));
    EXPECT(!navtools::IsRepeatedTap(taps, button, 78118));
    EXPECT(navtools::IsRepeatedTap(taps, button, 78457));
    EXPECT(navtools::IsRepeatedTap(taps, button, 78632));
    // Janela exata: 350 ms já é toque novo.
    navtools::RepeatGuard edge;
    EXPECT(!navtools::IsRepeatedTap(edge, box, 0));
    EXPECT(!navtools::IsRepeatedTap(edge, box, navtools::kTouchRepeatWindowMs));
}

void TestModeButtonFaces() {
    using navtools::ModeButtonFace;
    using navtools::ModeModifiers;
    using navtools::ModeSubtitle;
    using navtools::PanelMode;
    const ModeModifiers none;
    // Sem tecla: o ícone e a legenda seguem o modo gravado.
    EXPECT(std::strcmp(ModeButtonFace(PanelMode::Snap, true, none).icon, "snap_on") == 0);
    EXPECT(ModeButtonFace(PanelMode::Snap, true, none).subtitle == ModeSubtitle::Snap);
    EXPECT(std::strcmp(ModeButtonFace(PanelMode::Snap, false, none).icon, "snap_off") == 0);
    EXPECT(ModeButtonFace(PanelMode::Snap, false, none).subtitle == ModeSubtitle::Free);
    EXPECT(std::strcmp(ModeButtonFace(PanelMode::Lock, false, none).icon, "lock_off") == 0);
    EXPECT(ModeButtonFace(PanelMode::Lock, false, none).subtitle == ModeSubtitle::Unlocked);
    EXPECT(ModeButtonFace(PanelMode::Lock, true, none).subtitle == ModeSubtitle::Locked);
    EXPECT(std::strcmp(ModeButtonFace(PanelMode::Together, true, none).icon, "together_on") == 0);
    EXPECT(ModeButtonFace(PanelMode::Together, false, none).subtitle == ModeSubtitle::Separate);
    EXPECT(std::strcmp(ModeButtonFace(PanelMode::Adjust, false, none).icon, "adjust_off") == 0);
    EXPECT(ModeButtonFace(PanelMode::Adjust, false, none).subtitle == ModeSubtitle::Move);
    EXPECT(std::strcmp(ModeButtonFace(PanelMode::Cent, true, none).icon, "cent_on") == 0);
    EXPECT(std::strcmp(ModeButtonFace(PanelMode::Cent, false, none).icon, "cent_off") == 0);
    EXPECT(ModeButtonFace(PanelMode::Cent, false, none).subtitle == ModeSubtitle::OffCent);

    // Cada tecla força só o seu modo.
    ModeModifiers shift;
    shift.shift = true;
    EXPECT(std::strcmp(ModeButtonFace(PanelMode::Snap, false, shift).icon, "snap_on") == 0);
    EXPECT(ModeButtonFace(PanelMode::Snap, false, shift).on);
    EXPECT(!ModeButtonFace(PanelMode::Lock, false, shift).on);
    EXPECT(!ModeButtonFace(PanelMode::Adjust, false, shift).on);
    ModeModifiers ctrl;
    ctrl.ctrl = true;
    EXPECT(std::strcmp(ModeButtonFace(PanelMode::Lock, false, ctrl).icon, "lock_on") == 0);
    EXPECT(ModeButtonFace(PanelMode::Lock, false, ctrl).subtitle == ModeSubtitle::Locked);
    EXPECT(!ModeButtonFace(PanelMode::Snap, false, ctrl).on);
    ModeModifiers alt;
    alt.alt = true;
    EXPECT(std::strcmp(ModeButtonFace(PanelMode::Adjust, false, alt).icon, "adjust_on") == 0);
    EXPECT(ModeButtonFace(PanelMode::Adjust, false, alt).subtitle == ModeSubtitle::Adjust);

    // Duas teclas: cada botão segue a sua. Together e CENT não têm tecla.
    ModeModifiers two;
    two.shift = true;
    two.alt = true;
    EXPECT(ModeButtonFace(PanelMode::Snap, false, two).on);
    EXPECT(ModeButtonFace(PanelMode::Adjust, false, two).on);
    EXPECT(!ModeButtonFace(PanelMode::Lock, false, two).on);
    ModeModifiers all;
    all.shift = all.ctrl = all.alt = true;
    EXPECT(!ModeButtonFace(PanelMode::Together, false, all).on);
    EXPECT(!ModeButtonFace(PanelMode::Cent, false, all).on);

    // Trava que expira com Ctrl preso continua lock_on até soltar.
    EXPECT(std::strcmp(ModeButtonFace(PanelMode::Lock, false, ctrl).icon, "lock_on") == 0);
    EXPECT(std::strcmp(ModeButtonFace(PanelMode::Lock, false, none).icon, "lock_off") == 0);
    // Modo gravado ligado não desliga com a tecla.
    EXPECT(ModeButtonFace(PanelMode::Snap, true, shift).on);

    EXPECT(navtools::FaceDependsOnModifiers(PanelMode::Snap));
    EXPECT(navtools::FaceDependsOnModifiers(PanelMode::Lock));
    EXPECT(navtools::FaceDependsOnModifiers(PanelMode::Adjust));
    EXPECT(!navtools::FaceDependsOnModifiers(PanelMode::Together));
    EXPECT(!navtools::FaceDependsOnModifiers(PanelMode::Cent));
    EXPECT(shift != none);
    EXPECT(none == ModeModifiers());
}

int main() {
    TestLabelTextureOrientation();
    TestAngles();
    TestRhumbAndGeodesic();
    TestDatelineSplit();
    TestClippingAndHit();
    TestScreenDirectionAndOverlay();
    TestKeepTogether();
    TestCoupledLabels();
    TestCoupledPersistence();
    TestSnap();
    TestSnapHoldsAtZoomOut();
    TestRulerDirectionStableAtZoom();
    TestPointerDragModes();
    TestFlexibleDecimal();
    TestDecimalKeystroke();
    TestChartLock();
    TestCenterErbl();
    TestDialogAndShipCentre();
    TestModeButtonAndErblIcon();
    TestRoundedIconCorners();
    TestDisplayedDecimalPoint();
    TestTouchLayout();
    TestDisplayScale();
    TestTouchSizes();
    TestRepeatGuard();
    TestModeButtonFaces();
    const int pencil_failed = RunPencilTests();
    std::cout << "navtools geometria: " << g_passed << " passaram, " << g_failed << " falharam\n";
    return g_failed + pencil_failed == 0 ? 0 : 1;
}
