#pragma once

#include <wx/frame.h>

class wxButton;
class wxCheckBox;
class wxStaticText;
class ShipCentreButton;
class DecimalSpin;

struct NavToolsState {
    bool ruler_enabled = false;
    double ruler_bearing_deg = 0;
    bool compass_enabled = false;
    double compass_radius_nm = 2.0;
    bool keep_together = false;
    bool snap_enabled = false;
    bool adjust_on_drag = false;
};

class NavToolsHost {
public:
    virtual ~NavToolsHost() = default;
    virtual void OnRulerEnabled(bool enabled) = 0;
    virtual void OnRulerBearing(double degrees) = 0;
    virtual void OnRulerCenter() = 0;
    virtual void OnCompassEnabled(bool enabled) = 0;
    virtual void OnCompassRadius(double radius_nm) = 0;
    virtual void OnCompassCenter() = 0;
    virtual void OnKeepTogether(bool enabled) = 0;
    virtual void OnSnapEnabled(bool enabled) = 0;
    virtual void OnAdjustOnDrag(bool enabled) = 0;
    virtual void OnChartLock(bool checked) = 0;
    virtual void OnShipCentreMode(bool centred) = 0;
    virtual void OnPanelClosed() = 0;
};

class NavToolsPanel : public wxFrame {
public:
    NavToolsPanel(wxWindow* parent, NavToolsHost* host, const NavToolsState& state);

    void AllowDestroy();
    void SetEnabledFlags(bool ruler, bool compass);
    void SetRadiusNm(double radius_nm);
    void SetBearingDeg(double bearing_deg);
    void SetChartLock(bool checked);
    void SetShipCentreMode(bool centred);
    void RestyleShipCentreButtons();

private:
    void UpdateReadouts();
    void OnRulerToggle(wxCommandEvent& event);
    void OnCompassToggle(wxCommandEvent& event);
    void OnKeepTogetherToggle(wxCommandEvent& event);
    void OnSnapToggle(wxCommandEvent& event);
    void OnAdjustDragToggle(wxCommandEvent& event);
    void OnChartLockToggle(wxCommandEvent& event);
    void OnCentred(wxCommandEvent& event);
    void OnOffCentred(wxCommandEvent& event);
    void OnRulerCenter(wxCommandEvent& event);
    void OnCompassCenter(wxCommandEvent& event);
    void OnClose(wxCloseEvent& event);
    void PublishBearing();
    void PublishRadius();

    NavToolsHost* m_host = nullptr;
    bool m_updating = false;
    bool m_allow_destroy = false;
    wxCheckBox* m_ruler = nullptr;
    wxCheckBox* m_compass = nullptr;
    wxCheckBox* m_together = nullptr;
    wxCheckBox* m_snap = nullptr;
    wxCheckBox* m_adjust = nullptr;
    wxCheckBox* m_chart_lock = nullptr;
    ShipCentreButton* m_cent = nullptr;
    ShipCentreButton* m_offcent = nullptr;
    DecimalSpin* m_bearing = nullptr;
    DecimalSpin* m_radius = nullptr;
    wxStaticText* m_bearing_readout = nullptr;
    wxStaticText* m_radius_readout = nullptr;
    wxButton* m_ruler_center = nullptr;
    wxButton* m_compass_center = nullptr;
};
