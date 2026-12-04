#pragma once

// Marcação gravada do ERBL ("traço a lápis").
// A geometria fica em latitude e longitude no instante da gravação. Pan, zoom
// e o modo CENT não a movem, e ela não entra no hit-test da ferramenta viva.
//
// Marcações novas guardam a área escolhida na carta (quadrilátero geográfico
// do retângulo, ou círculo) e desenham só o trecho da EBL e/ou do VRM que cai
// dentro dela. O lado da marcação verdadeira é contínuo e o recíproco é
// tracejado. Os rótulos não ficam fixos: o range e a marcação aparecem no hover.
//
// Um registro antigo, sem área, continua com o corte de quando foi gravado.

#include "nav_geometry.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace navtools {

inline constexpr double kPencilCoupledFactor = 1.05;
inline constexpr double kPencilSeparatedFactor = 1.25;
inline constexpr double kPencilArcSpanDeg = 15.0;
// Acopladas, ou centros a menos desta distância, usam o traço de 1,05 × raio.
inline constexpr double kPencilSameCenterNm = 0.005;
// |distância mínima − raio| até este piso (ou 0,01% do raio, o que for maior)
// conta como tangência: um arco só.
inline constexpr double kPencilTangentNm = 0.01;
inline constexpr double kPencilDashPx = 12.0;
inline constexpr double kPencilGapPx = 8.0;

enum class PencilKind { Coupled, Separated, VrmOnly, EblOnly };

// Legacy: registro anterior a seleção de área, desenhado com o corte antigo.
// Quad: quatro cantos geográficos do retângulo, na ordem do contorno.
// Circle: centro e raio em NM, convertidos na hora do clique ou do toque.
enum class PencilAreaKind { Legacy, Quad, Circle };

struct PencilArea {
    PencilAreaKind kind = PencilAreaKind::Legacy;
    LatLon corner[4]{};
    LatLon circle_center{};
    double circle_radius_nm = 0;
};

struct PencilMark {
    std::string id;
    std::string name;
    bool visible = true;
    double created_unix = 0;
    PencilKind kind = PencilKind::EblOnly;
    double bearing_deg = 0;
    double radius_nm = 0;
    LatLon ebl_anchor{};
    LatLon vrm_center{};
    PencilArea area{};
};

// Caixa geográfica alinhada a latitude e longitude, sem cruzar a antimeridiana.
inline PencilArea MakeGeoBox(double south, double north, double west, double east) {
    if (south > north) {
        const double swap = south;
        south = north;
        north = swap;
    }
    PencilArea area;
    area.kind = PencilAreaKind::Quad;
    area.corner[0] = {south, west};
    area.corner[1] = {south, east};
    area.corner[2] = {north, east};
    area.corner[3] = {north, west};
    return area;
}

inline PencilArea MakeGeoQuad(LatLon a, LatLon b, LatLon c, LatLon d) {
    PencilArea area;
    area.kind = PencilAreaKind::Quad;
    area.corner[0] = a;
    area.corner[1] = b;
    area.corner[2] = c;
    area.corner[3] = d;
    return area;
}

inline PencilArea MakeGeoCircle(LatLon center, double radius_nm) {
    PencilArea area;
    area.kind = PencilAreaKind::Circle;
    area.circle_center = center;
    area.circle_radius_nm = radius_nm;
    return area;
}

// Abaixo disto o gesto ainda é clique ou toque, não um retângulo.
inline constexpr double kAreaDragSlopPx = 8.0;
// Círculo do clique: 2 cm na tela. PPI fora de uma faixa razoável cai no
// fallback de 96, multiplicado pela escala do display quando o PPI falta.
inline constexpr double kPencilClickCm = 2.0;
inline constexpr double kPencilFallbackPpi = 96.0;
inline constexpr double kPencilHoverPx = 8.0;

inline double PencilClickRadiusPx(double ppi, double content_scale) {
    double scale = 1.0;
    if (std::isfinite(content_scale) && content_scale >= 0.5 && content_scale <= 8.0) {
        scale = content_scale;
    }
    double use_ppi = ppi;
    if (!std::isfinite(use_ppi) || use_ppi < 36.0 || use_ppi > 800.0) {
        use_ppi = kPencilFallbackPpi * scale;
    }
    return (kPencilClickCm / 2.54) * use_ppi;
}

// Modo de seleção. Toggle arma e, de novo, cancela. Esc cancela. O ponteiro
// para baixo começa o gesto; soltar sem passar do limiar grava o círculo, e
// soltar depois do limiar grava o retângulo. O modo acaba no soltar.
enum class AreaPhase { Idle, Armed, Down };

struct AreaGesture {
    AreaPhase phase = AreaPhase::Idle;
    Vec2 origin{};
    Vec2 current{};
    bool moved = false;
};

enum class AreaEvent { Toggle, Cancel, PointerDown, PointerMove, PointerUp };

struct AreaUpdate {
    AreaGesture gesture;
    bool consume = false;
    bool preview = false;
    RectD preview_rect{};
    bool commit_quad = false;
    bool commit_circle = false;
    Vec2 commit_point{};
    RectD commit_rect{};
};

inline RectD RectFromCorners(Vec2 a, Vec2 b) {
    RectD rect;
    rect.xmin = std::min(a.x, b.x);
    rect.ymin = std::min(a.y, b.y);
    rect.xmax = std::max(a.x, b.x);
    rect.ymax = std::max(a.y, b.y);
    return rect;
}

inline AreaUpdate AdvanceAreaGesture(AreaGesture gesture, AreaEvent event, Vec2 pointer, double slop_px = kAreaDragSlopPx) {
    AreaUpdate update;
    if (!(slop_px > 0.0)) {
        slop_px = kAreaDragSlopPx;
    }
    if (event == AreaEvent::Cancel || (event == AreaEvent::Toggle && gesture.phase != AreaPhase::Idle)) {
        update.gesture = {};
        update.consume = event == AreaEvent::Toggle;
        return update;
    }
    if (event == AreaEvent::Toggle) {
        update.gesture.phase = AreaPhase::Armed;
        update.consume = true;
        return update;
    }
    if (gesture.phase == AreaPhase::Idle) {
        update.gesture = gesture;
        return update;
    }
    if (event == AreaEvent::PointerDown && gesture.phase == AreaPhase::Armed) {
        gesture.phase = AreaPhase::Down;
        gesture.origin = pointer;
        gesture.current = pointer;
        gesture.moved = false;
        update.gesture = gesture;
        update.consume = true;
        return update;
    }
    if (gesture.phase == AreaPhase::Down && event == AreaEvent::PointerMove) {
        gesture.current = pointer;
        const double distance = std::hypot(pointer.x - gesture.origin.x, pointer.y - gesture.origin.y);
        if (distance > slop_px) {
            gesture.moved = true;
        }
        update.gesture = gesture;
        update.consume = true;
        if (gesture.moved) {
            update.preview = true;
            update.preview_rect = RectFromCorners(gesture.origin, gesture.current);
        }
        return update;
    }
    if (gesture.phase == AreaPhase::Down && event == AreaEvent::PointerUp) {
        update.consume = true;
        if (gesture.moved || std::hypot(pointer.x - gesture.origin.x, pointer.y - gesture.origin.y) > slop_px) {
            update.commit_quad = true;
            update.commit_rect = RectFromCorners(gesture.origin, pointer);
        } else {
            update.commit_circle = true;
            update.commit_point = gesture.origin;
        }
        update.gesture = {};
        return update;
    }
    update.gesture = gesture;
    return update;
}

struct PencilArc {
    double center_bearing_deg = 0;
    double span_deg = kPencilArcSpanDeg;
    std::vector<LatLon> samples;
};

// Figura geográfica, antes da projeção. Os comprimentos são de loxodromia.
struct PencilGeometry {
    PencilKind kind = PencilKind::EblOnly;
    LatLon foot{};
    double bearing_deg = 0;
    double radius_nm = 0;
    bool has_forward = false;
    LatLon forward_end{};
    bool has_back = false;
    LatLon back_end{};
    bool infinite_line = false;
    bool full_circle = false;
    LatLon circle_center{};
    std::vector<PencilArc> arcs;
    std::string bearing_label;
    std::string radius_label;
};

struct PencilDrawLabel {
    Vec2 px{};
    std::string text;
};

// Traços já partidos: `solid` contínuo e `dashed` em pedaços de ~12 px com
// folga de ~8 px, para o DC e o OpenGL desenharem o mesmo tracejado.
struct PencilDraw {
    std::vector<ScreenPolyline> solid;
    std::vector<ScreenPolyline> dashed;
    std::vector<PencilDrawLabel> labels;

    bool empty() const { return solid.empty() && dashed.empty() && labels.empty(); }
};

enum class PencilScheme { Day, Dusk, Night };

struct PencilRgb {
    int r = 0;
    int g = 0;
    int b = 0;
};

struct PencilPalette {
    PencilRgb ink{};
    PencilRgb text{};
    PencilRgb label_bg{};
    PencilRgb halo{};
};

PencilPalette PencilPaletteFor(PencilScheme scheme);

// Pé da perpendicular, no plano da Mercator, do ponto à loxodromia. É o mesmo
// pé que o snap usa na tela: o zoom e a rotação da carta não o mudam.
LatLon RhumbFoot(LatLon line_point, double bearing_deg, LatLon point);

PencilGeometry DescribePencil(const PencilMark& mark);

// "045.0° / 225.0°", "2.5 NM", ou os dois, conforme o que a marcação guardou.
// O ponto decimal é o inglês.
std::string PencilHoverText(const PencilMark& mark);

struct PencilHit {
    bool hit = false;
    std::string id;
    std::string text;
};

// Distância ao traço sólido ou tracejado. O limiar é o da régua viva, 8 px.
PencilHit HitTestPencilMarks(const std::vector<PencilMark>& marks,
                             Vec2 mouse,
                             const ViewFrame& view,
                             const Projector& project,
                             double threshold_px = kPencilHoverPx);

// Caixinha ao lado do ponteiro, dentro da carta. Só entra no desenho no hover.
PencilDrawLabel HoverLabelFor(Vec2 mouse, const std::string& text, const ViewFrame& view);

std::vector<ScreenPolyline> DashPolyline(const std::vector<Vec2>& points, double dash_px, double gap_px);

PencilDraw ProjectPencilMarks(const std::vector<PencilMark>& marks,
                              const ViewFrame& view,
                              const Projector& project,
                              int circle_segments = 96);

// "ERBL 1\n045.0° / 225.0°  2.5 NM\n2026-12-03 13:29 UTC"
// VRM sozinho omite os graus. EBL sozinha omite as NM. O ponto decimal é o inglês.
std::string PencilMarkSummary(const PencilMark& mark);
std::string FormatUtcMinute(double unix_seconds);

// Ponto em que a carta deve centralizar: o centro do VRM, a âncora da EBL
// sozinha, ou o meio (no plano da Mercator) entre o centro e o pé quando os
// dois estão separados.
LatLon PencilFocus(const PencilMark& mark);

std::string SerializePencilMarks(const std::vector<PencilMark>& marks, int next_seq);
bool DeserializePencilMarks(const std::string& text, std::vector<PencilMark>& marks, int& next_seq);

}  // namespace navtools
