#include "nav_geometry.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>

namespace navtools {
namespace {

constexpr double kMercatorLimitDeg = 85.05112878;

double Radians(double degrees) { return degrees * kPi / 180.0; }
double Degrees(double radians) { return radians * 180.0 / kPi; }

double MercatorNorthing(double lat_deg) {
    double lat = Radians(std::clamp(lat_deg, -kMercatorLimitDeg, kMercatorLimitDeg));
    return std::log(std::tan(kPi / 4.0 + lat / 2.0));
}

bool LiangBarsky(double origin, double delta, double min_bound, double max_bound, double& t0, double& t1) {
    if (std::abs(delta) < 1e-15) {
        return origin >= min_bound && origin <= max_bound;
    }
    double ta = (min_bound - origin) / delta;
    double tb = (max_bound - origin) / delta;
    if (ta > tb) {
        std::swap(ta, tb);
    }
    t0 = std::max(t0, ta);
    t1 = std::min(t1, tb);
    return t0 <= t1;
}

std::ostringstream EnglishNumberStream() {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    return out;
}

std::string FormatDegrees(double rounded) {
    std::ostringstream out = EnglishNumberStream();
    out << std::fixed << std::setprecision(1) << std::setw(5) << std::setfill('0') << rounded;
    return out.str();
}

}  // namespace

double NormalizeBearing(double degrees) {
    if (!std::isfinite(degrees)) {
        return 0.0;
    }
    double wrapped = std::fmod(degrees, 360.0);
    if (wrapped < 0.0) {
        wrapped += 360.0;
    }
    if (wrapped >= 360.0) {
        wrapped = 0.0;
    }
    return wrapped == 0.0 ? 0.0 : wrapped;
}

double ReciprocalBearing(double degrees) {
    return NormalizeBearing(NormalizeBearing(degrees) + 180.0);
}

double NormalizeLongitude(double degrees) {
    if (!std::isfinite(degrees)) {
        return 0.0;
    }
    double shifted = std::fmod(degrees + 180.0, 360.0);
    if (shifted < 0.0) {
        shifted += 360.0;
    }
    double lon = shifted - 180.0;
    return lon == 0.0 ? 0.0 : lon;
}

double RoundedBearingTenth(double degrees) {
    double bearing = NormalizeBearing(degrees);
    double rounded = std::round(bearing * 10.0) / 10.0;
    if (rounded >= 360.0 || rounded < 0.0) {
        return 0.0;
    }
    return rounded;
}

std::string FormatBearingPair(double bearing_deg) {
    double bearing = RoundedBearingTenth(bearing_deg);
    double reciprocal = RoundedBearingTenth(bearing + 180.0);
    return FormatDegrees(bearing) + "\u00B0 / " + FormatDegrees(reciprocal) + "\u00B0";
}

std::string FormatRadiusNm(double radius_nm) {
    if (!std::isfinite(radius_nm)) {
        radius_nm = 0.0;
    }
    double rounded = std::round(std::abs(radius_nm) * 100.0) / 100.0;
    int cents = static_cast<int>(std::round(rounded * 100.0));
    std::ostringstream out = EnglishNumberStream();
    if (cents % 100 == 0) {
        out << (cents / 100);
    } else if (cents % 10 == 0) {
        out << std::fixed << std::setprecision(1) << rounded;
    } else {
        out << std::fixed << std::setprecision(2) << rounded;
    }
    out << " NM";
    return out.str();
}

LatLon GeodesicDestination(LatLon from, double bearing_deg, double distance_nm) {
    if (!std::isfinite(from.lat) || !std::isfinite(from.lon)) {
        return {};
    }
    if (!std::isfinite(distance_nm) || distance_nm < 0.0) {
        distance_nm = 0.0;
    }
    const double max_nm = kEarthRadiusNm * kPi;
    distance_nm = std::min(distance_nm, max_nm);

    const double delta = distance_nm / kEarthRadiusNm;
    const double theta = Radians(NormalizeBearing(bearing_deg));
    const double lat1 = Radians(from.lat);
    const double lon1 = Radians(from.lon);
    const double sin_lat1 = std::sin(lat1);
    const double cos_lat1 = std::cos(lat1);
    const double sin_d = std::sin(delta);
    const double cos_d = std::cos(delta);
    const double lat2 = std::asin(std::clamp(sin_lat1 * cos_d + cos_lat1 * sin_d * std::cos(theta), -1.0, 1.0));
    const double y = std::sin(theta) * sin_d * cos_lat1;
    const double x = cos_d - sin_lat1 * std::sin(lat2);
    const double lon2 = lon1 + std::atan2(y, x);
    return {Degrees(lat2), NormalizeLongitude(Degrees(lon2))};
}

double GeodesicDistanceNm(LatLon from, LatLon to) {
    if (!std::isfinite(from.lat) || !std::isfinite(from.lon) || !std::isfinite(to.lat) || !std::isfinite(to.lon)) {
        return 0.0;
    }
    const double lat1 = Radians(from.lat);
    const double lat2 = Radians(to.lat);
    const double dlat = lat2 - lat1;
    const double dlon = Radians(NormalizeLongitude(to.lon - from.lon));
    const double h = std::sin(dlat / 2.0) * std::sin(dlat / 2.0) +
                     std::cos(lat1) * std::cos(lat2) * std::sin(dlon / 2.0) * std::sin(dlon / 2.0);
    const double c = 2.0 * std::atan2(std::sqrt(std::clamp(h, 0.0, 1.0)), std::sqrt(std::clamp(1.0 - h, 0.0, 1.0)));
    return c * kEarthRadiusNm;
}

LatLon RhumbDestination(LatLon from, double bearing_deg, double distance_nm) {
    if (!std::isfinite(from.lat) || !std::isfinite(from.lon)) {
        return {};
    }
    if (!std::isfinite(distance_nm) || distance_nm < 0.0) {
        distance_nm = 0.0;
    }
    const double bearing = Radians(NormalizeBearing(bearing_deg));
    const double lat1 = Radians(std::clamp(from.lat, -89.9, 89.9));
    const double lon1 = Radians(from.lon);
    const double delta = distance_nm / kEarthRadiusNm;
    double lat2 = lat1 + delta * std::cos(bearing);
    const double limit = Radians(89.9);
    lat2 = std::clamp(lat2, -limit, limit);

    const double dpsi = std::log(std::tan(kPi / 4.0 + lat2 / 2.0) / std::tan(kPi / 4.0 + lat1 / 2.0));
    const double q = std::abs(dpsi) > 1e-12 ? (lat2 - lat1) / dpsi : std::cos(lat1);
    const double dlon = std::abs(q) > 1e-12 ? delta * std::sin(bearing) / q : 0.0;
    return {Degrees(lat2), NormalizeLongitude(Degrees(lon1 + dlon))};
}

std::vector<LatLon> GeodesicCircle(LatLon center, double radius_nm, int segments) {
    std::vector<LatLon> points;
    if (!std::isfinite(radius_nm) || radius_nm <= 0.0) {
        return points;
    }
    segments = std::clamp(segments, 12, 720);
    points.reserve(static_cast<size_t>(segments));
    for (int i = 0; i < segments; ++i) {
        const double bearing = (360.0 * static_cast<double>(i)) / static_cast<double>(segments);
        points.push_back(GeodesicDestination(center, bearing, radius_nm));
    }
    return points;
}

std::vector<std::vector<LatLon>> SplitRingOnDateline(const std::vector<LatLon>& ring) {
    std::vector<std::vector<LatLon>> chains;
    if (ring.empty()) {
        return chains;
    }
    auto crosses = [](LatLon a, LatLon b) { return std::abs(b.lon - a.lon) > 180.0; };

    std::vector<LatLon> current;
    current.push_back(ring.front());
    for (size_t i = 1; i < ring.size(); ++i) {
        if (crosses(ring[i - 1], ring[i])) {
            if (current.size() >= 2) {
                chains.push_back(current);
            }
            current.clear();
        }
        current.push_back(ring[i]);
    }
    const bool close_crosses = ring.size() > 1 && crosses(ring.back(), ring.front());
    if (close_crosses) {
        if (current.size() >= 2) {
            chains.push_back(std::move(current));
        }
    } else if (current.size() >= 2) {
        chains.push_back(std::move(current));
    }
    return chains;
}

Vec2 ScreenDirectionFromTrueBearing(double bearing_deg, double rotation_rad) {
    const double theta = Radians(NormalizeBearing(bearing_deg));
    const double east = std::sin(theta);
    const double north = std::cos(theta);
    const double c = std::cos(rotation_rad);
    const double s = std::sin(rotation_rad);
    const double east_rot = east * c + north * s;
    const double north_rot = north * c - east * s;
    Vec2 direction{east_rot, -north_rot};
    const double length = std::hypot(direction.x, direction.y);
    if (length < 1e-12) {
        return {0.0, -1.0};
    }
    return direction * (1.0 / length);
}

bool TrueBearingFromScreenPoint(Vec2 anchor_px, Vec2 pointer_px, double rotation_rad, double& out_bearing_deg, double min_px) {
    if (!std::isfinite(anchor_px.x) || !std::isfinite(anchor_px.y) || !std::isfinite(pointer_px.x) ||
        !std::isfinite(pointer_px.y) || !std::isfinite(rotation_rad)) {
        return false;
    }
    const double dx = pointer_px.x - anchor_px.x;
    const double dy = pointer_px.y - anchor_px.y;
    const double distance = std::hypot(dx, dy);
    const double limit = std::isfinite(min_px) && min_px > 0.0 ? min_px : 0.0;
    if (distance < limit || distance < 1e-9) {
        return false;
    }
    const double c = std::cos(rotation_rad);
    const double s = std::sin(rotation_rad);
    const double east = dx * c + dy * s;
    const double north = dx * s - dy * c;
    out_bearing_deg = NormalizeBearing(Degrees(std::atan2(east, north)));
    return true;
}

namespace {

double SignedBearingDelta(double from_deg, double to_deg) {
    double delta = NormalizeBearing(to_deg) - NormalizeBearing(from_deg);
    if (delta > 180.0) {
        delta -= 360.0;
    } else if (delta <= -180.0) {
        delta += 360.0;
    }
    return delta;
}

}  // namespace

double BearingAfterLineDrag(double previous_bearing_deg, Vec2 anchor_px, Vec2 pointer_px, double rotation_rad, double min_px) {
    const double previous = NormalizeBearing(previous_bearing_deg);
    double candidate = 0.0;
    if (!TrueBearingFromScreenPoint(anchor_px, pointer_px, rotation_rad, candidate, min_px)) {
        return previous;
    }
    const double reciprocal = NormalizeBearing(candidate + 180.0);
    if (std::abs(SignedBearingDelta(previous, reciprocal)) < std::abs(SignedBearingDelta(previous, candidate))) {
        return reciprocal;
    }
    return candidate;
}

bool ClipInfiniteLine(Vec2 point, Vec2 direction, RectD rect, Vec2& out_a, Vec2& out_b) {
    const double length = std::hypot(direction.x, direction.y);
    if (length < 1e-15 || !(rect.xmax > rect.xmin) || !(rect.ymax > rect.ymin)) {
        return false;
    }
    const Vec2 step = direction * (1.0 / length);
    double t0 = -std::numeric_limits<double>::infinity();
    double t1 = std::numeric_limits<double>::infinity();
    if (!LiangBarsky(point.x, step.x, rect.xmin, rect.xmax, t0, t1)) {
        return false;
    }
    if (!LiangBarsky(point.y, step.y, rect.ymin, rect.ymax, t0, t1)) {
        return false;
    }
    if (!(t1 > t0)) {
        return false;
    }
    out_a = point + step * t0;
    out_b = point + step * t1;
    return true;
}

bool ClipSegmentToRect(Vec2 a, Vec2 b, RectD rect, Vec2& out_a, Vec2& out_b) {
    if (!(rect.xmax > rect.xmin) || !(rect.ymax > rect.ymin)) {
        return false;
    }
    const Vec2 delta = b - a;
    double t0 = 0.0;
    double t1 = 1.0;
    if (!LiangBarsky(a.x, delta.x, rect.xmin, rect.xmax, t0, t1)) {
        return false;
    }
    if (!LiangBarsky(a.y, delta.y, rect.ymin, rect.ymax, t0, t1)) {
        return false;
    }
    out_a = a + delta * t0;
    out_b = a + delta * t1;
    return true;
}

double DistancePointToSegment(Vec2 point, Vec2 a, Vec2 b) {
    const double dx = b.x - a.x;
    const double dy = b.y - a.y;
    const double len2 = dx * dx + dy * dy;
    if (len2 < 1e-12) {
        return std::hypot(point.x - a.x, point.y - a.y);
    }
    double t = ((point.x - a.x) * dx + (point.y - a.y) * dy) / len2;
    t = std::clamp(t, 0.0, 1.0);
    return std::hypot(point.x - (a.x + t * dx), point.y - (a.y + t * dy));
}

double DistancePointToPolylines(Vec2 point, const std::vector<ScreenPolyline>& lines) {
    double best = std::numeric_limits<double>::infinity();
    for (const ScreenPolyline& line : lines) {
        for (size_t i = 1; i < line.points.size(); ++i) {
            best = std::min(best, DistancePointToSegment(point, line.points[i - 1], line.points[i]));
        }
    }
    return best;
}

std::vector<std::vector<Vec2>> SplitOnScreenJump(const std::vector<Vec2>& points, double max_jump_px) {
    std::vector<std::vector<Vec2>> pieces;
    if (points.empty() || !(max_jump_px > 0.0)) {
        return pieces;
    }
    std::vector<Vec2> current;
    current.push_back(points.front());
    for (size_t i = 1; i < points.size(); ++i) {
        const double jump = std::hypot(points[i].x - points[i - 1].x, points[i].y - points[i - 1].y);
        if (jump > max_jump_px) {
            if (current.size() >= 2) {
                pieces.push_back(current);
            }
            current.clear();
        }
        current.push_back(points[i]);
    }
    if (current.size() >= 2) {
        pieces.push_back(std::move(current));
    }
    return pieces;
}

std::vector<ScreenPolyline> ClipPolyline(const std::vector<Vec2>& points, RectD rect, bool closed) {
    std::vector<ScreenPolyline> clipped;
    if (points.size() < 2) {
        return clipped;
    }
    auto consume = [&](Vec2 a, Vec2 b) {
        Vec2 ca;
        Vec2 cb;
        if (!ClipSegmentToRect(a, b, rect, ca, cb)) {
            return;
        }
        if (!clipped.empty()) {
            const Vec2& last = clipped.back().points.back();
            if (std::hypot(last.x - ca.x, last.y - ca.y) <= 0.75) {
                clipped.back().points.push_back(cb);
                return;
            }
        }
        clipped.push_back(ScreenPolyline{{ca, cb}});
    };
    for (size_t i = 1; i < points.size(); ++i) {
        consume(points[i - 1], points[i]);
    }
    if (closed) {
        consume(points.back(), points.front());
    }
    return clipped;
}

Vec2 RulerLabelPoint(Vec2 a, Vec2 b, double offset_px, RectD rect) {
    const Vec2 mid{(a.x + b.x) * 0.5, (a.y + b.y) * 0.5};
    const Vec2 delta = b - a;
    const double length = std::hypot(delta.x, delta.y);
    Vec2 placed = mid;
    if (length >= 1e-6) {
        const Vec2 normal{-delta.y / length, delta.x / length};
        const Vec2 primary = mid + normal * offset_px;
        const Vec2 flipped = mid - normal * offset_px;
        placed = rect.Contains(primary) || !rect.Contains(flipped) ? primary : flipped;
    }
    const double margin = 4.0;
    if (rect.Width() > margin * 2.0 && rect.Height() > margin * 2.0) {
        placed.x = std::clamp(placed.x, rect.xmin + margin, rect.xmax - margin);
        placed.y = std::clamp(placed.y, rect.ymin + margin, rect.ymax - margin);
    }
    return placed;
}

LabelExtent EstimateLabelExtent(const std::string& text, double scale) {
    LabelExtent extent;
    if (text.empty()) {
        return extent;
    }
    int glyphs = 0;
    for (size_t i = 0; i < text.size();) {
        const auto lead = static_cast<unsigned char>(text[i]);
        size_t bytes = 1;
        if ((lead & 0x80) == 0) {
            bytes = 1;
        } else if ((lead & 0xE0) == 0xC0) {
            bytes = 2;
        } else if ((lead & 0xF0) == 0xE0) {
            bytes = 3;
        } else if ((lead & 0xF8) == 0xF0) {
            bytes = 4;
        }
        if (i + bytes > text.size()) {
            bytes = 1;
        }
        ++glyphs;
        i += bytes;
    }
    // 9 px por glifo e 12 px de borda cobrem a caixinha real (texto + 6 px de
    // padding) de "233.0° / 053.0°" e de "0.23 NM" no Dialog de 9–10 px.
    const double s = std::isfinite(scale) && scale > 0.0 ? scale : 1.0;
    extent.width = (static_cast<double>(glyphs) * 9.0 + 12.0) * s;
    extent.height = 28.0 * s;
    return extent;
}

bool LabelBoxesOverlap(Vec2 origin_a, LabelExtent extent_a, Vec2 origin_b, LabelExtent extent_b, double gap_px) {
    if (!(extent_a.width > 0.0) || !(extent_a.height > 0.0) || !(extent_b.width > 0.0) || !(extent_b.height > 0.0)) {
        return false;
    }
    const double gap = std::max(0.0, gap_px);
    const bool separated_x = origin_a.x + extent_a.width + gap <= origin_b.x || origin_b.x + extent_b.width + gap <= origin_a.x;
    const bool separated_y = origin_a.y + extent_a.height + gap <= origin_b.y || origin_b.y + extent_b.height + gap <= origin_a.y;
    return !separated_x && !separated_y;
}

namespace {

Vec2 ClampLabelOrigin(Vec2 origin, LabelExtent extent, RectD rect, double scale) {
    const double kMargin = 4.0 * scale;
    const double room_x = rect.Width() - extent.width - kMargin * 2.0;
    const double room_y = rect.Height() - extent.height - kMargin * 2.0;
    if (!(room_x > 0.0) || !(room_y > 0.0)) {
        if (rect.Width() > kMargin * 2.0 && rect.Height() > kMargin * 2.0) {
            origin.x = std::clamp(origin.x, rect.xmin + kMargin, rect.xmax - kMargin);
            origin.y = std::clamp(origin.y, rect.ymin + kMargin, rect.ymax - kMargin);
        }
        return origin;
    }
    origin.x = std::clamp(origin.x, rect.xmin + kMargin, rect.xmax - kMargin - extent.width);
    origin.y = std::clamp(origin.y, rect.ymin + kMargin, rect.ymax - kMargin - extent.height);
    return origin;
}

// A marcação ("233.0° / 053.0°") e o raio ("0.23 NM") nascem perto do mesmo
// ponto quando a régua passa pelo centro do compasso. Empurra a marcação ao
// longo da normal da linha; o raio fica ao lado da cruz.
void SeparateSharedLabels(OverlayModel& model, RectD bounds, double scale) {
    const LabelExtent ruler_ext = EstimateLabelExtent(model.ruler_label, scale);
    const LabelExtent compass_ext = EstimateLabelExtent(model.compass_label, scale);
    if (!(ruler_ext.width > 0.0) || !(compass_ext.width > 0.0)) {
        return;
    }
    const double kGap = 6.0 * scale;
    if (!LabelBoxesOverlap(model.ruler_label_px, ruler_ext, model.compass_label_px, compass_ext, kGap)) {
        return;
    }

    const Vec2 delta = model.ruler_b - model.ruler_a;
    const double length = std::hypot(delta.x, delta.y);
    Vec2 along{1.0, 0.0};
    Vec2 normal{0.0, -1.0};
    if (length >= 1e-6) {
        along = delta * (1.0 / length);
        normal = {-along.y, along.x};
    }
    const Vec2 compass_mid =
        model.compass_label_px + Vec2{compass_ext.width * 0.5, compass_ext.height * 0.5};
    const Vec2 ruler_mid = model.ruler_label_px + Vec2{ruler_ext.width * 0.5, ruler_ext.height * 0.5};
    const Vec2 from_compass = ruler_mid - compass_mid;
    const double normal_dot = from_compass.x * normal.x + from_compass.y * normal.y;
    const double along_dot = from_compass.x * along.x + from_compass.y * along.y;
    const Vec2 normal_away = normal_dot >= 0.0 ? normal : normal * -1.0;
    const Vec2 along_away = along_dot >= 0.0 ? along : along * -1.0;
    const Vec2 start = model.ruler_label_px;

    auto clear_of_compass = [&](Vec2 origin) {
        return !LabelBoxesOverlap(origin, ruler_ext, model.compass_label_px, compass_ext, kGap);
    };
    auto slide = [&](Vec2 direction) {
        Vec2 previous = start;
        for (int step = 1; step <= 80; ++step) {
            const Vec2 candidate = ClampLabelOrigin(start + direction * (4.0 * scale * static_cast<double>(step)), ruler_ext, bounds, scale);
            if (step > 1 && std::hypot(candidate.x - previous.x, candidate.y - previous.y) < 0.25) {
                return false;
            }
            previous = candidate;
            if (clear_of_compass(candidate)) {
                model.ruler_label_px = candidate;
                return true;
            }
        }
        return false;
    };

    if (slide(normal_away) || slide(normal_away * -1.0) || slide(along_away) || slide(along_away * -1.0)) {
        return;
    }

    const Vec2 pushed = ClampLabelOrigin(
        model.compass_center + Vec2{-12.0 * scale - compass_ext.width, -10.0 * scale - compass_ext.height}, compass_ext, bounds,
        scale);
    if (!LabelBoxesOverlap(model.ruler_label_px, ruler_ext, pushed, compass_ext, kGap)) {
        model.compass_label_px = pushed;
    }
}

}  // namespace

double PixelSpanToNm(double pixels, double view_scale_ppm) {
    if (!(view_scale_ppm > 0.0) || !std::isfinite(pixels)) {
        return 0.0;
    }
    return (pixels / view_scale_ppm) / kMetersPerNauticalMile;
}

double ViewportDiagonalNm(const ViewFrame& view) {
    return PixelSpanToNm(std::hypot(view.bounds.Width(), view.bounds.Height()), view.view_scale_ppm);
}

OverlayModel BuildOverlay(const ToolState& tools, const ViewFrame& view, const Projector& project, int circle_segments) {
    OverlayModel model;
    const double ui = std::isfinite(view.ui_scale) && view.ui_scale > 0.0 ? view.ui_scale : 1.0;
    if (!project) {
        return model;
    }

    if (tools.ruler_enabled) {
        const double bearing = NormalizeBearing(tools.ruler_bearing_deg);
        const Vec2 anchor_px = project(tools.ruler_anchor);
        const Vec2 direction = ScreenDirectionFromTrueBearing(bearing, view.rotation_rad);
        Vec2 a;
        Vec2 b;
        if (ClipInfiniteLine(anchor_px, direction, view.bounds, a, b)) {
            model.ruler_visible = true;
            model.ruler_a = a;
            model.ruler_b = b;
            model.ruler_label_px = RulerLabelPoint(a, b, 14.0 * ui, view.bounds);
            model.ruler_label = FormatBearingPair(bearing);
        }
    }

    if (tools.compass_enabled && std::isfinite(tools.compass_radius_nm) && tools.compass_radius_nm >= 0.01) {
        const std::vector<LatLon> circle = GeodesicCircle(tools.compass_center, tools.compass_radius_nm, circle_segments);
        const std::vector<std::vector<LatLon>> geo_chains = SplitRingOnDateline(circle);
        const bool single_chain = geo_chains.size() == 1;
        const double jump = std::max(std::hypot(view.bounds.Width(), view.bounds.Height()) * 1.5, 400.0);
        for (const std::vector<LatLon>& chain : geo_chains) {
            std::vector<Vec2> projected;
            projected.reserve(chain.size());
            for (const LatLon& point : chain) {
                projected.push_back(project(point));
            }
            const std::vector<std::vector<Vec2>> pieces = SplitOnScreenJump(projected, jump);
            for (const std::vector<Vec2>& piece : pieces) {
                const bool closed = single_chain && piece.size() == projected.size();
                std::vector<ScreenPolyline> clipped = ClipPolyline(piece, view.bounds, closed);
                for (ScreenPolyline& part : clipped) {
                    if (part.points.size() >= 2) {
                        model.compass_parts.push_back(std::move(part));
                    }
                }
            }
        }

        const Vec2 center_px = project(tools.compass_center);
        const LatLon north = GeodesicDestination(tools.compass_center, 0.0, tools.compass_radius_nm);
        Vec2 arm_a;
        Vec2 arm_b;
        if (ClipSegmentToRect(center_px, project(north), view.bounds, arm_a, arm_b)) {
            model.compass_parts.push_back(ScreenPolyline{{arm_a, arm_b}});
        }
        model.compass_center = center_px;
        model.compass_center_on_screen = view.bounds.Contains(center_px);
        model.compass_label = FormatRadiusNm(tools.compass_radius_nm);
        if (model.compass_center_on_screen) {
            model.compass_label_px = {center_px.x + 12.0 * ui, center_px.y + 10.0 * ui};
        } else if (!model.compass_parts.empty() && !model.compass_parts.front().points.empty()) {
            model.compass_label_px = model.compass_parts.front().points.front();
        }
        if (view.bounds.Width() > 8.0 * ui && view.bounds.Height() > 8.0 * ui) {
            model.compass_label_px.x =
                std::clamp(model.compass_label_px.x, view.bounds.xmin + 4.0 * ui, view.bounds.xmax - 4.0 * ui);
            model.compass_label_px.y =
                std::clamp(model.compass_label_px.y, view.bounds.ymin + 4.0 * ui, view.bounds.ymax - 4.0 * ui);
        }
        model.compass_visible = model.compass_center_on_screen || !model.compass_parts.empty();
    }
    if (model.ruler_visible && model.compass_visible) {
        SeparateSharedLabels(model, view.bounds, ui);
    }
    return model;
}

DragTarget HitTestOverlay(const OverlayModel& model, Vec2 mouse, HitThresholds thresholds) {
    if (model.compass_visible && model.compass_center_on_screen &&
        std::hypot(mouse.x - model.compass_center.x, mouse.y - model.compass_center.y) <= thresholds.center_px) {
        return DragTarget::CompassCenter;
    }
    const double ruler_distance =
        model.ruler_visible ? DistancePointToSegment(mouse, model.ruler_a, model.ruler_b)
                            : std::numeric_limits<double>::infinity();
    const double ring_distance =
        model.compass_visible ? DistancePointToPolylines(mouse, model.compass_parts) : std::numeric_limits<double>::infinity();
    const bool ruler_hit = ruler_distance <= thresholds.ruler_px;
    const bool ring_hit = ring_distance <= thresholds.ring_px;
    if (ruler_hit && ring_hit) {
        return ruler_distance <= ring_distance ? DragTarget::Ruler : DragTarget::CompassRing;
    }
    if (ruler_hit) {
        return DragTarget::Ruler;
    }
    if (ring_hit) {
        return DragTarget::CompassRing;
    }
    return DragTarget::None;
}

Vec2 MovedAnchorPixel(Vec2 anchor_px, Vec2 grab_px, Vec2 mouse_px) {
    return anchor_px + (mouse_px - grab_px);
}

LatLon DragGeographicAnchor(LatLon anchor,
                            Vec2 grab_px,
                            Vec2 mouse_px,
                            const Projector& project,
                            const Unprojector& unproject) {
    if (!project || !unproject) {
        return anchor;
    }
    return unproject(MovedAnchorPixel(project(anchor), grab_px, mouse_px));
}

Vec2 MercatorView::Project(LatLon point) const {
    const double dlon = NormalizeLongitude(point.lon - center.lon);
    const double north_m = (MercatorNorthing(point.lat) - MercatorNorthing(center.lat)) * kEarthRadiusMeters;
    const double east_m = Radians(dlon) * kEarthRadiusMeters;
    const double c = std::cos(rotation_rad);
    const double s = std::sin(rotation_rad);
    const double east_rot = east_m * c + north_m * s;
    const double north_rot = north_m * c - east_m * s;
    const double scale = std::isfinite(view_scale_ppm) ? view_scale_ppm : 0.0;
    return {width * 0.5 + east_rot * scale, height * 0.5 - north_rot * scale};
}

LatLon MercatorView::Unproject(Vec2 pixel) const {
    if (!(view_scale_ppm > 0.0) || !std::isfinite(view_scale_ppm)) {
        return center;
    }
    const double east_rot = (pixel.x - width * 0.5) / view_scale_ppm;
    const double north_rot = -(pixel.y - height * 0.5) / view_scale_ppm;
    const double c = std::cos(rotation_rad);
    const double s = std::sin(rotation_rad);
    const double east_m = east_rot * c - north_rot * s;
    const double north_m = east_rot * s + north_rot * c;
    const double y = MercatorNorthing(center.lat) + north_m / kEarthRadiusMeters;
    const double lat = Degrees(2.0 * std::atan(std::exp(y)) - kPi / 2.0);
    const double lon = NormalizeLongitude(center.lon + Degrees(east_m / kEarthRadiusMeters));
    return {lat, lon};
}

ViewFrame MercatorView::Frame() const {
    ViewFrame frame;
    frame.bounds = {0.0, 0.0, width, height};
    frame.view_scale_ppm = view_scale_ppm;
    frame.rotation_rad = rotation_rad;
    return frame;
}

Vec2 UnitLeftNormal(Vec2 direction) {
    const double length = std::hypot(direction.x, direction.y);
    if (length < 1e-12) {
        return {0.0, -1.0};
    }
    return {-direction.y / length, direction.x / length};
}

NormalSpan CircleSupportAlongNormal(Vec2 origin, const std::vector<Vec2>& ring_px, Vec2 unit_normal) {
    NormalSpan span;
    if (ring_px.size() < 3) {
        return span;
    }
    struct Sample {
        double along = 0;
        double radius = 0;
    };
    std::vector<Sample> samples;
    samples.reserve(ring_px.size());
    std::vector<double> radii;
    radii.reserve(ring_px.size());
    for (Vec2 point : ring_px) {
        const Vec2 delta = point - origin;
        Sample sample;
        sample.along = delta.x * unit_normal.x + delta.y * unit_normal.y;
        sample.radius = std::hypot(delta.x, delta.y);
        if (!std::isfinite(sample.along) || !std::isfinite(sample.radius)) {
            continue;
        }
        samples.push_back(sample);
        radii.push_back(sample.radius);
    }
    if (samples.size() < 3) {
        return span;
    }
    const size_t mid = radii.size() / 2;
    std::nth_element(radii.begin(), radii.begin() + static_cast<std::ptrdiff_t>(mid), radii.end());
    const double cutoff = std::max(radii[mid] * 3.0, 1.0);
    double tmin = std::numeric_limits<double>::infinity();
    double tmax = -std::numeric_limits<double>::infinity();
    int used = 0;
    for (const Sample& sample : samples) {
        if (sample.radius > cutoff) {
            continue;
        }
        tmin = std::min(tmin, sample.along);
        tmax = std::max(tmax, sample.along);
        ++used;
    }
    if (used < 3 || !(tmax > tmin)) {
        return span;
    }
    span.min_offset = tmin;
    span.max_offset = tmax;
    span.valid = true;
    return span;
}

OffsetSnap ChooseSnapOffset(double proposed_offset, double min_side, double max_side, double threshold_px) {
    OffsetSnap best;
    best.offset = proposed_offset;
    if (!std::isfinite(proposed_offset) || !std::isfinite(threshold_px) || !(threshold_px >= 0.0)) {
        return best;
    }
    const SnapTarget sides[] = {SnapTarget::Center, SnapTarget::MinSide, SnapTarget::MaxSide};
    const double offsets[] = {0.0, min_side, max_side};
    bool found = false;
    double best_distance = 0.0;
    for (int i = 0; i < 3; ++i) {
        if (!std::isfinite(offsets[i])) {
            continue;
        }
        const double distance = std::abs(proposed_offset - offsets[i]);
        if (distance > threshold_px) {
            continue;
        }
        const bool closer = !found || distance < best_distance - 1e-6;
        const bool tie_to_center =
            found && std::abs(distance - best_distance) <= 1e-6 && sides[i] == SnapTarget::Center;
        if (closer || tie_to_center) {
            found = true;
            best_distance = distance;
            best.snapped = true;
            best.target = sides[i];
            best.offset = offsets[i];
        }
    }
    return best;
}

Vec2 BearingScreenDirection(LatLon origin, double bearing_deg, double rotation_rad, const Projector& project) {
    (void)origin;
    (void)project;
    return ScreenDirectionFromTrueBearing(bearing_deg, rotation_rad);
}

namespace {

std::vector<Vec2> ProjectRing(LatLon center, double radius_nm, int segments, const Projector& project) {
    std::vector<Vec2> pixels;
    if (!project) {
        return pixels;
    }
    const std::vector<LatLon> ring = GeodesicCircle(center, radius_nm, segments);
    pixels.reserve(ring.size());
    for (LatLon point : ring) {
        pixels.push_back(project(point));
    }
    return pixels;
}

}  // namespace

LatLon MatchProjectedPixel(Vec2 pixel, LatLon coarse, const Projector& project) {
    if (!project || !std::isfinite(pixel.x) || !std::isfinite(pixel.y) || !std::isfinite(coarse.lat) ||
        !std::isfinite(coarse.lon)) {
        return coarse;
    }
    LatLon current = coarse;
    LatLon best = coarse;
    double best_error = std::numeric_limits<double>::infinity();
    for (int iter = 0; iter < 8; ++iter) {
        const Vec2 got = project(current);
        if (!std::isfinite(got.x) || !std::isfinite(got.y)) {
            return best;
        }
        const Vec2 error{pixel.x - got.x, pixel.y - got.y};
        const double miss = std::hypot(error.x, error.y);
        if (miss < best_error) {
            best_error = miss;
            best = current;
        }
        if (miss <= 1e-6) {
            return current;
        }
        auto column = [&](double dlat, double dlon) {
            const LatLon probe{current.lat + dlat, NormalizeLongitude(current.lon + dlon)};
            return project(probe) - got;
        };
        double dlat = 1e-6;
        double dlon = 1e-6;
        Vec2 lat_step = column(dlat, 0.0);
        Vec2 lon_step = column(0.0, dlon);
        for (int grow = 0; grow < 20 && std::hypot(lat_step.x, lat_step.y) < 0.5 && std::abs(dlat) < 1.0; ++grow) {
            dlat *= 2.0;
            lat_step = column(dlat, 0.0);
        }
        for (int grow = 0; grow < 20 && std::hypot(lon_step.x, lon_step.y) < 0.5 && std::abs(dlon) < 1.0; ++grow) {
            dlon *= 2.0;
            lon_step = column(0.0, dlon);
        }
        for (int shrink = 0; shrink < 20 && std::hypot(lat_step.x, lat_step.y) > 4.0 && std::abs(dlat) > 1e-12; ++shrink) {
            dlat *= 0.5;
            lat_step = column(dlat, 0.0);
        }
        for (int shrink = 0; shrink < 20 && std::hypot(lon_step.x, lon_step.y) > 4.0 && std::abs(dlon) > 1e-12; ++shrink) {
            dlon *= 0.5;
            lon_step = column(0.0, dlon);
        }
        if (!std::isfinite(lat_step.x) || !std::isfinite(lat_step.y) || !std::isfinite(lon_step.x) ||
            !std::isfinite(lon_step.y) || !(std::abs(dlat) > 0.0) || !(std::abs(dlon) > 0.0)) {
            return best;
        }
        const double j00 = lat_step.x / dlat;
        const double j10 = lat_step.y / dlat;
        const double j01 = lon_step.x / dlon;
        const double j11 = lon_step.y / dlon;
        const double det = j00 * j11 - j01 * j10;
        if (!std::isfinite(det) || std::abs(det) < 1e-18) {
            return best;
        }
        const double step_lat = (error.x * j11 - j01 * error.y) / det;
        const double step_lon = (j00 * error.y - j10 * error.x) / det;
        if (!std::isfinite(step_lat) || !std::isfinite(step_lon)) {
            return best;
        }
        double scale = 1.0;
        bool improved = false;
        LatLon next = current;
        for (int damp = 0; damp < 8; ++damp) {
            next.lat = current.lat + step_lat * scale;
            next.lon = NormalizeLongitude(current.lon + step_lon * scale);
            if (!(std::abs(next.lat) < 84.0)) {
                scale *= 0.5;
                continue;
            }
            const Vec2 next_px = project(next);
            if (!std::isfinite(next_px.x) || !std::isfinite(next_px.y)) {
                scale *= 0.5;
                continue;
            }
            if (std::hypot(pixel.x - next_px.x, pixel.y - next_px.y) < miss) {
                improved = true;
                break;
            }
            scale *= 0.5;
        }
        if (!improved) {
            return best;
        }
        current = next;
    }
    return best;
}

LatLon SnapRulerToCompass(LatLon proposed_anchor,
                          double bearing_deg,
                          LatLon compass_center,
                          double radius_nm,
                          const Projector& project,
                          const Unprojector& unproject,
                          double rotation_rad,
                          double threshold_px,
                          int circle_segments) {
    if (!project || !unproject || !(radius_nm >= 0.01)) {
        return proposed_anchor;
    }
    const Vec2 direction = BearingScreenDirection(proposed_anchor, bearing_deg, rotation_rad, project);
    const Vec2 normal = UnitLeftNormal(direction);
    const Vec2 center_px = project(compass_center);
    const Vec2 anchor_px = project(proposed_anchor);
    const NormalSpan span = CircleSupportAlongNormal(center_px, ProjectRing(compass_center, radius_nm, circle_segments, project), normal);
    const double proposed = (anchor_px.x - center_px.x) * normal.x + (anchor_px.y - center_px.y) * normal.y;
    const OffsetSnap choice =
        ChooseSnapOffset(proposed, span.valid ? span.min_offset : 0.0, span.valid ? span.max_offset : 0.0, threshold_px);
    if (!choice.snapped) {
        return proposed_anchor;
    }
    const Vec2 snapped = anchor_px + normal * (choice.offset - proposed);
    // unproject pode ser GetCanvasLLPix(wxPoint) e perder a fração do pixel.
    return MatchProjectedPixel(snapped, unproject(snapped), project);
}

LatLon SnapCompassToRuler(LatLon proposed_center,
                          double radius_nm,
                          LatLon ruler_anchor,
                          double bearing_deg,
                          const Projector& project,
                          const Unprojector& unproject,
                          double rotation_rad,
                          double threshold_px,
                          int circle_segments) {
    if (!project || !unproject || !(radius_nm >= 0.01)) {
        return proposed_center;
    }
    const Vec2 direction = BearingScreenDirection(ruler_anchor, bearing_deg, rotation_rad, project);
    const Vec2 normal = UnitLeftNormal(direction);
    const Vec2 anchor_px = project(ruler_anchor);
    auto signed_offset = [&](Vec2 point) {
        return (point.x - anchor_px.x) * normal.x + (point.y - anchor_px.y) * normal.y;
    };
    auto support_at = [&](LatLon center) {
        return CircleSupportAlongNormal(project(center), ProjectRing(center, radius_nm, circle_segments, project), normal);
    };

    const NormalSpan first = support_at(proposed_center);
    const double proposed = signed_offset(project(proposed_center));
    const double min_touch = first.valid ? -first.min_offset : 0.0;
    const double max_touch = first.valid ? -first.max_offset : 0.0;
    const OffsetSnap choice = ChooseSnapOffset(proposed, min_touch, max_touch, threshold_px);
    if (!choice.snapped) {
        return proposed_center;
    }

    LatLon current = proposed_center;
    // O raio em pixels muda com a latitude. Em zoom out, levar o centro até a
    // tangente percorre muita milha e a escala Mercator muda no caminho; cada
    // passo reavalia o contorno nesse novo centro até a folga sumir.
    for (int iter = 0; iter < 8; ++iter) {
        const NormalSpan span = iter == 0 ? first : support_at(current);
        double target = 0.0;
        if (choice.target == SnapTarget::MinSide) {
            target = span.valid ? -span.min_offset : 0.0;
        } else if (choice.target == SnapTarget::MaxSide) {
            target = span.valid ? -span.max_offset : 0.0;
        }
        const Vec2 center_px = project(current);
        const double offset = signed_offset(center_px);
        const double correction = target - offset;
        const Vec2 snapped = center_px + normal * correction;
        current = MatchProjectedPixel(snapped, unproject(snapped), project);
        if (std::abs(correction) < 1e-5) {
            break;
        }
    }
    return current;
}

}  // namespace navtools
