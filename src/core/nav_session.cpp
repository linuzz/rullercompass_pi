#include "nav_session.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <locale>
#include <sstream>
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
    // O stream padrão seguiria o locale e gravaria vírgula em português.
    // O valor fica com ponto, no padrão inglês. A leitura continua aceitando vírgula.
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out.precision(17);
    out << value;
    return out.str();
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
    double value = 0.0;
    if (!ParseFlexibleDecimal(text, value)) {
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

namespace {

bool IsDigit(char c) { return c >= '0' && c <= '9'; }

int CountChar(const std::string& text, char needle) {
    int count = 0;
    for (char c : text) {
        if (c == needle) {
            ++count;
        }
    }
    return count;
}

}  // namespace

std::string DecimalTextForSeparator(const std::string& text, char accepted) {
    if (accepted != '.' && accepted != ',') {
        accepted = '.';
    }
    const std::string trimmed = Trim(text);
    if (trimmed.empty()) {
        return {};
    }
    const int dots = CountChar(trimmed, '.');
    const int commas = CountChar(trimmed, ',');
    if (dots == 0 && commas == 0) {
        return trimmed;
    }
    // Dois pontos, ou duas vírgulas, sem o outro separador: não é um decimal só.
    if ((dots > 1 && commas == 0) || (commas > 1 && dots == 0)) {
        return trimmed;
    }

    size_t i = 0;
    std::string sign;
    if (trimmed[i] == '+' || trimmed[i] == '-') {
        sign.assign(1, trimmed[i]);
        ++i;
    }
    const size_t last_dot = trimmed.rfind('.');
    const size_t last_comma = trimmed.rfind(',');
    const size_t decimal_at = last_dot == std::string::npos ? last_comma
                             : last_comma == std::string::npos ? last_dot
                                                                : std::max(last_dot, last_comma);

    std::string mantissa;
    bool saw_digit = false;
    for (; i < trimmed.size(); ++i) {
        const char c = trimmed[i];
        if (IsDigit(c)) {
            mantissa.push_back(c);
            saw_digit = true;
            continue;
        }
        if ((c == '.' || c == ',') && i == decimal_at) {
            mantissa.push_back(accepted);
            continue;
        }
        if (c == '.' || c == ',') {
            continue;
        }
        break;
    }
    if (!saw_digit && mantissa.empty()) {
        return trimmed;
    }

    std::string exponent;
    if (i < trimmed.size() && (trimmed[i] == 'e' || trimmed[i] == 'E')) {
        const size_t exp_at = i;
        ++i;
        if (i < trimmed.size() && (trimmed[i] == '+' || trimmed[i] == '-')) {
            ++i;
        }
        const size_t digits_at = i;
        while (i < trimmed.size() && IsDigit(trimmed[i])) {
            ++i;
        }
        if (i != trimmed.size()) {
            return trimmed;
        }
        exponent = "e";
        exponent += trimmed.substr(exp_at + 1, digits_at - (exp_at + 1));
        exponent += trimmed.substr(digits_at);
    }
    if (i != trimmed.size()) {
        return trimmed;
    }
    return sign + mantissa + exponent;
}

bool ParseFlexibleDecimal(const std::string& text, double& value) {
    const std::string canonical = DecimalTextForSeparator(text, '.');
    if (canonical.empty()) {
        return false;
    }
    char* end = nullptr;
    const double parsed = std::strtod(canonical.c_str(), &end);
    if (end == canonical.c_str() || !std::isfinite(parsed)) {
        return false;
    }
    while (*end == ' ' || *end == '\t') {
        ++end;
    }
    if (*end != '\0') {
        return false;
    }
    value = parsed;
    return true;
}

namespace {

bool IsDecimalSeparator(char c) { return c == '.' || c == ','; }

std::size_t ClampIndex(std::size_t index, std::size_t length) { return index > length ? length : index; }

}  // namespace

char DecimalSeparatorIn(const std::string& text, char fallback) {
    if (fallback != '.' && fallback != ',') {
        fallback = '.';
    }
    const std::size_t pos = text.find_last_of(".,");
    if (pos == std::string::npos) {
        return fallback;
    }
    return text[pos];
}

DecimalEdit ApplyDecimalSeparator(const std::string& text, std::size_t from, std::size_t to, char typed) {
    if (typed != '.' && typed != ',') {
        typed = '.';
    }
    from = ClampIndex(from, text.size());
    to = ClampIndex(to, text.size());
    if (from > to) {
        std::swap(from, to);
    }

    std::string base = text;
    std::size_t cursor = from;
    if (from != to) {
        base.erase(from, to - from);
        cursor = from;
    }

    if (base.find_first_of(".,") == std::string::npos) {
        cursor = ClampIndex(cursor, base.size());
        base.insert(cursor, 1, typed);
        return {base, cursor + 1};
    }

    const std::size_t last = base.find_last_of(".,");
    std::string out;
    out.reserve(base.size());
    std::size_t placed = cursor;
    for (std::size_t i = 0; i < base.size(); ++i) {
        if (!IsDecimalSeparator(base[i])) {
            out.push_back(base[i]);
            continue;
        }
        if (i == last) {
            out.push_back(typed);
            continue;
        }
        if (i < cursor && placed > 0) {
            --placed;
        }
    }
    return {out, ClampIndex(placed, out.size())};
}

bool DecimalPasteReplacement(const std::string& clipboard, std::string& replacement) {
    double value = 0.0;
    if (!ParseFlexibleDecimal(clipboard, value)) {
        return false;
    }
    const char separator = DecimalSeparatorIn(clipboard, '.');
    const std::string cleaned = DecimalTextForSeparator(clipboard, separator);
    if (cleaned.empty()) {
        return false;
    }
    replacement = cleaned;
    return true;
}

std::string FormatFixedDecimal(double value, int digits, char separator) {
    if (separator != '.' && separator != ',') {
        separator = '.';
    }
    if (digits < 0) {
        digits = 0;
    }
    if (digits > 12) {
        digits = 12;
    }
    if (!std::isfinite(value)) {
        value = 0.0;
    }
    const bool negative = value < 0.0;
    double scale = 1.0;
    for (int i = 0; i < digits; ++i) {
        scale *= 10.0;
    }
    long long scaled = std::llround(std::fabs(value) * scale);
    if (scaled < 0) {
        scaled = 0;
    }
    std::string digits_only = std::to_string(static_cast<unsigned long long>(scaled));
    if (digits > 0) {
        if (digits_only.size() <= static_cast<std::size_t>(digits)) {
            digits_only.insert(0, static_cast<std::size_t>(digits) + 1 - digits_only.size(), '0');
        }
        digits_only.insert(digits_only.size() - static_cast<std::size_t>(digits), 1, separator);
    }
    if (negative && scaled != 0) {
        digits_only.insert(digits_only.begin(), '-');
    }
    return digits_only;
}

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
    values["AdjustOnDrag"] = Flag(tools.adjust_on_drag);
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
    if (const std::string* text = Find(values, "AdjustOnDrag")) {
        tools.adjust_on_drag = ParseFlag(*text);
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

DragFeedback ApplyDragMotion(ToolSession& tools, DragTarget target, bool alt_down, const DragSample& sample) {
    switch (DragMotionFor(target, alt_down, tools.adjust_on_drag)) {
        case DragMotion::MoveRuler:
            DragCoupledAnchor(tools, DragTarget::Ruler, sample.moved_ll);
            return DragFeedback::Moved;
        case DragMotion::MoveCompass:
            DragCoupledAnchor(tools, DragTarget::CompassCenter, sample.moved_ll);
            return DragFeedback::Moved;
        case DragMotion::AdjustRadius:
            SetCompassRadius(tools, RadiusAfterRingDrag(sample.grab_radius_nm, sample.grab_distance_nm, sample.pointer_distance_nm));
            return DragFeedback::Radius;
        case DragMotion::AdjustBearing:
            tools.ruler_bearing_deg =
                BearingAfterLineDrag(tools.ruler_bearing_deg, sample.anchor_px, sample.pointer_px, sample.rotation_rad);
            return DragFeedback::Bearing;
        case DragMotion::None:
            return DragFeedback::None;
    }
    return DragFeedback::None;
}

bool CenterErblHere(ToolSession& tools, LatLon click) {
    if (!FinitePoint(click)) {
        return false;
    }
    tools.ruler_anchor = click;
    tools.ruler_placed = true;
    tools.ruler_enabled = true;
    tools.compass_center = click;
    tools.compass_placed = true;
    tools.compass_enabled = true;
    tools.panel_open = true;
    return true;
}

bool ShowToolsCentered(ToolSession& tools, LatLon chart_center) {
    tools.panel_open = true;
    if (!FinitePoint(chart_center)) {
        tools.ruler_enabled = false;
        tools.compass_enabled = false;
        return false;
    }
    tools.ruler_enabled = true;
    tools.compass_enabled = true;
    tools.ruler_anchor = chart_center;
    tools.ruler_placed = true;
    tools.compass_center = chart_center;
    tools.compass_placed = true;
    return true;
}

void HideToolsForClosedDialog(ToolSession& tools) {
    tools.panel_open = false;
    tools.ruler_enabled = false;
    tools.compass_enabled = false;
}

}  // namespace navtools
