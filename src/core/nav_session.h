#pragma once

// Estado da régua e do compasso, sem wxWidgets.
// Com keep_together, os dois dividem o mesmo ponto geográfico: a loxodromia
// passa pelo centro do compasso. A marcação verdadeira e o raio não mudam
// quando um acompanha o outro.

#include "nav_geometry.h"
#include "pencil_mark.h"

#include <cmath>
#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace navtools {

struct ToolSession {
    bool ruler_enabled = false;
    bool ruler_placed = false;
    LatLon ruler_anchor;
    double ruler_bearing_deg = 0;
    bool compass_enabled = false;
    bool compass_placed = false;
    LatLon compass_center;
    double compass_radius_nm = 2;
    bool keep_together = false;
    bool snap_enabled = false;
    // Sem Alt: arrastar move. Marcado, a linha gira a marcação e a circunferência muda o raio.
    bool adjust_on_drag = false;
    int panel_x = -1;
    int panel_y = -1;
    bool panel_open = false;
    // Marcações gravadas. Não seguem o navio e não são arrastáveis.
    // Some da carta com o diálogo (panel_open) e volta com a visibilidade de cada uma.
    std::vector<PencilMark> pencil_marks;
    int pencil_seq = 1;
};

// As chaves gravadas em /PlugIns/navtools_pi no wxFileConfig do OpenCPN.
inline constexpr const char* kPluginConfigKeys[] = {
    "RulerEnabled", "RulerBearing", "RulerLat",     "RulerLon",    "RulerPlaced", "CompassEnabled", "CompassRadiusNm",
    "CompassLat",   "CompassLon",   "CompassPlaced", "PanelX",     "PanelY",      "PanelOpen",      "KeepTogether",
    "SnapEnabled",  "AdjustOnDrag", "PencilMarks",
};

using ConfigValues = std::map<std::string, std::string>;

ConfigValues ExportPluginSettings(const ToolSession& tools);
ToolSession ImportPluginSettings(const ConfigValues& values);

// Ponto e vírgula são o mesmo separador decimal. "233,5" e "233.5" valem 233.5;
// "0,23" e "0.23" valem 0.23. Se os dois aparecerem, o último é o decimal e o
// outro sai (milhar). false se não houver número ou se sobrar texto.
bool ParseFlexibleDecimal(const std::string& text, double& value);

// Reescreve o texto para o separador que o controle aceita ('.' ou ',').
// "233," com '.' vira "233."; "0.23" com ',' vira "0,23". Texto incompleto
// ("-", "233,", "1e-") permanece digitável. Lixo volta sem troca de separador.
std::string DecimalTextForSeparator(const std::string& text, char accepted);

// Texto depois de digitar '.' ou ',' em [from, to). A seleção é substituída.
// Sem seleção, se já há separador, ele vira o caractere digitado e os
// dígitos ficam: "233.0" + ',' é "233,0" em qualquer posição do cursor.
// Sem separador, o caractere entra no cursor. A vírgula aparece sem
// selecionar o número que já está formatado.
struct DecimalEdit {
    std::string text;
    std::size_t cursor = 0;
};

DecimalEdit ApplyDecimalSeparator(const std::string& text, std::size_t from, std::size_t to, char typed);

// "233,5" e "0.23" substituem o campo inteiro. false se não for um número.
// O texto devolvido guarda o separador que o usuário colou.
bool DecimalPasteReplacement(const std::string& clipboard, std::string& replacement);

// Último '.' ou ',' do texto. Sem separador, devolve fallback ('.' ou ',').
char DecimalSeparatorIn(const std::string& text, char fallback);

// Valor com casas fixas e separador explícito, independente do locale do C.
// FormatFixedDecimal(233.0, 1, ',') == "233,0"; (2.5, 2, '.') == "2.50".
std::string FormatFixedDecimal(double value, int digits, char separator);

// Exibição de graus, milhas e do número já formatado nos campos. A digitação
// e a colagem continuam aceitando '.' e ','.
inline constexpr char kDisplayedDecimalSeparator = '.';

// Liga ou desliga o acoplamento. Ao ligar, alinha na hora.
// Se os dois já têm posição, a régua vai para o centro do compasso.
// Se só a régua tem posição, o compasso vai para a régua.
// Desligar não separa os pontos: os arrastes seguintes é que ficam independentes.
void SetKeepTogether(ToolSession& tools, bool keep);
void AlignCoupled(ToolSession& tools);

// Dá a primeira posição a quem está ligado e ainda não foi colocado.
// Com o acoplamento, quem ainda não tem posição copia a do outro; se nenhum
// tem, os dois nascem no fallback (o centro da carta).
void PlaceIfNeeded(ToolSession& tools, LatLon fallback);

// Arraste que translada a linha ou a cruz. A circunferência não entra aqui:
// no modo mover, ApplyDragMotion chama este método com a cruz, para o centro
// acompanhar o mouse sem perder o offset do clique. Acoplados, os dois
// âncoras recebem exatamente o mesmo LatLon.
void DragCoupledAnchor(ToolSession& tools, DragTarget target, LatLon moved);

// Raio novo, vindo do spin ou da circunferência. Não mexe no centro nem na régua.
void SetCompassRadius(ToolSession& tools, double radius_nm);

// Raio depois de arrastar a circunferência, preservando a folga entre o
// clique inicial e o anel. Fora de 0,01–9999 NM, fica no limite.
double RadiusAfterRingDrag(double start_radius_nm, double grab_distance_nm, double pointer_distance_nm);

// Centralizar. Acoplados, qualquer um dos botões leva os dois ao centro da
// carta e liga os dois. Soltos, só o botão pedido se move e se liga.
void CenterCoupledTool(ToolSession& tools, DragTarget which, LatLon chart_center);

// O usuário abriu o diálogo Ferramentas náuticas. As duas ferramentas ficam
// visíveis e no centro do viewport. A marcação, o raio, o acoplamento, o snap,
// o ajuste e a posição da janela não mudam. panel_open fica true.
// Centro não finito não move as âncoras e deixa as duas ocultas: o chamador
// tenta de novo quando o viewport chegar. Devolve true quando centralizou.
bool ShowToolsCentered(ToolSession& tools, LatLon chart_center);

// O usuário fechou o diálogo ou soltou o botão da barra. A linha e o círculo
// somem da carta. As âncoras, a marcação, o raio, o acoplamento, o snap, o
// ajuste e a posição da janela ficam. panel_open fica false. As marcações
// gravadas também somem da carta, porque o desenho exige panel_open, e a
// visibilidade de cada uma não muda.
void HideToolsForClosedDialog(ToolSession& tools);

// Grava o trecho da EBL e/ou do VRM vivos que cai na área. false se não há
// ferramenta ligada e colocada, se a área não serve, ou se o recorte fica
// vazio: a sessão não muda. O nome nasce "ERBL N". As ferramentas vivas ficam
// onde estão, para a marcação seguinte.
bool SavePencilMark(ToolSession& tools, const PencilArea& area, double created_unix);

// Entrada rápida: o foco começa no raio, com o texto selecionado. Enter ou Tab
// no raio aplica o valor e passa para a marcação verdadeira, também selecionada.
// Enter na marcação aplica o valor. Tab na marcação não é consumido.
enum class QuickField { Range, Bearing };

struct QuickStep {
    bool apply_range = false;
    bool apply_bearing = false;
    bool focus_range = false;
    bool focus_bearing = false;
    bool select_all = false;
    bool consume_key = false;
};

inline QuickStep BeginQuickErbl() {
    QuickStep step;
    step.focus_range = true;
    step.select_all = true;
    return step;
}

inline QuickStep QuickErblKey(QuickField field, bool enter, bool tab) {
    QuickStep step;
    if (field == QuickField::Range && (enter || tab)) {
        step.apply_range = true;
        step.focus_bearing = true;
        step.select_all = true;
        step.consume_key = true;
        return step;
    }
    if (field == QuickField::Bearing && enter && !tab) {
        step.apply_bearing = true;
        step.consume_key = true;
    }
    return step;
}
bool SetPencilVisible(ToolSession& tools, const std::string& id, bool visible);
bool RenamePencilMark(ToolSession& tools, const std::string& id, const std::string& name);
bool DeletePencilMark(ToolSession& tools, const std::string& id);
void DeleteAllPencilMarks(ToolSession& tools);

// Vazio com o diálogo fechado. Com ele aberto, só as marcações visíveis.
std::vector<PencilMark> PencilMarksOnChart(const ToolSession& tools);

// Modo da carta em relação ao próprio navio. Não entra no wxFileConfig:
// abrir o diálogo começa sempre em Off centred.
enum class ShipCentreMode { OffCentred, Centred };

inline ShipCentreMode ShipCentreModeOnDialogOpen() { return ShipCentreMode::OffCentred; }

// Fix válido: latitude e longitude finitas, latitude em [-90, 90].
// A longitude é normalizada para [-180, 180].
struct OwnshipFix {
    bool valid = false;
    LatLon position{};
};

inline OwnshipFix MakeOwnshipFix(double lat, double lon) {
    OwnshipFix fix;
    if (!std::isfinite(lat) || !std::isfinite(lon) || lat < -90.0 || lat > 90.0) {
        return fix;
    }
    fix.valid = true;
    fix.position.lat = lat;
    fix.position.lon = NormalizeLongitude(lon);
    return fix;
}

// Leva as duas âncoras ao navio. Marcação, raio, acoplamento e os checkboxes
// de cada ferramenta não mudam. Fix inválido não move nada.
inline bool PlaceAnchorsOnOwnship(ToolSession& tools, OwnshipFix fix) {
    if (!fix.valid || !std::isfinite(fix.position.lat) || !std::isfinite(fix.position.lon)) {
        return false;
    }
    tools.ruler_anchor = fix.position;
    tools.ruler_placed = true;
    tools.compass_center = fix.position;
    tools.compass_placed = true;
    return true;
}

// Entrar em Centred com fix válido: as duas ferramentas aparecem no navio.
inline bool EngageShipCentre(ToolSession& tools, OwnshipFix fix) {
    if (!PlaceAnchorsOnOwnship(tools, fix)) {
        return false;
    }
    tools.ruler_enabled = true;
    tools.compass_enabled = true;
    return true;
}

// Só acompanha o navio enquanto o modo é Centred.
inline bool FollowOwnship(ToolSession& tools, ShipCentreMode mode, OwnshipFix fix) {
    if (mode != ShipCentreMode::Centred) {
        return false;
    }
    return PlaceAnchorsOnOwnship(tools, fix);
}

// Ícones CENT / OFF CENT (IMO MSC.1/Circ.1609, anexo, tabela de funções).
// x cresce para a direita e y para cima. No CENT a mira e o casco dividem o
// centro. No OFF CENT a mira fica acima-esquerda e o casco abaixo-direita.
struct ModeIconLayout {
    Vec2 crosshair{};
    Vec2 ship{};
};

inline ModeIconLayout ModeIconLayoutFor(ShipCentreMode mode) {
    if (mode == ShipCentreMode::OffCentred) {
        return {{-1.0, 1.0}, {1.0, -1.0}};
    }
    return {};
}

// Casco visto de cima, proa em +y, antes de girar para nordeste.
inline constexpr int kShipHullCount = 5;

inline void ShipHullLocal(double xs[kShipHullCount], double ys[kShipHullCount]) {
    const double x[kShipHullCount] = {0.0, 0.42, 0.34, -0.34, -0.42};
    const double y[kShipHullCount] = {0.95, 0.05, -0.75, -0.75, 0.05};
    for (int i = 0; i < kShipHullCount; ++i) {
        xs[i] = x[i];
        ys[i] = y[i];
    }
}

// Gira o casco para a proa apontar a nordeste (x > 0 e y > 0).
inline Vec2 RotateHullToNorthEast(double x, double y) {
    constexpr double k = 0.7071067811865476;
    return {x * k + y * k, -x * k + y * k};
}

struct CrosshairTick {
    Vec2 from{};
    Vec2 to{};
};

// Quatro traços, um em cada lado, sem se encontrarem no centro.
inline void FourCrosshairTicks(Vec2 center, CrosshairTick ticks[4]) {
    constexpr double gap = 0.85;
    constexpr double length = 0.70;
    ticks[0] = {{center.x, center.y + gap}, {center.x, center.y + gap + length}};
    ticks[1] = {{center.x, center.y - gap}, {center.x, center.y - gap - length}};
    ticks[2] = {{center.x - gap, center.y}, {center.x - gap - length, center.y}};
    ticks[3] = {{center.x + gap, center.y}, {center.x + gap + length, center.y}};
}

// Texto exato do item no menu de contexto da carta (OpenCPN).
inline constexpr char kCenterErblLabel[] = "Center ERBL here";

// Center ERBL here. A régua (EBL) e o compasso (VRM) vão os dois para o ponto
// do clique e ficam visíveis, com ou sem keep_together. A marcação, o raio e
// o acoplamento não mudam. panel_open fica true: o diálogo abre nesse ponto.
// Quem abre pelo botão da barra usa ShowToolsCentered, no centro do viewport;
// esta função não recebe esse centro e não pode trocar o clique por ele.
// Ponto não finito não altera a sessão. Devolve false nesse caso.
bool CenterErblHere(ToolSession& tools, LatLon click);

// O usuário escolheu uma posição fixa na carta. CENT e OFF CENT acabam em OFF CENT.
inline ShipCentreMode ShipCentreAfterErblCenter(ShipCentreMode) { return ShipCentreMode::OffCentred; }

// Sem Alt e com o checkbox desmarcado, arrastar move. Com Alt ou com o
// checkbox, a linha gira a marcação e a circunferência muda o raio.
// A cruz sempre move o centro.
enum class DragMotion { None, MoveRuler, MoveCompass, AdjustRadius, AdjustBearing };

inline DragMotion DragMotionFor(DragTarget target, bool alt_down, bool adjust_on_drag) {
    const bool adjust = alt_down || adjust_on_drag;
    switch (target) {
        case DragTarget::Ruler:
            return adjust ? DragMotion::AdjustBearing : DragMotion::MoveRuler;
        case DragTarget::CompassRing:
            return adjust ? DragMotion::AdjustRadius : DragMotion::MoveCompass;
        case DragTarget::CompassCenter:
            return DragMotion::MoveCompass;
        case DragTarget::None:
            return DragMotion::None;
    }
    return DragMotion::None;
}

// Arrastar para mover a linha, a circunferência ou o centro solta o navio,
// para o arraste seguir o ponteiro. Ajustar raio ou marcação não solta.
inline ShipCentreMode ShipCentreAfterDrag(ShipCentreMode mode, DragMotion motion) {
    if (mode == ShipCentreMode::Centred &&
        (motion == DragMotion::MoveRuler || motion == DragMotion::MoveCompass)) {
        return ShipCentreMode::OffCentred;
    }
    return mode;
}

// Amostra de um movimento do ponteiro. `moved_ll` já inclui o offset do clique
// (MovedAnchorPixel desprojetado) e, se o snap estiver ativo, o encaixe.
// `anchor_px` é a âncora da régua projetada agora, em torno da qual a linha gira.
struct DragSample {
    LatLon moved_ll{};
    double grab_radius_nm = 0;
    double grab_distance_nm = 0;
    double pointer_distance_nm = 0;
    Vec2 anchor_px{};
    Vec2 pointer_px{};
    double rotation_rad = 0;
};

enum class DragFeedback { None, Moved, Radius, Bearing };

// Aplica um passo de arraste. Mover a circunferência translada o centro e
// preserva o raio. Ajustar a circunferência só muda o raio. Ajustar a linha
// só muda a marcação, em torno da âncora.
DragFeedback ApplyDragMotion(ToolSession& tools, DragTarget target, bool alt_down, const DragSample& sample);

// O snap só age com as duas ferramentas visíveis e o acoplamento desligado.
// Vale com o checkbox marcado ou com Shift preso neste arraste.
inline bool SnapGestureActive(const ToolSession& tools, bool shift_down) {
    if (tools.keep_together) {
        return false;
    }
    if (!tools.ruler_enabled || !tools.ruler_placed || !tools.compass_enabled || !tools.compass_placed) {
        return false;
    }
    if (!(tools.compass_radius_nm >= 0.01)) {
        return false;
    }
    return shift_down || tools.snap_enabled;
}

// Travamento para o clique atravessar a ferramenta e chegar na carta.
// 10 minutos, contados por um relógio injetado em segundos. Não entra no
// wxFileConfig: a sessão seguinte sempre começa destravada.
inline constexpr double kChartLockSeconds = 600.0;

struct ChartLockState {
    bool checked = false;
    double started_at = 0;
};

struct PointerDecision {
    bool pass_to_chart = false;
    bool end_drag = false;
};

inline ChartLockState ArmChartLock(double now_seconds) {
    ChartLockState state;
    state.checked = true;
    state.started_at = now_seconds;
    return state;
}

inline ChartLockState DisarmChartLock() { return {}; }

inline bool ChartLockStillChecked(const ChartLockState& state, double now_seconds) {
    if (!state.checked || !std::isfinite(now_seconds) || !std::isfinite(state.started_at)) {
        return false;
    }
    return now_seconds < state.started_at + kChartLockSeconds;
}

inline ChartLockState AdvanceChartLock(const ChartLockState& state, double now_seconds) {
    if (!ChartLockStillChecked(state, now_seconds)) {
        return {};
    }
    return state;
}

inline bool ChartPointerBlocked(const ChartLockState& state, bool ctrl_down, double now_seconds) {
    return ctrl_down || ChartLockStillChecked(state, now_seconds);
}

// Com Ctrl ou com o checkbox ainda dentro dos 10 minutos, o MouseEventHook
// devolve o evento à carta. Se havia arraste, ele termina.
inline PointerDecision DecideChartPointer(bool dragging, const ChartLockState& state, bool ctrl_down, double now_seconds) {
    PointerDecision decision;
    if (ChartPointerBlocked(state, ctrl_down, now_seconds)) {
        decision.pass_to_chart = true;
        decision.end_drag = dragging;
    }
    return decision;
}

// Diálogo fechado: o plugin não fica com o clique nem com o arraste da carta.
// Um arraste em curso termina. O botão direito não passa por aqui — quem chama
// grava a coordenada antes e continua devolvendo o evento, para o menu da
// carta abrir. Com o diálogo aberto, esta decisão não mexe no evento: a trava
// e o hit-test seguem como estavam.
inline PointerDecision DecideDialogPointer(bool dialog_open, bool dragging) {
    PointerDecision decision;
    if (!dialog_open) {
        decision.pass_to_chart = true;
        decision.end_drag = dragging;
    }
    return decision;
}

// O botão direito que abre o menu da carta não é consumido: com a carta
// travada ou com Ctrl, DecideChartPointer pede para devolver o evento, e o
// gancho só registra a coordenada. O OpenCPN continua chamando SetCursorLatLon
// enquanto o ponteiro anda do ponto do clique até o item do menu, então o
// centro usado na escolha é o RightDown (GetCanvasLLPix), não o cursor vivo.
struct ChartClickCapture {
    bool has_right_click = false;
    LatLon right_click;
    bool has_cursor = false;
    LatLon cursor;
    bool frozen = false;
    LatLon frozen_point;
};

inline bool FiniteChartPoint(LatLon point) { return std::isfinite(point.lat) && std::isfinite(point.lon); }

// Novo RightDown. Apaga o clique e o congelamento anteriores. Se a conversão
// do pixel falhar, o PrepareContextMenu cai no cursor daquele instante.
inline void BeginChartRightClick(ChartClickCapture& capture) {
    capture.has_right_click = false;
    capture.frozen = false;
}

inline void RememberChartRightClick(ChartClickCapture& capture, LatLon point) {
    if (!FiniteChartPoint(point)) {
        return;
    }
    capture.right_click = point;
    capture.has_right_click = true;
    capture.frozen = false;
}

inline void RememberCursorLatLon(ChartClickCapture& capture, LatLon point) {
    if (!FiniteChartPoint(point)) {
        return;
    }
    capture.cursor = point;
    capture.has_cursor = true;
}

// PrepareContextMenu, ainda no ponto em que o menu vai abrir. O RightDown
// ganha do cursor. Sem ele, congela o SetCursorLatLon atual para o ponteiro
// poder se mover sobre o menu sem mudar o centro.
inline void FreezeChartClick(ChartClickCapture& capture) {
    if (capture.has_right_click && FiniteChartPoint(capture.right_click)) {
        capture.frozen_point = capture.right_click;
        capture.frozen = true;
        return;
    }
    if (capture.has_cursor && FiniteChartPoint(capture.cursor)) {
        capture.frozen_point = capture.cursor;
        capture.frozen = true;
    }
}

// Ponto em que a régua e o compasso devem ser centralizados. Ordem: menu já
// preparado, RightDown, cursor (fallback).
inline bool ChartClickAnchor(const ChartClickCapture& capture, LatLon& out) {
    if (capture.frozen && FiniteChartPoint(capture.frozen_point)) {
        out = capture.frozen_point;
        return true;
    }
    if (capture.has_right_click && FiniteChartPoint(capture.right_click)) {
        out = capture.right_click;
        return true;
    }
    if (capture.has_cursor && FiniteChartPoint(capture.cursor)) {
        out = capture.cursor;
        return true;
    }
    return false;
}

}  // namespace navtools
