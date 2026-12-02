#include "navtools_pi.h"

#include "navtools_icon.xpm"
#include "overlay_draw.h"

#include <wx/app.h>
#include <wx/file.h>
#include <wx/fileconf.h>
#include <wx/filename.h>

#include <algorithm>
#include <cmath>

namespace {

wxString U8(const char* text) { return wxString::FromUTF8(text); }

constexpr char kToolbarSvg[] =
    "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"32\" height=\"32\" viewBox=\"0 0 32 32\">"
    "<rect width=\"32\" height=\"32\" rx=\"4\" fill=\"#f4f1ea\"/>"
    "<circle cx=\"16\" cy=\"16\" r=\"9\" fill=\"none\" stroke=\"#0e60b0\" stroke-width=\"2\"/>"
    "<path d=\"M16 9v4M16 19v4M9 16h4M19 16h4\" stroke=\"#0e60b0\" stroke-width=\"1.6\"/>"
    "<line x1=\"5\" y1=\"24\" x2=\"27\" y2=\"8\" stroke=\"#c4620c\" stroke-width=\"2.2\" stroke-linecap=\"round\"/>"
    "</svg>";

navtools::ChartScheme SchemeFrom(PI_ColorScheme scheme) {
    switch (scheme) {
        case PI_GLOBAL_COLOR_SCHEME_DUSK:
            return navtools::ChartScheme::Dusk;
        case PI_GLOBAL_COLOR_SCHEME_NIGHT:
            return navtools::ChartScheme::Night;
        case PI_GLOBAL_COLOR_SCHEME_RGB:
        case PI_GLOBAL_COLOR_SCHEME_DAY:
        case PI_N_COLOR_SCHEMES:
        default:
            return navtools::ChartScheme::Day;
    }
}

wxString ToolbarSvgPath() {
    wxFileName file(wxFileName::GetTempDir(), "navtools_pi_toolbar.svg");
    wxFile output(file.GetFullPath(), wxFile::write);
    if (output.IsOpened()) {
        output.Write(wxString::FromUTF8(kToolbarSvg));
        output.Close();
    }
    return file.GetFullPath();
}

#if defined(__WXMSW__)
#define NAVTOOLS_EXPORT __declspec(dllexport)
#else
#define NAVTOOLS_EXPORT __attribute__((visibility("default")))
#endif

}  // namespace

extern "C" NAVTOOLS_EXPORT opencpn_plugin* create_pi(void* plugin_manager) {
    return new navtools_pi(plugin_manager);
}

extern "C" NAVTOOLS_EXPORT void destroy_pi(opencpn_plugin* plugin) { delete plugin; }

navtools_pi::navtools_pi(void* plugin_manager) : opencpn_plugin_118(plugin_manager) {}

int navtools_pi::Init() {
    LoadConfig();
    m_tool_id = InstallToolbarTool();
    return WANTS_OVERLAY_CALLBACK | WANTS_OPENGL_OVERLAY_CALLBACK | WANTS_MOUSE_EVENTS | WANTS_CONFIG |
           INSTALLS_TOOLBAR_TOOL | WANTS_LATE_INIT;
}

bool navtools_pi::DeInit() {
    m_shutting_down = true;
    CancelDrag(false);
    SaveConfig();
    if (m_tool_id >= 0) {
        RemovePlugInTool(m_tool_id);
        m_tool_id = -1;
    }
    if (m_panel) {
        m_panel->AllowDestroy();
        m_panel->Destroy();
        m_panel = nullptr;
    }
    return true;
}

void navtools_pi::LateInit() {
    if (m_panel_open) {
        ShowPanel(true);
    }
}

int navtools_pi::GetAPIVersionMajor() { return 1; }
int navtools_pi::GetAPIVersionMinor() { return 18; }
int navtools_pi::GetPlugInVersionMajor() { return 1; }
int navtools_pi::GetPlugInVersionMinor() { return 0; }
int navtools_pi::GetPlugInVersionPatch() { return 1; }
int navtools_pi::GetPlugInVersionPost() { return 0; }
const char* navtools_pi::GetPlugInVersionPre() { return ""; }
const char* navtools_pi::GetPlugInVersionBuild() { return ""; }

wxBitmap* navtools_pi::GetPlugInBitmap() {
    static wxBitmap* bitmap = nullptr;
    if (!bitmap) {
        bitmap = new wxBitmap(navtools_xpm);
    }
    return bitmap;
}

wxString navtools_pi::GetCommonName() { return "NavTools"; }

wxString navtools_pi::GetShortDescription() { return U8("Régua paralela e compasso náutico"); }

wxString navtools_pi::GetLongDescription() {
    return U8(
        "Desenha sobre a carta uma régua paralela na marcação verdadeira escolhida "
        "e um compasso náutico com raio geodésico em milhas náuticas.\n\n"
        "Há uma régua e um compasso por vez. Os dois são arrastáveis e guardam a "
        "âncora em latitude e longitude, então acompanham o pan e o zoom.\n\n"
        "Versão " NAVTOOLS_VERSION ". API do OpenCPN 1.18. "
        "No Windows, a DLL é Win32 para o OpenCPN oficial 5.12.");
}

int navtools_pi::GetToolbarToolCount() { return 1; }

void navtools_pi::OnToolbarToolCallback(int) { ShowPanel(!(m_panel && m_panel->IsShown())); }

void navtools_pi::SetColorScheme(PI_ColorScheme scheme) {
    m_scheme = scheme;
    if (m_panel) {
        DimeWindow(m_panel);
    }
    RefreshCanvases();
}

void navtools_pi::SetCurrentViewPort(PlugIn_ViewPort& viewport) { Remember(&viewport); }

bool navtools_pi::RenderOverlay(wxDC& dc, PlugIn_ViewPort* viewport) {
    Remember(viewport);
    if (!viewport || (!m_ruler_enabled && !m_compass_enabled)) {
        return false;
    }
    navtools::OverlayModel model = MakeModel(*viewport);
    navtools::DrawOverlayDC(dc, model, SchemeFrom(m_scheme), LabelFont());
    return true;
}

bool navtools_pi::RenderGLOverlay(wxGLContext*, PlugIn_ViewPort* viewport) {
    Remember(viewport);
    if (!viewport || (!m_ruler_enabled && !m_compass_enabled)) {
        return false;
    }
    navtools::OverlayModel model = MakeModel(*viewport);
    navtools::DrawOverlayGL(model, SchemeFrom(m_scheme), LabelFont(), viewport->pix_width, viewport->pix_height);
    return true;
}

bool navtools_pi::RenderOverlayMultiCanvas(wxDC& dc, PlugIn_ViewPort* viewport, int, int priority) {
    if (priority != OVERLAY_LEGACY && priority != -1) {
        return false;
    }
    return RenderOverlay(dc, viewport);
}

bool navtools_pi::RenderGLOverlayMultiCanvas(wxGLContext* context, PlugIn_ViewPort* viewport, int, int priority) {
    if (priority != OVERLAY_LEGACY && priority != -1) {
        return false;
    }
    return RenderGLOverlay(context, viewport);
}

bool navtools_pi::MouseEventHook(wxMouseEvent& event) {
    if (event.GetWheelRotation() != 0) {
        CancelDrag(true);
        return false;
    }
    if (!(event.LeftDown() || event.LeftUp() || event.Dragging() || event.LeftDClick())) {
        return false;
    }
    const PlugIn_ViewPort* viewport = ViewportForInput();
    if (!viewport) {
        return false;
    }
    const navtools::Vec2 mouse{static_cast<double>(event.GetX()), static_cast<double>(event.GetY())};

    if (event.LeftDown() || event.LeftDClick()) {
        if (m_drag != navtools::DragTarget::None) {
            CancelDrag(true);
        }
        navtools::OverlayModel model = MakeModel(*viewport);
        const navtools::DragTarget hit = navtools::HitTestOverlay(model, mouse);
        if (hit == navtools::DragTarget::None) {
            return false;
        }
        m_drag = hit;
        m_grab_px = mouse;
        m_grab_ll = hit == navtools::DragTarget::Ruler ? m_ruler_anchor : m_compass_center;
        wxPoint anchor_px;
        GetCanvasPixLL(const_cast<PlugIn_ViewPort*>(viewport), &anchor_px, m_grab_ll.lat, m_grab_ll.lon);
        m_grab_anchor_px = {static_cast<double>(anchor_px.x), static_cast<double>(anchor_px.y)};
        wxWindow* canvas = Canvas();
        if (canvas && !canvas->HasCapture()) {
            canvas->CaptureMouse();
        }
        return true;
    }

    if (m_drag != navtools::DragTarget::None && (event.Dragging() || event.LeftIsDown())) {
        const navtools::Vec2 moved = navtools::MovedAnchorPixel(m_grab_anchor_px, m_grab_px, mouse);
        double lat = 0;
        double lon = 0;
        GetCanvasLLPix(const_cast<PlugIn_ViewPort*>(viewport),
                       wxPoint(static_cast<int>(std::lround(moved.x)), static_cast<int>(std::lround(moved.y))), &lat,
                       &lon);
        navtools::LatLon& anchor = m_drag == navtools::DragTarget::Ruler ? m_ruler_anchor : m_compass_center;
        anchor = {lat, lon};
        RefreshCanvases();
        return true;
    }

    if (event.LeftUp() && m_drag != navtools::DragTarget::None) {
        CancelDrag(true);
        return true;
    }
    return false;
}

void navtools_pi::OnRulerEnabled(bool enabled) {
    m_ruler_enabled = enabled;
    EnsureAnchors();
    SaveConfig();
    RefreshCanvases();
}

void navtools_pi::OnRulerBearing(double degrees) {
    m_bearing_deg = navtools::NormalizeBearing(degrees);
    SaveConfig();
    RefreshCanvases();
}

void navtools_pi::OnRulerCenter() {
    const PlugIn_ViewPort* viewport = ViewportForInput();
    if (!viewport && m_vp_valid) {
        viewport = &m_viewport;
    }
    if (!viewport) {
        return;
    }
    m_ruler_enabled = true;
    m_ruler_placed = true;
    m_ruler_anchor = {viewport->clat, viewport->clon};
    SaveConfig();
    RefreshCanvases();
}

void navtools_pi::OnCompassEnabled(bool enabled) {
    m_compass_enabled = enabled;
    EnsureAnchors();
    SaveConfig();
    RefreshCanvases();
}

void navtools_pi::OnCompassRadius(double radius_nm) {
    if (!std::isfinite(radius_nm)) {
        return;
    }
    m_radius_nm = std::clamp(radius_nm, 0.01, 9999.0);
    SaveConfig();
    RefreshCanvases();
}

void navtools_pi::OnCompassCenter() {
    const PlugIn_ViewPort* viewport = ViewportForInput();
    if (!viewport && m_vp_valid) {
        viewport = &m_viewport;
    }
    if (!viewport) {
        return;
    }
    m_compass_enabled = true;
    m_compass_placed = true;
    m_compass_center = {viewport->clat, viewport->clon};
    SaveConfig();
    RefreshCanvases();
}

void navtools_pi::OnPanelClosed() {
    if (m_shutting_down || !m_panel) {
        return;
    }
    const wxPoint position = m_panel->GetPosition();
    m_panel_x = position.x;
    m_panel_y = position.y;
    m_panel_open = false;
    if (m_tool_id >= 0) {
        SetToolbarItemState(m_tool_id, false);
    }
    SaveConfig();
}

void navtools_pi::LoadConfig() {
    wxFileConfig* config = GetOCPNConfigObject();
    if (!config) {
        return;
    }
    config->SetPath("/PlugIns/navtools_pi");
    auto flag = [&](const wxString& key, bool fallback) {
        long value = fallback ? 1 : 0;
        config->Read(key, &value, value);
        return value != 0;
    };
    m_ruler_enabled = flag("RulerEnabled", false);
    config->Read("RulerBearing", &m_bearing_deg, 0.0);
    m_bearing_deg = navtools::NormalizeBearing(m_bearing_deg);
    config->Read("RulerLat", &m_ruler_anchor.lat, 0.0);
    config->Read("RulerLon", &m_ruler_anchor.lon, 0.0);
    m_ruler_placed = flag("RulerPlaced", false);
    m_compass_enabled = flag("CompassEnabled", false);
    config->Read("CompassRadiusNm", &m_radius_nm, 2.0);
    if (!std::isfinite(m_radius_nm)) {
        m_radius_nm = 2.0;
    }
    m_radius_nm = std::clamp(m_radius_nm, 0.01, 9999.0);
    config->Read("CompassLat", &m_compass_center.lat, 0.0);
    config->Read("CompassLon", &m_compass_center.lon, 0.0);
    m_compass_placed = flag("CompassPlaced", false);
    long panel_x = -1;
    long panel_y = -1;
    config->Read("PanelX", &panel_x, -1);
    config->Read("PanelY", &panel_y, -1);
    m_panel_x = static_cast<int>(panel_x);
    m_panel_y = static_cast<int>(panel_y);
    m_panel_open = flag("PanelOpen", false);
}

void navtools_pi::SaveConfig() {
    wxFileConfig* config = GetOCPNConfigObject();
    if (!config) {
        return;
    }
    config->SetPath("/PlugIns/navtools_pi");
    config->Write("RulerEnabled", m_ruler_enabled ? 1 : 0);
    config->Write("RulerBearing", m_bearing_deg);
    config->Write("RulerLat", m_ruler_anchor.lat);
    config->Write("RulerLon", m_ruler_anchor.lon);
    config->Write("RulerPlaced", m_ruler_placed ? 1 : 0);
    config->Write("CompassEnabled", m_compass_enabled ? 1 : 0);
    config->Write("CompassRadiusNm", m_radius_nm);
    config->Write("CompassLat", m_compass_center.lat);
    config->Write("CompassLon", m_compass_center.lon);
    config->Write("CompassPlaced", m_compass_placed ? 1 : 0);
    config->Write("PanelX", m_panel_x);
    config->Write("PanelY", m_panel_y);
    config->Write("PanelOpen", m_panel_open ? 1 : 0);
    config->Flush();
}

void navtools_pi::EnsurePanel() {
    if (m_panel) {
        return;
    }
    NavToolsState state;
    state.ruler_enabled = m_ruler_enabled;
    state.ruler_bearing_deg = m_bearing_deg;
    state.compass_enabled = m_compass_enabled;
    state.compass_radius_nm = m_radius_nm;
    m_panel = new NavToolsPanel(Canvas(), this, state);
    DimeWindow(m_panel);
    if (m_panel_x >= 0 && m_panel_y >= 0) {
        m_panel->SetPosition(wxPoint(m_panel_x, m_panel_y));
    } else if (wxWindow* canvas = Canvas()) {
        m_panel->SetPosition(canvas->ClientToScreen(wxPoint(28, 28)));
    }
}

void navtools_pi::ShowPanel(bool show) {
    EnsurePanel();
    if (!m_panel) {
        return;
    }
    m_panel->Show(show);
    if (show) {
        m_panel->Raise();
    }
    m_panel_open = show;
    if (m_tool_id >= 0) {
        SetToolbarItemState(m_tool_id, show);
    }
    SaveConfig();
}

void navtools_pi::Remember(PlugIn_ViewPort* viewport) {
    if (!viewport || viewport->pix_width <= 0 || viewport->pix_height <= 0) {
        return;
    }
    m_viewport = *viewport;
    m_vp_valid = true;
    wxWindow* canvas = PluginGetOverlayRenderCanvas();
    if (!canvas) {
        canvas = GetOCPNCanvasWindow();
    }
    if (canvas) {
        m_viewports[canvas] = *viewport;
    }
    EnsureAnchors();
}

void navtools_pi::EnsureAnchors() {
    if (!m_vp_valid) {
        return;
    }
    if (m_ruler_enabled && !m_ruler_placed) {
        m_ruler_anchor = {m_viewport.clat, m_viewport.clon};
        m_ruler_placed = true;
    }
    if (m_compass_enabled && !m_compass_placed) {
        m_compass_center = {m_viewport.clat, m_viewport.clon};
        m_compass_placed = true;
    }
}

const PlugIn_ViewPort* navtools_pi::ViewportForInput() const {
    wxWindow* canvas = PluginGetFocusCanvas();
    if (!canvas) {
        canvas = GetOCPNCanvasWindow();
    }
    if (canvas) {
        const auto found = m_viewports.find(canvas);
        if (found != m_viewports.end()) {
            return &found->second;
        }
    }
    return m_vp_valid ? &m_viewport : nullptr;
}

wxWindow* navtools_pi::Canvas() const {
    wxWindow* canvas = PluginGetFocusCanvas();
    if (!canvas) {
        canvas = GetOCPNCanvasWindow();
    }
    if (!canvas && wxTheApp) {
        canvas = wxTheApp->GetTopWindow();
    }
    return canvas;
}

navtools::OverlayModel navtools_pi::MakeModel(const PlugIn_ViewPort& viewport) const {
    navtools::ToolState state;
    state.ruler_enabled = m_ruler_enabled && m_ruler_placed;
    state.ruler_anchor = m_ruler_anchor;
    state.ruler_bearing_deg = m_bearing_deg;
    state.compass_enabled = m_compass_enabled && m_compass_placed;
    state.compass_center = m_compass_center;
    state.compass_radius_nm = m_radius_nm;

    navtools::ViewFrame frame;
    frame.bounds = {0, 0, static_cast<double>(viewport.pix_width), static_cast<double>(viewport.pix_height)};
    frame.view_scale_ppm = viewport.view_scale_ppm;
    frame.rotation_rad = viewport.rotation;

    PlugIn_ViewPort copy = viewport;
    return navtools::BuildOverlay(state, frame, [&copy](navtools::LatLon point) {
        wxPoint pixel;
        GetCanvasPixLL(&copy, &pixel, point.lat, point.lon);
        return navtools::Vec2{static_cast<double>(pixel.x), static_cast<double>(pixel.y)};
    });
}

void navtools_pi::RefreshCanvases() const {
    if (m_viewports.empty()) {
        RequestRefresh(GetOCPNCanvasWindow());
        return;
    }
    for (const auto& entry : m_viewports) {
        RequestRefresh(entry.first);
    }
}

void navtools_pi::CancelDrag(bool save) {
    if (m_drag == navtools::DragTarget::None) {
        return;
    }
    m_drag = navtools::DragTarget::None;
    wxWindow* canvas = Canvas();
    if (canvas && canvas->HasCapture()) {
        canvas->ReleaseMouse();
    }
    if (save) {
        SaveConfig();
    }
}

wxFont navtools_pi::LabelFont() const {
    wxFont* font = OCPNGetFont("Dialog", 9);
    if (font && font->IsOk()) {
        return *font;
    }
    return wxFont(9, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
}

int navtools_pi::InstallToolbarTool() {
    const wxString svg = ToolbarSvgPath();
    const wxString tip = U8("Ferramentas náuticas");
    const wxString help = U8("Abre a régua paralela e o compasso náutico");
    int tool_id = -1;
    if (!svg.empty() && wxFileName::FileExists(svg)) {
        tool_id = InsertPlugInToolSVG(tip, svg, svg, svg, wxITEM_CHECK, tip, help, nullptr, -1, 0, this);
    }
    if (tool_id <= 0) {
        wxBitmap* bitmap = GetPlugInBitmap();
        tool_id = InsertPlugInTool(tip, bitmap, bitmap, wxITEM_CHECK, tip, help, nullptr, -1, 0, this);
    }
    return tool_id;
}
