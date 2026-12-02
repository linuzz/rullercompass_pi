#include "label_texture.h"
#include "nav_geometry.h"

#include <cmath>
#include <iostream>
#include <limits>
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

}  // namespace

int main() {
    TestLabelTextureOrientation();
    TestAngles();
    TestRhumbAndGeodesic();
    TestDatelineSplit();
    TestClippingAndHit();
    TestScreenDirectionAndOverlay();
    std::cout << "navtools geometria: " << g_passed << " passaram, " << g_failed << " falharam\n";
    return g_failed == 0 ? 0 : 1;
}
