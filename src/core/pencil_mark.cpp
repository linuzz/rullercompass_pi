#include "pencil_mark.h"

#include "nav_session.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <locale>
#include <sstream>

namespace navtools {
namespace {

constexpr double kMercatorLimitDeg = 85.05112878;
constexpr int kArcSamples = 16;

double Radians(double degrees) { return degrees * kPi / 180.0; }
double Degrees(double radians) { return radians * 180.0 / kPi; }

double MercatorNorthing(double lat_deg) {
    const double lat = Radians(std::clamp(lat_deg, -kMercatorLimitDeg, kMercatorLimitDeg));
    return std::log(std::tan(kPi / 4.0 + lat / 2.0));
}

double ClampLat(double lat_deg) { return std::clamp(lat_deg, -kMercatorLimitDeg, kMercatorLimitDeg); }

bool FinitePoint(LatLon point) { return std::isfinite(point.lat) && std::isfinite(point.lon); }

LatLon RhumbPointAt(LatLon origin, double bearing_deg, double signed_nm) {
    if (!std::isfinite(signed_nm) || std::abs(signed_nm) < 1e-12) {
        return origin;
    }
    if (signed_nm > 0.0) {
        return RhumbDestination(origin, bearing_deg, signed_nm);
    }
    return RhumbDestination(origin, ReciprocalBearing(bearing_deg), -signed_nm);
}

double InitialGeodesicBearing(LatLon from, LatLon to) {
    const double lat1 = Radians(from.lat);
    const double lat2 = Radians(to.lat);
    const double dlon = Radians(NormalizeLongitude(to.lon - from.lon));
    const double y = std::sin(dlon) * std::cos(lat2);
    const double x = std::cos(lat1) * std::sin(lat2) - std::sin(lat1) * std::cos(lat2) * std::cos(dlon);
    return NormalizeBearing(Degrees(std::atan2(y, x)));
}

double TangentTolerance(double radius_nm) { return std::max(kPencilTangentNm, std::abs(radius_nm) * 1e-4); }

std::vector<LatLon> ArcSamples(LatLon center, double radius_nm, double center_bearing_deg, double span_deg) {
    std::vector<LatLon> samples;
    const int steps = std::max(2, kArcSamples);
    samples.reserve(static_cast<size_t>(steps) + 1);
    const double start = center_bearing_deg - span_deg * 0.5;
    for (int i = 0; i <= steps; ++i) {
        const double bearing = start + span_deg * (static_cast<double>(i) / static_cast<double>(steps));
        samples.push_back(GeodesicDestination(center, bearing, radius_nm));
    }
    return samples;
}

void AddCrossingArc(PencilGeometry& geometry, LatLon center, double radius_nm, double signed_nm, double bearing_deg) {
    const LatLon hit = RhumbPointAt(geometry.foot, bearing_deg, signed_nm);
    PencilArc arc;
    arc.center_bearing_deg = InitialGeodesicBearing(center, hit);
    arc.span_deg = kPencilArcSpanDeg;
    arc.samples = ArcSamples(center, radius_nm, arc.center_bearing_deg, arc.span_deg);
    geometry.arcs.push_back(std::move(arc));
}

void SolveCircleCrossings(PencilGeometry& geometry, LatLon center, double radius_nm, double bearing_deg) {
    if (!(radius_nm >= 0.01) || !FinitePoint(center) || !FinitePoint(geometry.foot)) {
        return;
    }
    const double limit = std::min(std::max(radius_nm * 4.0, 1.0), 3000.0);
    auto distance_at = [&](double signed_nm) {
        return GeodesicDistanceNm(center, RhumbPointAt(geometry.foot, bearing_deg, signed_nm));
    };

    double lo = -limit;
    double hi = limit;
    for (int i = 0; i < 64; ++i) {
        const double m1 = lo + (hi - lo) / 3.0;
        const double m2 = hi - (hi - lo) / 3.0;
        if (distance_at(m1) < distance_at(m2)) {
            hi = m2;
        } else {
            lo = m1;
        }
    }
    const double s_min = (lo + hi) * 0.5;
    const double nearest = distance_at(s_min);
    const double tolerance = TangentTolerance(radius_nm);
    if (nearest > radius_nm + tolerance) {
        return;
    }
    if (std::abs(nearest - radius_nm) <= tolerance) {
        AddCrossingArc(geometry, center, radius_nm, s_min, bearing_deg);
        return;
    }

    auto outer = [&](double sign) {
        double step = std::max(radius_nm * 0.25, 0.1);
        double s = s_min;
        for (int i = 0; i < 16; ++i) {
            s += sign * step;
            if (distance_at(s) > radius_nm) {
                return s;
            }
            step *= 1.4;
        }
        return s;
    };
    auto root = [&](double inside, double outside) {
        for (int i = 0; i < 48; ++i) {
            const double mid = (inside + outside) * 0.5;
            if (distance_at(mid) < radius_nm) {
                inside = mid;
            } else {
                outside = mid;
            }
        }
        return (inside + outside) * 0.5;
    };

    const double positive = outer(1.0);
    const double negative = outer(-1.0);
    if (distance_at(positive) > radius_nm) {
        AddCrossingArc(geometry, center, radius_nm, root(s_min, positive), bearing_deg);
    }
    if (distance_at(negative) > radius_nm) {
        AddCrossingArc(geometry, center, radius_nm, root(s_min, negative), bearing_deg);
    }
}

std::string EscapeField(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (char c : text) {
        if (c == '\\') {
            out += "\\\\";
        } else if (c == '\n') {
            out += "\\n";
        } else if (c == '\t') {
            out += "\\t";
        } else if (c == '\r') {
            continue;
        } else {
            out.push_back(c);
        }
    }
    return out;
}

std::string UnescapeField(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\\' && i + 1 < text.size()) {
            const char next = text[++i];
            if (next == 'n') {
                out.push_back('\n');
            } else if (next == 't') {
                out.push_back('\t');
            } else {
                out.push_back(next);
            }
            continue;
        }
        out.push_back(text[i]);
    }
    return out;
}

std::string FormatNumber(double value) {
    if (!std::isfinite(value)) {
        value = 0.0;
    }
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out.precision(17);
    out << value;
    return out.str();
}

std::string KindToken(PencilKind kind) {
    switch (kind) {
        case PencilKind::Coupled:
            return "coupled";
        case PencilKind::Separated:
            return "separated";
        case PencilKind::VrmOnly:
            return "vrm";
        case PencilKind::EblOnly:
            return "ebl";
    }
    return "ebl";
}

bool ParseKind(const std::string& token, PencilKind& kind) {
    if (token == "coupled") {
        kind = PencilKind::Coupled;
        return true;
    }
    if (token == "separated") {
        kind = PencilKind::Separated;
        return true;
    }
    if (token == "vrm") {
        kind = PencilKind::VrmOnly;
        return true;
    }
    if (token == "ebl") {
        kind = PencilKind::EblOnly;
        return true;
    }
    return false;
}

std::vector<std::string> SplitTab(const std::string& line) {
    std::vector<std::string> fields;
    std::string current;
    for (size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '\\' && i + 1 < line.size()) {
            current.push_back('\\');
            current.push_back(line[++i]);
            continue;
        }
        if (line[i] == '\t') {
            fields.push_back(current);
            current.clear();
            continue;
        }
        current.push_back(line[i]);
    }
    fields.push_back(current);
    return fields;
}

double ParseNumber(const std::string& text, double fallback) {
    double value = 0.0;
    if (!ParseFlexibleDecimal(text, value)) {
        return fallback;
    }
    return value;
}

std::vector<std::string> LinesOf(const std::string& text) {
    std::vector<std::string> lines;
    std::string current;
    for (char c : text) {
        if (c == '\n') {
            if (!current.empty() && current.back() == '\r') {
                current.pop_back();
            }
            lines.push_back(current);
            current.clear();
            continue;
        }
        current.push_back(c);
    }
    if (!current.empty() && current.back() == '\r') {
        current.pop_back();
    }
    if (!current.empty()) {
        lines.push_back(current);
    }
    return lines;
}

void AppendProjected(std::vector<ScreenPolyline>& destination,
                     const std::vector<LatLon>& geographic,
                     const ViewFrame& view,
                     const Projector& project,
                     bool closed) {
    if (!project || geographic.size() < 2) {
        return;
    }
    std::vector<Vec2> pixels;
    pixels.reserve(geographic.size());
    for (const LatLon& point : geographic) {
        pixels.push_back(project(point));
    }
    const double jump = std::max(std::hypot(view.bounds.Width(), view.bounds.Height()) * 1.5, 400.0);
    for (const std::vector<Vec2>& piece : SplitOnScreenJump(pixels, jump)) {
        for (ScreenPolyline& part : ClipPolyline(piece, view.bounds, closed && piece.size() == pixels.size())) {
            if (part.points.size() >= 2) {
                destination.push_back(std::move(part));
            }
        }
    }
}

void AppendSegment(std::vector<ScreenPolyline>& destination, LatLon a, LatLon b, const ViewFrame& view, const Projector& project) {
    AppendProjected(destination, {a, b}, view, project, false);
}

Vec2 ClampLabel(Vec2 origin, const std::string& text, const ViewFrame& view) {
    const LabelExtent extent = EstimateLabelExtent(text);
    constexpr double kMargin = 4.0;
    if (view.bounds.Width() <= extent.width + kMargin * 2.0 || view.bounds.Height() <= extent.height + kMargin * 2.0) {
        return origin;
    }
    origin.x = std::clamp(origin.x, view.bounds.xmin + kMargin, view.bounds.xmax - kMargin - extent.width);
    origin.y = std::clamp(origin.y, view.bounds.ymin + kMargin, view.bounds.ymax - kMargin - extent.height);
    return origin;
}

void PlaceLabels(PencilDraw& draw,
                 const PencilGeometry& geometry,
                 const ViewFrame& view,
                 const Projector& project,
                 const std::vector<ScreenPolyline>& solid,
                 const std::vector<ScreenPolyline>& dashed) {
    if (!project) {
        return;
    }
    Vec2 bearing_px{};
    bool has_bearing = false;
    if (!geometry.bearing_label.empty()) {
        const ScreenPolyline* host = nullptr;
        if (!solid.empty()) {
            host = &solid.front();
        } else if (!dashed.empty()) {
            host = &dashed.front();
        }
        if (host && host->points.size() >= 2) {
            bearing_px = RulerLabelPoint(host->points.front(), host->points.back(), 16.0, view.bounds);
            has_bearing = true;
        } else if (geometry.infinite_line || geometry.has_forward) {
            const Vec2 anchor = project(geometry.infinite_line ? geometry.foot : geometry.forward_end);
            if (view.bounds.Contains(anchor)) {
                bearing_px = anchor + Vec2{14.0, -18.0};
                has_bearing = true;
            }
        }
    }

    Vec2 radius_px{};
    bool has_radius = false;
    if (!geometry.radius_label.empty() && (geometry.full_circle || !geometry.arcs.empty() || geometry.kind == PencilKind::VrmOnly ||
                                           geometry.kind == PencilKind::Coupled || geometry.kind == PencilKind::Separated)) {
        const Vec2 center = project(geometry.circle_center);
        if (view.bounds.Contains(center)) {
            radius_px = {center.x + 12.0, center.y + 10.0};
            has_radius = true;
        } else if (!solid.empty() && !solid.back().points.empty()) {
            radius_px = solid.back().points.front();
            has_radius = true;
        }
    }

    if (has_bearing) {
        bearing_px = ClampLabel(bearing_px, geometry.bearing_label, view);
    }
    if (has_radius) {
        radius_px = ClampLabel(radius_px, geometry.radius_label, view);
    }
    if (has_bearing && has_radius) {
        const LabelExtent bearing_ext = EstimateLabelExtent(geometry.bearing_label);
        const LabelExtent radius_ext = EstimateLabelExtent(geometry.radius_label);
        if (LabelBoxesOverlap(bearing_px, bearing_ext, radius_px, radius_ext, 6.0)) {
            bearing_px = ClampLabel(bearing_px + Vec2{0.0, -bearing_ext.height - 8.0}, geometry.bearing_label, view);
        }
    }
    if (has_bearing) {
        draw.labels.push_back({bearing_px, geometry.bearing_label});
    }
    if (has_radius) {
        draw.labels.push_back({radius_px, geometry.radius_label});
    }
}

void ProjectInfinite(PencilDraw& draw, const PencilGeometry& geometry, const ViewFrame& view, const Projector& project) {
    if (!project) {
        return;
    }
    const Vec2 anchor = project(geometry.foot);
    const Vec2 direction = ScreenDirectionFromTrueBearing(geometry.bearing_deg, view.rotation_rad);
    Vec2 from{};
    Vec2 to{};
    if (!ClipInfiniteLine(anchor, direction, view.bounds, from, to)) {
        return;
    }
    const auto parameter = [&](Vec2 point) {
        return (point.x - anchor.x) * direction.x + (point.y - anchor.y) * direction.y;
    };
    const double t0 = parameter(from);
    const double t1 = parameter(to);
    auto push = [&](std::vector<ScreenPolyline>& destination, Vec2 a, Vec2 b) {
        if (std::hypot(b.x - a.x, b.y - a.y) < 0.5) {
            return;
        }
        destination.push_back(ScreenPolyline{{a, b}});
    };
    if (t0 >= -1e-6) {
        push(draw.solid, from, to);
        return;
    }
    if (t1 <= 1e-6) {
        for (ScreenPolyline& piece : DashPolyline({from, to}, kPencilDashPx, kPencilGapPx)) {
            draw.dashed.push_back(std::move(piece));
        }
        return;
    }
    push(draw.solid, anchor, to);
    for (ScreenPolyline& piece : DashPolyline({anchor, from}, kPencilDashPx, kPencilGapPx)) {
        draw.dashed.push_back(std::move(piece));
    }
}

int NumericId(const std::string& id) {
    if (id.empty()) {
        return 0;
    }
    char* end = nullptr;
    const long value = std::strtol(id.c_str(), &end, 10);
    if (end == id.c_str() || *end != '\0' || value < 0 || value > 1000000000L) {
        return 0;
    }
    return static_cast<int>(value);
}

}  // namespace

PencilPalette PencilPaletteFor(PencilScheme scheme) {
    switch (scheme) {
        case PencilScheme::Night:
            return {{168, 168, 168}, {196, 196, 196}, {20, 20, 24}, {0, 0, 0}};
        case PencilScheme::Dusk:
            return {{176, 176, 176}, {220, 220, 220}, {42, 40, 36}, {12, 12, 12}};
        case PencilScheme::Day:
        default:
            return {{128, 128, 128}, {80, 80, 80}, {248, 248, 248}, {255, 255, 255}};
    }
}

LatLon RhumbFoot(LatLon line_point, double bearing_deg, LatLon point) {
    if (!FinitePoint(line_point) || !FinitePoint(point)) {
        return line_point;
    }
    const double theta = Radians(NormalizeBearing(bearing_deg));
    const double east = std::sin(theta);
    const double north = std::cos(theta);
    const double dx = Radians(NormalizeLongitude(point.lon - line_point.lon)) * kEarthRadiusMeters;
    const double dy = (MercatorNorthing(point.lat) - MercatorNorthing(line_point.lat)) * kEarthRadiusMeters;
    const double along = dx * east + dy * north;
    const double foot_east = along * east;
    const double foot_north = along * north;
    const double y = MercatorNorthing(line_point.lat) + foot_north / kEarthRadiusMeters;
    const double lat = ClampLat(Degrees(2.0 * std::atan(std::exp(y)) - kPi / 2.0));
    const double lon = NormalizeLongitude(line_point.lon + Degrees(foot_east / kEarthRadiusMeters));
    return {lat, lon};
}

PencilGeometry DescribePencil(const PencilMark& mark) {
    PencilGeometry geometry;
    geometry.kind = mark.kind;
    geometry.bearing_deg = NormalizeBearing(mark.bearing_deg);
    geometry.radius_nm = mark.radius_nm;
    geometry.foot = mark.ebl_anchor;
    geometry.circle_center = mark.vrm_center;

    const bool radius_ok = std::isfinite(mark.radius_nm) && mark.radius_nm >= 0.01;
    if (mark.kind == PencilKind::VrmOnly) {
        if (radius_ok && FinitePoint(mark.vrm_center)) {
            geometry.full_circle = true;
            geometry.circle_center = mark.vrm_center;
            geometry.radius_label = FormatRadiusNm(mark.radius_nm);
            geometry.foot = mark.vrm_center;
        }
        return geometry;
    }
    if (mark.kind == PencilKind::EblOnly) {
        if (FinitePoint(mark.ebl_anchor)) {
            geometry.infinite_line = true;
            geometry.foot = mark.ebl_anchor;
            geometry.bearing_label = FormatBearingPair(geometry.bearing_deg);
        }
        return geometry;
    }
    if (!radius_ok || !FinitePoint(mark.vrm_center)) {
        return geometry;
    }

    const double forward_nm =
        mark.radius_nm * (mark.kind == PencilKind::Coupled ? kPencilCoupledFactor : kPencilSeparatedFactor);
    if (mark.kind == PencilKind::Coupled) {
        geometry.foot = mark.vrm_center;
        geometry.circle_center = mark.vrm_center;
        PencilArc forward;
        forward.center_bearing_deg = geometry.bearing_deg;
        forward.samples = ArcSamples(geometry.foot, mark.radius_nm, geometry.bearing_deg, kPencilArcSpanDeg);
        PencilArc back;
        back.center_bearing_deg = ReciprocalBearing(geometry.bearing_deg);
        back.samples = ArcSamples(geometry.foot, mark.radius_nm, back.center_bearing_deg, kPencilArcSpanDeg);
        geometry.arcs.push_back(std::move(forward));
        geometry.arcs.push_back(std::move(back));
    } else {
        if (!FinitePoint(mark.ebl_anchor)) {
            return geometry;
        }
        geometry.foot = RhumbFoot(mark.ebl_anchor, geometry.bearing_deg, mark.vrm_center);
        SolveCircleCrossings(geometry, mark.vrm_center, mark.radius_nm, geometry.bearing_deg);
    }

    geometry.has_forward = true;
    geometry.forward_end = RhumbDestination(geometry.foot, geometry.bearing_deg, forward_nm);
    geometry.has_back = true;
    geometry.back_end = RhumbDestination(geometry.foot, ReciprocalBearing(geometry.bearing_deg), forward_nm);
    geometry.bearing_label = FormatBearingPair(geometry.bearing_deg);
    geometry.radius_label = FormatRadiusNm(mark.radius_nm);
    return geometry;
}

std::vector<ScreenPolyline> DashPolyline(const std::vector<Vec2>& points, double dash_px, double gap_px) {
    std::vector<ScreenPolyline> dashes;
    if (points.size() < 2) {
        return dashes;
    }
    if (!(dash_px > 0.0) || !(gap_px >= 0.0)) {
        dashes.push_back(ScreenPolyline{points});
        return dashes;
    }
    bool drawing = true;
    double remain = dash_px;
    std::vector<Vec2> current;
    auto emit = [&]() {
        if (current.size() >= 2) {
            dashes.push_back(ScreenPolyline{current});
        }
        current.clear();
    };
    for (size_t i = 1; i < points.size(); ++i) {
        const Vec2 from = points[i - 1];
        const Vec2 to = points[i];
        const double length = std::hypot(to.x - from.x, to.y - from.y);
        if (length < 1e-9) {
            continue;
        }
        const Vec2 step = (to - from) * (1.0 / length);
        double walked = 0.0;
        while (walked < length - 1e-9) {
            const double bite = std::min(remain, length - walked);
            const Vec2 next = from + step * (walked + bite);
            if (drawing) {
                if (current.empty()) {
                    current.push_back(from + step * walked);
                }
                current.push_back(next);
            }
            walked += bite;
            remain -= bite;
            if (remain <= 1e-6) {
                if (drawing) {
                    emit();
                }
                drawing = !drawing;
                remain = drawing ? dash_px : gap_px;
                if (drawing) {
                    current.push_back(next);
                }
            }
        }
    }
    if (drawing) {
        emit();
    }
    return dashes;
}

PencilDraw ProjectPencilMarks(const std::vector<PencilMark>& marks,
                              const ViewFrame& view,
                              const Projector& project,
                              int circle_segments) {
    PencilDraw draw;
    if (!project) {
        return draw;
    }
    circle_segments = std::clamp(circle_segments, 24, 360);
    for (const PencilMark& mark : marks) {
        if (!mark.visible) {
            continue;
        }
        const PencilGeometry geometry = DescribePencil(mark);
        std::vector<ScreenPolyline> solid;
        std::vector<ScreenPolyline> dashed;
        if (geometry.infinite_line) {
            PencilDraw portion;
            ProjectInfinite(portion, geometry, view, project);
            solid = portion.solid;
            dashed = portion.dashed;
        }
        if (geometry.has_forward) {
            AppendSegment(solid, geometry.foot, geometry.forward_end, view, project);
        }
        if (geometry.has_back) {
            std::vector<ScreenPolyline> back;
            AppendSegment(back, geometry.foot, geometry.back_end, view, project);
            for (const ScreenPolyline& part : back) {
                for (ScreenPolyline& piece : DashPolyline(part.points, kPencilDashPx, kPencilGapPx)) {
                    dashed.push_back(std::move(piece));
                }
            }
        }
        for (const PencilArc& arc : geometry.arcs) {
            AppendProjected(solid, arc.samples, view, project, false);
        }
        if (geometry.full_circle) {
            AppendProjected(solid, GeodesicCircle(geometry.circle_center, geometry.radius_nm, circle_segments), view, project, true);
        }
        PencilDraw one;
        PlaceLabels(one, geometry, view, project, solid, dashed);
        for (ScreenPolyline& part : solid) {
            draw.solid.push_back(std::move(part));
        }
        for (ScreenPolyline& part : dashed) {
            draw.dashed.push_back(std::move(part));
        }
        for (PencilDrawLabel& label : one.labels) {
            draw.labels.push_back(std::move(label));
        }
    }
    return draw;
}

std::string FormatUtcMinute(double unix_seconds) {
    if (!std::isfinite(unix_seconds)) {
        unix_seconds = 0.0;
    }
    const auto whole = static_cast<std::time_t>(std::floor(unix_seconds));
    std::tm calendar{};
#if defined(_WIN32)
    if (gmtime_s(&calendar, &whole) != 0) {
        return "1970-01-01 00:00 UTC";
    }
#else
    if (!gmtime_r(&whole, &calendar)) {
        return "1970-01-01 00:00 UTC";
    }
#endif
    char buffer[40];
    std::snprintf(buffer,
                  sizeof(buffer),
                  "%04d-%02d-%02d %02d:%02d UTC",
                  calendar.tm_year + 1900,
                  calendar.tm_mon + 1,
                  calendar.tm_mday,
                  calendar.tm_hour,
                  calendar.tm_min);
    return buffer;
}

std::string PencilMarkSummary(const PencilMark& mark) {
    std::string text = mark.name.empty() ? std::string("ERBL") : mark.name;
    text.push_back('\n');
    const bool degrees = mark.kind != PencilKind::VrmOnly;
    const bool miles = mark.kind != PencilKind::EblOnly;
    if (degrees) {
        text += FormatBearingPair(mark.bearing_deg);
    }
    if (degrees && miles) {
        text += "  ";
    }
    if (miles) {
        text += FormatRadiusNm(mark.radius_nm);
    }
    text.push_back('\n');
    text += FormatUtcMinute(mark.created_unix);
    return text;
}

LatLon PencilFocus(const PencilMark& mark) {
    if (mark.kind == PencilKind::EblOnly || !FinitePoint(mark.vrm_center)) {
        return FinitePoint(mark.ebl_anchor) ? mark.ebl_anchor : mark.vrm_center;
    }
    if (mark.kind != PencilKind::Separated) {
        return mark.vrm_center;
    }
    const PencilGeometry geometry = DescribePencil(mark);
    if (!FinitePoint(geometry.foot)) {
        return mark.vrm_center;
    }
    const double dx = Radians(NormalizeLongitude(geometry.foot.lon - mark.vrm_center.lon)) * kEarthRadiusMeters;
    const double dy = (MercatorNorthing(geometry.foot.lat) - MercatorNorthing(mark.vrm_center.lat)) * kEarthRadiusMeters;
    const double y = MercatorNorthing(mark.vrm_center.lat) + (dy * 0.5) / kEarthRadiusMeters;
    const double lat = ClampLat(Degrees(2.0 * std::atan(std::exp(y)) - kPi / 2.0));
    const double lon = NormalizeLongitude(mark.vrm_center.lon + Degrees((dx * 0.5) / kEarthRadiusMeters));
    return {lat, lon};
}

std::string SerializePencilMarks(const std::vector<PencilMark>& marks, int next_seq) {
    if (next_seq < 1) {
        next_seq = 1;
    }
    std::string text = "v1 " + std::to_string(next_seq) + "\n" + std::to_string(marks.size()) + "\n";
    for (const PencilMark& mark : marks) {
        text += EscapeField(mark.id);
        text.push_back('\t');
        text += mark.visible ? "1" : "0";
        text.push_back('\t');
        text += FormatNumber(mark.created_unix);
        text.push_back('\t');
        text += KindToken(mark.kind);
        text.push_back('\t');
        text += FormatNumber(mark.bearing_deg);
        text.push_back('\t');
        text += FormatNumber(mark.radius_nm);
        text.push_back('\t');
        text += FormatNumber(mark.ebl_anchor.lat);
        text.push_back('\t');
        text += FormatNumber(mark.ebl_anchor.lon);
        text.push_back('\t');
        text += FormatNumber(mark.vrm_center.lat);
        text.push_back('\t');
        text += FormatNumber(mark.vrm_center.lon);
        text.push_back('\t');
        text += EscapeField(mark.name);
        text.push_back('\n');
    }
    return text;
}

bool DeserializePencilMarks(const std::string& text, std::vector<PencilMark>& marks, int& next_seq) {
    marks.clear();
    const std::vector<std::string> lines = LinesOf(text);
    if (lines.empty() || lines.front().compare(0, 3, "v1 ") != 0) {
        return false;
    }
    int seq = 1;
    char* end = nullptr;
    const long parsed = std::strtol(lines.front().c_str() + 3, &end, 10);
    if (end != lines.front().c_str() + 3 && parsed > 0 && parsed < 1000000000L) {
        seq = static_cast<int>(parsed);
    }
    if (lines.size() < 2) {
        next_seq = seq;
        return true;
    }
    const long count = std::strtol(lines[1].c_str(), &end, 10);
    if (end == lines[1].c_str() || count < 0 || count > 100000L) {
        return false;
    }
    int highest = 0;
    for (size_t i = 2; i < lines.size() && marks.size() < static_cast<size_t>(count); ++i) {
        const std::vector<std::string> fields = SplitTab(lines[i]);
        if (fields.size() < 11) {
            continue;
        }
        PencilMark mark;
        PencilKind kind = PencilKind::EblOnly;
        if (!ParseKind(fields[3], kind)) {
            continue;
        }
        mark.id = UnescapeField(fields[0]);
        mark.visible = fields[1] == "1";
        mark.created_unix = ParseNumber(fields[2], 0.0);
        mark.kind = kind;
        mark.bearing_deg = NormalizeBearing(ParseNumber(fields[4], 0.0));
        mark.radius_nm = ParseNumber(fields[5], 0.0);
        mark.ebl_anchor.lat = ParseNumber(fields[6], 0.0);
        mark.ebl_anchor.lon = NormalizeLongitude(ParseNumber(fields[7], 0.0));
        mark.vrm_center.lat = ParseNumber(fields[8], 0.0);
        mark.vrm_center.lon = NormalizeLongitude(ParseNumber(fields[9], 0.0));
        mark.name = UnescapeField(fields[10]);
        if (mark.id.empty() || !std::isfinite(mark.created_unix)) {
            continue;
        }
        highest = std::max(highest, NumericId(mark.id));
        marks.push_back(std::move(mark));
    }
    next_seq = std::max(seq, highest + 1);
    return true;
}

}  // namespace navtools
