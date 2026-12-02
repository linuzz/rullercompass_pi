#include "nav_geometry.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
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

std::string FormatDegrees(double rounded) {
    std::ostringstream out;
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
    std::ostringstream out;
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
    if (!project) {
        return model;
    }

    if (tools.ruler_enabled) {
        const double bearing = NormalizeBearing(tools.ruler_bearing_deg);
        double sample_nm = 10.0;
        if (view.view_scale_ppm > 0.0) {
            sample_nm = std::clamp(PixelSpanToNm(80.0, view.view_scale_ppm), 0.02, 400.0);
        }
        LatLon sample = RhumbDestination(tools.ruler_anchor, bearing, sample_nm);
        for (int guard = 0; guard < 6 && std::abs(NormalizeLongitude(sample.lon - tools.ruler_anchor.lon)) > 20.0 &&
                            sample_nm > 0.02;
             ++guard) {
            sample_nm *= 0.25;
            sample = RhumbDestination(tools.ruler_anchor, bearing, sample_nm);
        }
        const Vec2 anchor_px = project(tools.ruler_anchor);
        const Vec2 sample_px = project(sample);
        Vec2 direction = sample_px - anchor_px;
        if (std::hypot(direction.x, direction.y) < 1.0) {
            direction = ScreenDirectionFromTrueBearing(bearing, view.rotation_rad);
        }
        Vec2 a;
        Vec2 b;
        if (ClipInfiniteLine(anchor_px, direction, view.bounds, a, b)) {
            model.ruler_visible = true;
            model.ruler_a = a;
            model.ruler_b = b;
            model.ruler_label_px = RulerLabelPoint(a, b, 14.0, view.bounds);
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
            model.compass_label_px = {center_px.x + 12.0, center_px.y + 10.0};
        } else if (!model.compass_parts.empty() && !model.compass_parts.front().points.empty()) {
            model.compass_label_px = model.compass_parts.front().points.front();
        }
        if (view.bounds.Width() > 8.0 && view.bounds.Height() > 8.0) {
            model.compass_label_px.x =
                std::clamp(model.compass_label_px.x, view.bounds.xmin + 4.0, view.bounds.xmax - 4.0);
            model.compass_label_px.y =
                std::clamp(model.compass_label_px.y, view.bounds.ymin + 4.0, view.bounds.ymax - 4.0);
        }
        model.compass_visible = model.compass_center_on_screen || !model.compass_parts.empty();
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

}  // namespace navtools
