#pragma once

// Marcação gravada do ERBL ("traço a lápis").
// A geometria fica em latitude e longitude no instante da gravação. Pan, zoom
// e o modo CENT não a movem, e ela não entra no hit-test da ferramenta viva.
//
// EBL sem VRM: não há raio, então não há círculo nem arco. A marcação gravada
// é a loxodromia infinita pela âncora. Na tela, o lado da marcação verdadeira
// é contínuo e o recíproco é tracejado, os dois recortados no retângulo da
// carta. O rótulo é só a marcação em graus.

#include "nav_geometry.h"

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
};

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
