#include "nav_session.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace navtools {
namespace {

constexpr double kMinRadiusNm = 0.01;
constexpr double kMaxRadiusNm = 9999.0;

std::string Flag(bool value) { return value ? "1" : "0"; }

std::string FormatDouble(double value) {
    if (!std::isfinite(value)) {
        value = 0.0;
    }
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.17g", value);
    return buffer;
}

std::string Trim(std::string text) {
    auto space = [](unsigned char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
    while (!text.empty() && space(static_cast<unsigned char>(text.front()))) {
        text.erase(text.begin());
    }
    while (!text.empty() && space(static_cast<unsigned char>(text.back()))) {
        text.pop_back();
    }
    return text;
}

bool ParseFlag(const std::string& text) { return Trim(text) == "1"; }

double ParseDouble(const std::string& text, double fallback) {
    std::string normalized = Trim(text);
    if (normalized.empty()) {
        return fallback;
    }
    if (normalized.find('.') == std::string::npos) {
        std::replace(normalized.begin(), normalized.end(), ',', '.');
    }
    char* end = nullptr;
    const double value = std::strtod(normalized.c_str(), &end);
    if (end == normalized.c_str() || !std::isfinite(value)) {
        return fallback;
    }
    while (*end == ' ' || *end == '\t') {
        ++end;
    }
    if (*end != '\0') {
        return fallback;
    }
    return value;
}

int ParseInt(const std::string& text, int fallback) {
    const std::string normalized = Trim(text);
    if (normalized.empty()) {
        return fallback;
    }
    char* end = nullptr;
    const long value = std::strtol(normalized.c_str(), &end, 10);
    if (end == normalized.c_str()) {
        return fallback;
    }
    while (*end == ' ' || *end == '\t') {
        ++end;
    }
    if (*end != '\0') {
        return fallback;
    }
    return static_cast<int>(value);
}

const std::string* Find(const ConfigValues& values, const char* key) {
    const auto found = values.find(key);
    if (found == values.end()) {
        return nullptr;
    }
    return &found->second;
}

double ClampedRadius(double radius_nm) {
    if (!std::isfinite(radius_nm)) {
        return 2.0;
    }
    return std::clamp(radius_nm, kMinRadiusNm, kMaxRadiusNm);
}

bool FinitePoint(LatLon point) { return std::isfinite(point.lat) && std::isfinite(point.lon); }

}  // namespace

ConfigValues ExportPluginSettings(const ToolSession& tools) {
    ConfigValues values;
    values["RulerEnabled"] = Flag(tools.ruler_enabled);
    values["RulerBearing"] = FormatDouble(tools.ruler_bearing_deg);
    values["RulerLat"] = FormatDouble(tools.ruler_anchor.lat);
    values["RulerLon"] = FormatDouble(tools.ruler_anchor.lon);
    values["RulerPlaced"] = Flag(tools.ruler_placed);
    values["CompassEnabled"] = Flag(tools.compass_enabled);
    values["CompassRadiusNm"] = FormatDouble(tools.compass_radius_nm);
    values["CompassLat"] = FormatDouble(tools.compass_center.lat);
    values["CompassLon"] = FormatDouble(tools.compass_center.lon);
    values["CompassPlaced"] = Flag(tools.compass_placed);
    values["PanelX"] = std::to_string(tools.panel_x);
    values["PanelY"] = std::to_string(tools.panel_y);
    values["PanelOpen"] = Flag(tools.panel_open);
    values["KeepTogether"] = Flag(tools.keep_together);
    values["SnapEnabled"] = Flag(tools.snap_enabled);
    return values;
}

ToolSession ImportPluginSettings(const ConfigValues& values) {
    ToolSession tools;
    if (const std::string* text = Find(values, "RulerEnabled")) {
        tools.ruler_enabled = ParseFlag(*text);
    }
    if (const std::string* text = Find(values, "RulerBearing")) {
        tools.ruler_bearing_deg = ParseDouble(*text, 0.0);
    }
    tools.ruler_bearing_deg = NormalizeBearing(tools.ruler_bearing_deg);
    if (const std::string* text = Find(values, "RulerLat")) {
        tools.ruler_anchor.lat = ParseDouble(*text, 0.0);
    }
    if (const std::string* text = Find(values, "RulerLon")) {
        tools.ruler_anchor.lon = ParseDouble(*text, 0.0);
    }
    if (const std::string* text = Find(values, "RulerPlaced")) {
        tools.ruler_placed = ParseFlag(*text);
    }
    if (const std::string* text = Find(values, "CompassEnabled")) {
        tools.compass_enabled = ParseFlag(*text);
    }
    if (const std::string* text = Find(values, "CompassRadiusNm")) {
        tools.compass_radius_nm = ParseDouble(*text, 2.0);
    }
    tools.compass_radius_nm = ClampedRadius(tools.compass_radius_nm);
    if (const std::string* text = Find(values, "CompassLat")) {
        tools.compass_center.lat = ParseDouble(*text, 0.0);
    }
    if (const std::string* text = Find(values, "CompassLon")) {
        tools.compass_center.lon = ParseDouble(*text, 0.0);
    }
    if (const std::string* text = Find(values, "CompassPlaced")) {
        tools.compass_placed = ParseFlag(*text);
    }
    if (const std::string* text = Find(values, "PanelX")) {
        tools.panel_x = ParseInt(*text, -1);
    }
    if (const std::string* text = Find(values, "PanelY")) {
        tools.panel_y = ParseInt(*text, -1);
    }
    if (const std::string* text = Find(values, "PanelOpen")) {
        tools.panel_open = ParseFlag(*text);
    }
    if (const std::string* text = Find(values, "KeepTogether")) {
        tools.keep_together = ParseFlag(*text);
    }
    if (const std::string* text = Find(values, "SnapEnabled")) {
        tools.snap_enabled = ParseFlag(*text);
    }
    return tools;
}

void AlignCoupled(ToolSession& tools) {
    if (!tools.keep_together) {
        return;
    }
    if (tools.ruler_placed && !tools.compass_placed) {
        tools.compass_center = tools.ruler_anchor;
        tools.compass_placed = true;
        return;
    }
    if (tools.compass_placed) {
        tools.ruler_anchor = tools.compass_center;
        tools.ruler_placed = true;
    }
}

void SetKeepTogether(ToolSession& tools, bool keep) {
    tools.keep_together = keep;
    if (keep) {
        AlignCoupled(tools);
    }
}

void PlaceIfNeeded(ToolSession& tools, LatLon fallback) {
    if (!FinitePoint(fallback)) {
        fallback = {};
    }
    if (tools.ruler_enabled && !tools.ruler_placed) {
        if (tools.keep_together && tools.compass_placed && FinitePoint(tools.compass_center)) {
            tools.ruler_anchor = tools.compass_center;
        } else {
            tools.ruler_anchor = fallback;
        }
        tools.ruler_placed = true;
    }
    if (tools.compass_enabled && !tools.compass_placed) {
        if (tools.keep_together && tools.ruler_placed && FinitePoint(tools.ruler_anchor)) {
            tools.compass_center = tools.ruler_anchor;
        } else {
            tools.compass_center = fallback;
        }
        tools.compass_placed = true;
    }
    AlignCoupled(tools);
}

void DragCoupledAnchor(ToolSession& tools, DragTarget target, LatLon moved) {
    if (!FinitePoint(moved)) {
        return;
    }
    if (target == DragTarget::Ruler) {
        tools.ruler_anchor = moved;
        tools.ruler_placed = true;
        if (tools.keep_together) {
            tools.compass_center = moved;
            tools.compass_placed = true;
        }
        return;
    }
    if (target == DragTarget::CompassCenter) {
        tools.compass_center = moved;
        tools.compass_placed = true;
        if (tools.keep_together) {
            tools.ruler_anchor = moved;
            tools.ruler_placed = true;
        }
    }
}

void SetCompassRadius(ToolSession& tools, double radius_nm) {
    if (!std::isfinite(radius_nm)) {
        return;
    }
    tools.compass_radius_nm = ClampedRadius(radius_nm);
}

double RadiusAfterRingDrag(double start_radius_nm, double grab_distance_nm, double pointer_distance_nm) {
    const double start = ClampedRadius(start_radius_nm);
    if (!std::isfinite(grab_distance_nm) || !std::isfinite(pointer_distance_nm)) {
        return start;
    }
    return ClampedRadius(start + (pointer_distance_nm - grab_distance_nm));
}

void CenterCoupledTool(ToolSession& tools, DragTarget which, LatLon chart_center) {
    if (!FinitePoint(chart_center)) {
        return;
    }
    const bool both = tools.keep_together;
    if (which != DragTarget::Ruler && which != DragTarget::CompassCenter) {
        return;
    }
    if (both || which == DragTarget::Ruler) {
        tools.ruler_anchor = chart_center;
        tools.ruler_placed = true;
        tools.ruler_enabled = true;
    }
    if (both || which == DragTarget::CompassCenter) {
        tools.compass_center = chart_center;
        tools.compass_placed = true;
        tools.compass_enabled = true;
    }
}

bool CenterChartDividersHere(ToolSession& tools, LatLon click) {
    if (!FinitePoint(click)) {
        return false;
    }
    tools.compass_center = click;
    tools.compass_placed = true;
    tools.compass_enabled = true;
    if (tools.keep_together) {
        tools.ruler_anchor = click;
        tools.ruler_placed = true;
    }
    return true;
}

}  // namespace navtools
