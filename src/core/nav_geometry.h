#pragma once

#include <cmath>

// Geometria náutica sem dependência de wxWidgets ou do OpenCPN.
// A régua é uma loxodromia (marcação verdadeira constante, reta na Mercator).
// O compasso é um círculo geodésico sobre a esfera em que 1' de latitude = 1 NM.

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

#include "display_scale.h"

namespace navtools {

constexpr double kPi = 3.141592653589793238462643383279502884;
// Raio tal que um minuto de arco de latitude mede exatamente 1 milha náutica.
constexpr double kEarthRadiusNm = 180.0 * 60.0 / kPi;
constexpr double kMetersPerNauticalMile = 1852.0;
constexpr double kEarthRadiusMeters = kEarthRadiusNm * kMetersPerNauticalMile;

struct LatLon {
    double lat = 0;
    double lon = 0;
};

struct Vec2 {
    double x = 0;
    double y = 0;

    Vec2 operator+(Vec2 other) const { return {x + other.x, y + other.y}; }
    Vec2 operator-(Vec2 other) const { return {x - other.x, y - other.y}; }
    Vec2 operator*(double scale) const { return {x * scale, y * scale}; }
};

struct RectD {
    double xmin = 0;
    double ymin = 0;
    double xmax = 0;
    double ymax = 0;

    bool Contains(Vec2 point) const {
        return point.x >= xmin && point.x <= xmax && point.y >= ymin && point.y <= ymax;
    }

    double Width() const { return xmax - xmin; }
    double Height() const { return ymax - ymin; }
};

struct ViewFrame {
    RectD bounds;
    double view_scale_ppm = 0;  // pixels por metro, como PlugIn_ViewPort::view_scale_ppm
    double rotation_rad = 0;    // rotação da carta, convenção do OpenCPN (ver ScreenDirection)
    // Tamanhos de tela (rótulos, folgas, deslocamentos) multiplicados por isto.
    // 1 no desktop; no Android, a densidade da tela (ver display_scale.h).
    double ui_scale = 1.0;
};

// Marcação em [0, 360). Valores não finitos viram 0.
double NormalizeBearing(double degrees);
double ReciprocalBearing(double degrees);
// Longitude em (-180, 180].
double NormalizeLongitude(double degrees);
// Marcação arredondada ao décimo, com 360.0 colapsado para 0.0.
double RoundedBearingTenth(double degrees);

// "045.0° / 225.0°". O ponto decimal é o do padrão inglês, em qualquer locale.
std::string FormatBearingPair(double bearing_deg);
// "2.5 NM", "10 NM", "0.50" com no máximo duas casas e zeros finais removidos.
// O ponto decimal é o do padrão inglês, em qualquer locale.
std::string FormatRadiusNm(double radius_nm);

LatLon GeodesicDestination(LatLon from, double bearing_deg, double distance_nm);
double GeodesicDistanceNm(LatLon from, LatLon to);
LatLon RhumbDestination(LatLon from, double bearing_deg, double distance_nm);

// Amostras no sentido horário a partir do norte verdadeiro. Não repete o ponto de fechamento.
std::vector<LatLon> GeodesicCircle(LatLon center, double radius_nm, int segments);

// Quebra um anel quando a longitude salta mais de 180° (cruzamento da antimeridiana).
std::vector<std::vector<LatLon>> SplitRingOnDateline(const std::vector<LatLon>& ring);

// Direção de tela (x para leste, y para baixo) de uma marcação verdadeira.
// Reproduz a rotação usada pelo OpenCPN antes de converter norte/leste em pixels:
//   leste'  = leste * cos(rot) + norte * sin(rot)
//   norte'  = norte * cos(rot) - leste * sin(rot)
//   tela    = (leste', -norte')
// Na Mercator a loxodromia é reta com esse ângulo. O vetor não depende do zoom
// nem do arredondamento de wxPoint.
Vec2 ScreenDirectionFromTrueBearing(double bearing_deg, double rotation_rad);

// Abaixo desta distância o vetor âncora→cursor não define marcação estável.
inline constexpr double kBearingDragMinPx = 4.0;

// Marcação verdadeira do vetor de tela do ponteiro a partir da âncora,
// desfazendo `rotation_rad`. false se o ponteiro está a menos de `min_px`
// (ou se o vetor não é finito).
bool TrueBearingFromScreenPoint(Vec2 anchor_px,
                                Vec2 pointer_px,
                                double rotation_rad,
                                double& out_bearing_deg,
                                double min_px = kBearingDragMinPx);

// Marcação ao girar a régua em torno da âncora. Perto da âncora, devolve a
// marcação anterior. Entre a direção do ponteiro e a recíproca, fica a mais
// próxima da marcação anterior, para o rótulo não pular 180°.
double BearingAfterLineDrag(double previous_bearing_deg,
                            Vec2 anchor_px,
                            Vec2 pointer_px,
                            double rotation_rad,
                            double min_px = kBearingDragMinPx);

bool ClipInfiniteLine(Vec2 point, Vec2 direction, RectD rect, Vec2& out_a, Vec2& out_b);
bool ClipSegmentToRect(Vec2 a, Vec2 b, RectD rect, Vec2& out_a, Vec2& out_b);

double DistancePointToSegment(Vec2 point, Vec2 a, Vec2 b);

struct ScreenPolyline {
    std::vector<Vec2> points;
};

double DistancePointToPolylines(Vec2 point, const std::vector<ScreenPolyline>& lines);
std::vector<ScreenPolyline> ClipPolyline(const std::vector<Vec2>& points, RectD rect, bool closed);
std::vector<std::vector<Vec2>> SplitOnScreenJump(const std::vector<Vec2>& points, double max_jump_px);

// Ponto do rótulo, deslocado para o lado da linha e mantido dentro do retângulo.
Vec2 RulerLabelPoint(Vec2 a, Vec2 b, double offset_px, RectD rect);

// Caixinha do rótulo em pixels de tela, com origem no canto superior esquerdo.
// A estimativa é folgada para um texto de 9–10 px mais o padding do desenho,
// para afastar os rótulos sem medir a fonte no wxWidgets.
struct LabelExtent {
    double width = 0;
    double height = 0;
};

// `scale` multiplica a caixinha estimada para o desktop (1 no desktop).
LabelExtent EstimateLabelExtent(const std::string& text, double scale = 1.0);

// `gap_px` é a folga mínima entre as caixinhas.
bool LabelBoxesOverlap(Vec2 origin_a, LabelExtent extent_a, Vec2 origin_b, LabelExtent extent_b, double gap_px = 0);

double PixelSpanToNm(double pixels, double view_scale_ppm);
double ViewportDiagonalNm(const ViewFrame& view);

enum class DragTarget { None, Ruler, CompassCenter, CompassRing };

struct HitThresholds {
    double ruler_px = 8.0;
    double center_px = 14.0;
    double ring_px = 8.0;
};

inline constexpr HitThresholds kDefaultHit{};

// Tolerâncias do dedo no Android: as do desktop vezes a escala da tela.
inline HitThresholds ScaledHit(double scale) {
    const double s = std::isfinite(scale) && scale > 0.0 ? scale : 1.0;
    return HitThresholds{kDefaultHit.ruler_px * s, kDefaultHit.center_px * s, kDefaultHit.ring_px * s};
}

// Dedo: a ponta cobre alguns milímetros. Reta e circunferência pegam a até
// 4,5 mm, a cruz a até 6 mm; nunca menos que as do desktop escaladas.
constexpr double kTouchLineMm = 4.5;
constexpr double kTouchCenterMm = 6.0;

inline HitThresholds TouchHit(double scale) {
    const HitThresholds base = ScaledHit(scale);
    return HitThresholds{std::max(base.ruler_px, TouchPx(kTouchLineMm, scale)),
                         std::max(base.center_px, TouchPx(kTouchCenterMm, scale)),
                         std::max(base.ring_px, TouchPx(kTouchLineMm, scale))};
}

// Grudar e a folga do arrasto de área, no dedo.
constexpr double kTouchSnapMm = 5.0;
constexpr double kTouchSlopMm = 3.0;

struct OverlayModel {
    bool ruler_visible = false;
    Vec2 ruler_a;
    Vec2 ruler_b;
    Vec2 ruler_label_px;
    std::string ruler_label;

    bool compass_visible = false;
    Vec2 compass_center{};
    bool compass_center_on_screen = false;
    std::vector<ScreenPolyline> compass_parts;
    Vec2 compass_label_px;
    std::string compass_label;
};

struct ToolState {
    bool ruler_enabled = false;
    LatLon ruler_anchor;
    double ruler_bearing_deg = 0;
    bool compass_enabled = false;
    LatLon compass_center;
    double compass_radius_nm = 2;
};

using Projector = std::function<Vec2(LatLon)>;

// Projeta a régua e o compasso para a tela. `project` posiciona a âncora
// (GetDoubleCanvasPixLL no plugin, Mercator esférica nos testes). A direção
// da reta é ScreenDirectionFromTrueBearing, não a corda entre dois pixels.
OverlayModel BuildOverlay(const ToolState& tools,
                          const ViewFrame& view,
                          const Projector& project,
                          int circle_segments = 180);

DragTarget HitTestOverlay(const OverlayModel& model, Vec2 mouse, HitThresholds thresholds = kDefaultHit);

// Novo pixel da âncora quando o cursor vai de grab_px para mouse_px.
Vec2 MovedAnchorPixel(Vec2 anchor_px, Vec2 grab_px, Vec2 mouse_px);

using Unprojector = std::function<LatLon(Vec2)>;

// `coarse` pode ser a inversa do pixel inteiro mais próximo: GetCanvasLLPix só
// recebe wxPoint. Sem este ajuste, a lat/lon gravada é a do pixel vizinho e,
// ao redesenhar com a projeção em ponto flutuante, a reta fica até meio pixel
// fora da cruz ou da tangente. Em zoom out o círculo ocupa poucos pixels e
// essa folga aparece. O resultado é levado de volta a `pixel` por `project`.
LatLon MatchProjectedPixel(Vec2 pixel, LatLon coarse, const Projector& project);

LatLon DragGeographicAnchor(LatLon anchor,
                            Vec2 grab_px,
                            Vec2 mouse_px,
                            const Projector& project,
                            const Unprojector& unproject);

// Folga em pixels para grudar a régua no centro ou na tangente do compasso.
inline constexpr double kSnapThresholdPx = 16.0;

enum class SnapTarget { None, Center, MinSide, MaxSide };

struct OffsetSnap {
    bool snapped = false;
    SnapTarget target = SnapTarget::None;
    double offset = 0;
};

// Extensão do anel projetado ao longo de uma normal unitária, medida a partir
// de `origin` (a cruz do centro). Pontos muito longe, como um salto de
// antimeridiana, não entram na conta.
struct NormalSpan {
    double min_offset = 0;
    double max_offset = 0;
    bool valid = false;
};

Vec2 UnitLeftNormal(Vec2 direction);
NormalSpan CircleSupportAlongNormal(Vec2 origin, const std::vector<Vec2>& ring_px, Vec2 unit_normal);

// Entre 0, `min_side` e `max_side`, escolhe o mais perto de `proposed_offset`
// se a distância em pixels for menor ou igual ao limiar. Empate fica com o centro.
OffsetSnap ChooseSnapOffset(double proposed_offset, double min_side, double max_side, double threshold_px);

// Direção de tela da loxodromia. É ScreenDirectionFromTrueBearing, a mesma da
// reta desenhada, para o snap não divergir da régua quando o zoom muda.
// `project` permanece na assinatura e não entra no cálculo.
Vec2 BearingScreenDirection(LatLon origin, double bearing_deg, double rotation_rad, const Projector& project);

// Gruda a âncora da régua na reta que passa pela cruz ou na tangente visual do
// círculo geodésico projetado. Fora do limiar, devolve `proposed_anchor`.
LatLon SnapRulerToCompass(LatLon proposed_anchor,
                          double bearing_deg,
                          LatLon compass_center,
                          double radius_nm,
                          const Projector& project,
                          const Unprojector& unproject,
                          double rotation_rad,
                          double threshold_px = kSnapThresholdPx,
                          int circle_segments = 180);

// Gruda o centro do compasso na régua ou numa posição em que o círculo
// projetado tangencia a linha. Fora do limiar, devolve `proposed_center`.
LatLon SnapCompassToRuler(LatLon proposed_center,
                          double radius_nm,
                          LatLon ruler_anchor,
                          double bearing_deg,
                          const Projector& project,
                          const Unprojector& unproject,
                          double rotation_rad,
                          double threshold_px = kSnapThresholdPx,
                          int circle_segments = 180);

// Mercator esférica de teste, alinhada a ScreenDirectionFromTrueBearing.
// Não substitui GetCanvasPixLL em tempo de execução.
class MercatorView {
public:
    LatLon center;
    double view_scale_ppm = 1.0;
    double rotation_rad = 0;
    double width = 100;
    double height = 100;

    Vec2 Project(LatLon point) const;
    LatLon Unproject(Vec2 pixel) const;
    ViewFrame Frame() const;
};

}  // namespace navtools
