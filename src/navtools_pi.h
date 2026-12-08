#pragma once

#include "nav_geometry.h"
#include "nav_session.h"
#include "navtools_panel.h"
#include "ocpn_headers.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

#include <wx/eventfilter.h>

struct ChartLockTimer;

class navtools_pi : public opencpn_plugin_118, public NavToolsHost {
public:
    explicit navtools_pi(void* plugin_manager);
    ~navtools_pi() override;

    int Init() override;
    bool DeInit() override;
    void LateInit() override;

    int GetAPIVersionMajor() override;
    int GetAPIVersionMinor() override;
    int GetPlugInVersionMajor() override;
    int GetPlugInVersionMinor() override;
    int GetPlugInVersionPatch() override;
    int GetPlugInVersionPost() override;
    const char* GetPlugInVersionPre() override;
    const char* GetPlugInVersionBuild() override;

    wxBitmap* GetPlugInBitmap() override;
    wxString GetCommonName() override;
    wxString GetShortDescription() override;
    wxString GetLongDescription() override;
    int GetToolbarToolCount() override;
    void OnToolbarToolCallback(int id) override;

    void SetColorScheme(PI_ColorScheme scheme) override;
    void SetCurrentViewPort(PlugIn_ViewPort& viewport) override;
    void SetCursorLatLon(double lat, double lon) override;
    void SetPositionFix(PlugIn_Position_Fix& pfix) override;
    void SetPositionFixEx(PlugIn_Position_Fix_Ex& pfix) override;
    void OnContextMenuItemCallback(int id) override;
    void PrepareContextMenu(int canvas_index) override;

    bool RenderOverlay(wxDC& dc, PlugIn_ViewPort* viewport) override;
    bool RenderGLOverlay(wxGLContext* context, PlugIn_ViewPort* viewport) override;
    bool RenderOverlayMultiCanvas(wxDC& dc, PlugIn_ViewPort* viewport, int canvas_index, int priority) override;
    bool RenderGLOverlayMultiCanvas(wxGLContext* context, PlugIn_ViewPort* viewport, int canvas_index, int priority) override;
    bool MouseEventHook(wxMouseEvent& event) override;
    bool KeyboardEventHook(wxKeyEvent& event) override;
    void TrackHeldModifiers(bool shift, bool ctrl, bool alt);

    void OnRulerEnabled(bool enabled) override;
    void OnRulerBearing(double degrees) override;
    void OnRulerCenter() override;
    void OnCompassEnabled(bool enabled) override;
    void OnCompassRadius(double radius_nm) override;
    void OnCompassCenter() override;
    void OnKeepTogether(bool enabled) override;
    void OnSnapEnabled(bool enabled) override;
    void OnAdjustOnDrag(bool enabled) override;
    void OnChartLock(bool checked) override;
    void OnShipCentreMode(bool centred) override;
    void OnPanelClosed() override;
    void OnSavePencilMark() override;
    void OnCancelPencilSelect() override;
    void OnQuickErbl() override;
    void OnPencilVisible(const std::string& id, bool visible) override;
    void OnPencilCenterChart(const std::string& id) override;
    void OnPencilRename(const std::string& id, const std::string& name) override;
    void OnPencilDelete(const std::string& id) override;
    void OnPencilDeleteAll() override;
    void OnCenterErblTouch(bool armed) override;

private:
    navtools::ToolSession Snapshot() const;
    void ApplySession(const navtools::ToolSession& tools);
    navtools::LatLon SnapDrag(navtools::DragTarget target,
                              navtools::LatLon proposed,
                              const PlugIn_ViewPort& viewport) const;
    void LoadConfig();
    void SaveConfig();
    void EnsurePanel();
    void ShowPanel(bool show, bool center_on_chart);
    bool DialogIsOpen() const;
    void ResetShipCentreMode();
    void NoteOwnship(double lat, double lon);
    void ApplyOwnship(bool engage);
    void ReassertOwnshipAnchors();
    void Remember(PlugIn_ViewPort* viewport);
    void EnsureAnchors();
    const PlugIn_ViewPort* ViewportForInput() const;
    const PlugIn_ViewPort* ViewportForEvent(const wxMouseEvent& event) const;
    void CaptureChartRightClick(const wxMouseEvent& event);
    void CenterErblAt(navtools::LatLon where);
    wxWindow* Canvas() const;
    navtools::OverlayModel MakeModel(const PlugIn_ViewPort& viewport) const;
    navtools::PencilDraw MakePencil(const PlugIn_ViewPort& viewport) const;
    void SyncPencilPanel();
    void CancelAreaSelect();
    void ShowSelectCursor(bool on);
    void UpdatePencilHover(const wxMouseEvent& event);
    bool HandleAreaPointer(wxMouseEvent& event);
    void CommitAreaSelection(bool circle, navtools::Vec2 point, navtools::RectD rect);
    void ReleaseAreaCapture();
    double ClickRadiusPx() const;
    double UiScale() const override;
    wxBitmap ModeIconBitmap(const char* name, int side) override;
    const navtools::PencilMark* FindPencil(const std::string& id) const;
    void RefreshCanvases() const;
    void CancelDrag(bool save);
    void PollChartLock();
    void OnChartLockExpired();
    void StartChartLockTimer();
    void StopChartLockTimer();
    double LockNowSeconds() const;
    wxFont LabelFont() const;
    void EnsureLocaleCatalog();
    int InstallToolbarTool();

    bool m_locale_ready = false;
    int m_tool_id = -1;
    int m_center_dividers_id = -1;
    navtools::ChartClickCapture m_chart_click;
    bool m_shutting_down = false;
    bool m_panel_open = false;
    bool m_center_touch_armed = false;
    bool m_center_on_next_view = false;
    int m_panel_x = -1;
    int m_panel_y = -1;
    NavToolsPanel* m_panel = nullptr;

    bool m_ruler_enabled = false;
    bool m_ruler_placed = false;
    double m_bearing_deg = 0;
    navtools::LatLon m_ruler_anchor;

    bool m_compass_enabled = false;
    bool m_compass_placed = false;
    double m_radius_nm = 2;
    navtools::LatLon m_compass_center;
    bool m_keep_together = false;
    bool m_snap_enabled = false;
    bool m_adjust_on_drag = false;
    std::vector<navtools::PencilMark> m_pencil_marks;
    int m_pencil_seq = 1;
    navtools::AreaGesture m_area;
    bool m_area_preview = false;
    navtools::RectD m_area_rect{};
    bool m_area_captured = false;
    bool m_select_cursor = false;
    bool m_hover_on = false;
    std::string m_hover_text;
    std::string m_hover_id;
    navtools::Vec2 m_hover_px{};
    navtools::ShipCentreMode m_ship_centre = navtools::ShipCentreMode::OffCentred;
    navtools::OwnshipFix m_ownship_fix;
    bool m_ownship_holding = false;
    navtools::ChartLockState m_chart_lock;
    std::unique_ptr<ChartLockTimer> m_lock_timer;

    PI_ColorScheme m_scheme = PI_GLOBAL_COLOR_SCHEME_DAY;
    bool m_vp_valid = false;
    PlugIn_ViewPort m_viewport{};
    std::map<wxWindow*, PlugIn_ViewPort> m_viewports;

    navtools::DragTarget m_drag = navtools::DragTarget::None;
    // Android: bloqueia o arraste/zoom do OpenCPN na carta enquanto o plugin arrasta.
    std::unique_ptr<wxEventFilter> m_gesture_block;
    navtools::Vec2 m_grab_px;
    navtools::Vec2 m_grab_anchor_px;
    navtools::LatLon m_grab_ll;
    double m_grab_radius_nm = 0;
    double m_grab_distance_nm = 0;
};
