#pragma once

// Estado da régua e do compasso, sem wxWidgets.
// Com keep_together, os dois dividem o mesmo ponto geográfico: a loxodromia
// passa pelo centro do compasso. A marcação verdadeira e o raio não mudam
// quando um acompanha o outro.

#include "nav_geometry.h"

#include <cmath>
#include <map>
#include <string>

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
    int panel_x = -1;
    int panel_y = -1;
    bool panel_open = false;
};

// As chaves gravadas em /PlugIns/navtools_pi no wxFileConfig do OpenCPN.
inline constexpr const char* kPluginConfigKeys[] = {
    "RulerEnabled", "RulerBearing", "RulerLat",     "RulerLon",    "RulerPlaced", "CompassEnabled", "CompassRadiusNm",
    "CompassLat",   "CompassLon",   "CompassPlaced", "PanelX",     "PanelY",      "PanelOpen",      "KeepTogether",
    "SnapEnabled",
};

using ConfigValues = std::map<std::string, std::string>;

ConfigValues ExportPluginSettings(const ToolSession& tools);
ToolSession ImportPluginSettings(const ConfigValues& values);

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

// Arraste da linha ou da cruz. A circunferência não translada.
// Acoplados, os dois âncoras recebem exatamente o mesmo LatLon.
void DragCoupledAnchor(ToolSession& tools, DragTarget target, LatLon moved);

// Raio novo, vindo do spin ou da circunferência. Não mexe no centro nem na régua.
void SetCompassRadius(ToolSession& tools, double radius_nm);

// Raio depois de arrastar a circunferência, preservando a folga entre o
// clique inicial e o anel. Fora de 0,01–9999 NM, fica no limite.
double RadiusAfterRingDrag(double start_radius_nm, double grab_distance_nm, double pointer_distance_nm);

// Centralizar. Acoplados, qualquer um dos botões leva os dois ao centro da
// carta e liga os dois. Soltos, só o botão pedido se move e se liga.
void CenterCoupledTool(ToolSession& tools, DragTarget which, LatLon chart_center);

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

}  // namespace navtools
