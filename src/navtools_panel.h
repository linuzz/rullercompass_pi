#pragma once

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "mode_buttons.h"

#include <wx/bitmap.h>
#include <wx/frame.h>
#include <wx/timer.h>

class wxButton;
class wxCheckBox;
class wxPanel;
class wxScrolledWindow;
class wxStaticText;
class wxBoxSizer;
class ModeIconButton;
class DecimalSpin;
class wxEventFilter;

struct PencilListEntry {
    std::string id;
    std::string name;
    std::string summary;
    bool visible = true;
};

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
    virtual void OnSavePencilMark() = 0;
    virtual void OnCancelPencilSelect() = 0;
    virtual void OnQuickErbl() = 0;
    virtual void OnPencilVisible(const std::string& id, bool visible) = 0;
    virtual void OnPencilCenterChart(const std::string& id) = 0;
    virtual void OnPencilRename(const std::string& id, const std::string& name) = 0;
    virtual void OnPencilDelete(const std::string& id) = 0;
    virtual void OnPencilDeleteAll() = 0;
    // No Android, o painel arma o próximo toque na carta. No desktop o botão
    // não existe e isto não é chamado; o menu de contexto continua o caminho.
    virtual void OnCenterErblTouch(bool armed) = 0;
    // Escala de tamanho da tela (1 no desktop; densidade no Android).
    virtual double UiScale() const { return 1.0; }
    // Ícone de modo de data/icons/<name>.svg em side x side pixels; vazio se
    // o arquivo não existe ou não abre (o botão mostra só a legenda).
    virtual wxBitmap ModeIconBitmap(const char* name, int side) {
        (void)name;
        (void)side;
        return wxBitmap();
    }
};

class NavToolsPanel : public wxFrame {
public:
    NavToolsPanel(wxWindow* parent, NavToolsHost* host, const NavToolsState& state);
    ~NavToolsPanel() override;

    void AllowDestroy();
    void SetEnabledFlags(bool ruler, bool compass);
    void SetRadiusNm(double radius_nm);
    void SetBearingDeg(double bearing_deg);
    void SetChartLock(bool checked);
    void SetShipCentreMode(bool centred);
    void RestyleModeButtons();
    // Shift, Ctrl e Alt presos (desktop): Snap, Lock e Adjust mostram o modo em vigor.
    void SetHeldModifiers(bool shift, bool ctrl, bool alt);
    void SetPencilMarks(const std::vector<PencilListEntry>& entries);
    void SetPencilArmed(bool armed);
    void SetCenterTouchArmed(bool armed);
    void KeepInsideWorkArea();

private:
    void UpdateReadouts();
    void OnRulerToggle(wxCommandEvent& event);
    void OnCompassToggle(wxCommandEvent& event);
    void OnKeepTogetherToggle(wxCommandEvent& event);
    void OnSnapToggle(wxCommandEvent& event);
    void OnAdjustDragToggle(wxCommandEvent& event);
    void OnChartLockToggle(wxCommandEvent& event);
    void OnCentred(wxCommandEvent& event);
    bool FlipMode(ModeIconButton* button);
    void OnRulerCenter(wxCommandEvent& event);
    void OnCompassCenter(wxCommandEvent& event);
    void OnClose(wxCloseEvent& event);
    void PublishBearing();
    void PublishRadius();
    void OnSaveMark(wxCommandEvent& event);
    void OnQuickErbl(wxCommandEvent& event);
    void OnToggleMarks(wxCommandEvent& event);
    void OnPencilShow(wxCommandEvent& event);
    void OnPencilCenter(wxCommandEvent& event);
    void OnPencilEdit(wxCommandEvent& event);
    void OnPencilDelete(wxCommandEvent& event);
    void OnPencilDeleteAll(wxCommandEvent& event);
    void OnCenterHere(wxCommandEvent& event);
    void ApplyTouchMarksLayout();
    wxCheckBox* AddCheck(wxWindow* parent, wxSizer* sizer, const wxString& label, int bottom_gap);
    void WrapTouchLabels(int width);
    bool TapLabel(wxWindow* label);
    void TapBox(wxCheckBox* box, const char* why);
    void RequestTouchRepaint(int delay_ms = 0);
    void NoteTouch(const wxString& text);
    void ScrollPage(int direction);
    void RebuildPencilList();
    void ApplyPencilList(const std::vector<PencilListEntry>& entries);
    const std::string* PencilIdOf(wxWindow* window) const;

    NavToolsHost* m_host = nullptr;
    bool m_updating = false;
    bool m_allow_destroy = false;
    wxCheckBox* m_ruler = nullptr;
    wxCheckBox* m_compass = nullptr;
    ModeIconButton* m_together = nullptr;
    ModeIconButton* m_snap = nullptr;
    ModeIconButton* m_adjust = nullptr;
    ModeIconButton* m_chart_lock = nullptr;
    ModeIconButton* m_cent = nullptr;
    std::vector<ModeIconButton*> m_mode_buttons;
    navtools::ModeModifiers m_held;
    DecimalSpin* m_bearing = nullptr;
    DecimalSpin* m_radius = nullptr;
    wxStaticText* m_bearing_readout = nullptr;
    wxStaticText* m_radius_readout = nullptr;
    wxButton* m_ruler_center = nullptr;
    wxButton* m_compass_center = nullptr;
    wxButton* m_save_mark = nullptr;
    wxButton* m_quick = nullptr;
    wxButton* m_toggle_marks = nullptr;
    wxButton* m_center_here = nullptr;
    wxButton* m_close = nullptr;
    std::vector<std::pair<wxStaticText*, wxString>> m_touch_labels;
    std::vector<std::pair<wxStaticText*, wxCheckBox*>> m_label_boxes;
    wxWindow* m_controls_host = nullptr;
    wxScrolledWindow* m_controls_scroll = nullptr;
    // Android: registra no opencpn.log onde os toques chegam (diagnóstico).
    std::unique_ptr<wxEventFilter> m_touch_log;
    // Android: barra fixa (▲ ▼ Close) acima do conteúdo.
    wxPanel* m_touch_bar = nullptr;
    wxBoxSizer* m_touch_outer = nullptr;
    bool m_repaint_pending = false;
    // Android: redesenho adiado para mudanças em sequência (arrasto na carta).
    wxTimer m_repaint_timer;
    // Android: desliga o aviso do teclado (Qt) quando o painel some.
    std::function<void()> m_disconnect_keyboard;
    // Android: lista de marcações dentro da rolagem; largura de quebra dos textos.
    wxWindow* m_marks_list = nullptr;
    int m_touch_wrap = 0;
    wxPanel* m_controls = nullptr;
    wxPanel* m_marks_side = nullptr;
    wxScrolledWindow* m_marks_scroll = nullptr;
    wxBoxSizer* m_marks_rows = nullptr;
    wxStaticText* m_marks_empty = nullptr;
    wxButton* m_delete_all = nullptr;
    bool m_marks_open = false;
    bool m_pencil_armed = false;
    bool m_center_touch_armed = false;
    int m_pencil_generation = 0;
    std::vector<PencilListEntry> m_pencil_entries;
    std::vector<std::string> m_row_ids;
};
