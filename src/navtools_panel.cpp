#include "navtools_panel.h"

#include "nav_geometry.h"

#include <algorithm>
#include <cmath>

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>
#include <wx/stattext.h>

namespace {

wxString U8(const char* text) { return wxString::FromUTF8(text); }

}  // namespace

NavToolsPanel::NavToolsPanel(wxWindow* parent, NavToolsHost* host, const NavToolsState& state)
    : wxFrame(parent,
              wxID_ANY,
              U8("Ferramentas náuticas"),
              wxDefaultPosition,
              wxDefaultSize,
                      wxCAPTION | wxCLOSE_BOX | wxFRAME_TOOL_WINDOW | (parent ? wxFRAME_FLOAT_ON_PARENT : 0)),
      m_host(host) {
    auto* root = new wxBoxSizer(wxVERTICAL);
    auto* body = new wxPanel(this);
    auto* sizer = new wxBoxSizer(wxVERTICAL);

    m_together = new wxCheckBox(body, wxID_ANY, U8("Manter régua e compasso juntos"));
    m_together->SetValue(state.keep_together);
    m_together->SetToolTip(U8(
        "A régua passa pelo centro do compasso. Arrastar a linha ou a cruz move os dois; "
        "a circunferência só muda o raio. Centralizar leva os dois ao centro da carta."));
    sizer->Add(m_together, 0, wxBOTTOM, 2);

    m_snap = new wxCheckBox(body, wxID_ANY, U8("Grudar na tangente/centro (ou Shift)"));
    m_snap->SetValue(state.snap_enabled);
    m_snap->SetToolTip(U8(
        "Com as duas ferramentas soltas, a régua gruda no centro ou na tangente do compasso, "
        "e a cruz gruda na linha. Segure Shift para grudar só nesse arraste."));
    sizer->Add(m_snap, 0, wxBOTTOM, 2);

    m_chart_lock = new wxCheckBox(body, wxID_ANY, U8("Travar na carta (ou Ctrl)"));
    m_chart_lock->SetValue(false);
    m_chart_lock->SetToolTip(U8(
        "O clique atravessa a régua e o compasso e seleciona o objeto da carta. "
        "Segure Ctrl para travar só enquanto a tecla está presa. "
        "Marcado, solta sozinho depois de 10 minutos e não fica gravado."));
    sizer->Add(m_chart_lock, 0, wxBOTTOM, 8);

    m_ruler = new wxCheckBox(body, wxID_ANY, U8("Régua paralela"));
    m_ruler->SetValue(state.ruler_enabled);
    m_ruler->SetToolTip(U8("Desenha uma loxodromia na marcação verdadeira."));
    sizer->Add(m_ruler, 0, wxBOTTOM, 2);

    sizer->Add(new wxStaticText(body, wxID_ANY, U8("Marcação verdadeira (°)")), 0, wxTOP, 2);
    auto* bearing_row = new wxBoxSizer(wxHORIZONTAL);
    m_bearing = new wxSpinCtrlDouble(body,
                                     wxID_ANY,
                                     wxEmptyString,
                                     wxDefaultPosition,
                                     wxSize(110, -1),
                                     wxSP_ARROW_KEYS,
                                     0.0,
                                     359.9,
                                     navtools::NormalizeBearing(state.ruler_bearing_deg),
                                     0.1);
    m_bearing->SetDigits(1);
    m_bearing->SetToolTip(U8("De 0,0° a 359,9°. 000° é o norte verdadeiro e 090° é o leste."));
    bearing_row->Add(m_bearing, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
    m_ruler_center = new wxButton(body, wxID_ANY, U8("Centralizar"));
    m_ruler_center->SetToolTip(U8(
        "Coloca a régua no centro da carta visível e a liga. Com os dois juntos, centraliza o compasso também."));
    bearing_row->Add(m_ruler_center, 0, wxALIGN_CENTER_VERTICAL);
    sizer->Add(bearing_row, 0, wxTOP, 2);
    m_bearing_readout = new wxStaticText(body, wxID_ANY, wxEmptyString);
    sizer->Add(m_bearing_readout, 0, wxTOP, 2);

    sizer->AddSpacer(10);

    m_compass = new wxCheckBox(body, wxID_ANY, U8("Compasso náutico"));
    m_compass->SetValue(state.compass_enabled);
    m_compass->SetToolTip(U8("Desenha um círculo de distância geodésica constante."));
    sizer->Add(m_compass, 0, wxBOTTOM, 2);

    sizer->Add(new wxStaticText(body, wxID_ANY, U8("Raio (NM)")), 0, wxTOP, 2);
    auto* radius_row = new wxBoxSizer(wxHORIZONTAL);
    m_radius = new wxSpinCtrlDouble(body,
                                    wxID_ANY,
                                    wxEmptyString,
                                    wxDefaultPosition,
                                    wxSize(110, -1),
                                    wxSP_ARROW_KEYS,
                                    0.01,
                                    9999.0,
                                    std::max(0.01, state.compass_radius_nm),
                                    0.1);
    m_radius->SetDigits(2);
    m_radius->SetToolTip(U8("Milhas náuticas. Aceita decimais, por exemplo 0,50 ou 2,50."));
    radius_row->Add(m_radius, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
    m_compass_center = new wxButton(body, wxID_ANY, U8("Centralizar"));
    m_compass_center->SetToolTip(U8(
        "Coloca o compasso no centro da carta visível e o liga. Com os dois juntos, centraliza a régua também."));
    radius_row->Add(m_compass_center, 0, wxALIGN_CENTER_VERTICAL);
    sizer->Add(radius_row, 0, wxTOP, 2);
    m_radius_readout = new wxStaticText(body, wxID_ANY, wxEmptyString);
    sizer->Add(m_radius_readout, 0, wxTOP, 2);

    auto* hint = new wxStaticText(body, wxID_ANY, U8(
        "Arraste a linha para mover a régua e a cruz para mover o compasso. "
        "A circunferência muda só o raio. Shift gruda na tangente ou no centro. "
        "Um clique fora da ferramenta deixa o pan e o zoom da carta como estão."));
    hint->Wrap(280);
    sizer->Add(hint, 0, wxTOP, 10);

    body->SetSizer(sizer);
    root->Add(body, 1, wxEXPAND | wxALL, 8);
    SetSizerAndFit(root);
    SetMinSize(GetSize());

    m_together->Bind(wxEVT_CHECKBOX, &NavToolsPanel::OnKeepTogetherToggle, this);
    m_snap->Bind(wxEVT_CHECKBOX, &NavToolsPanel::OnSnapToggle, this);
    m_chart_lock->Bind(wxEVT_CHECKBOX, &NavToolsPanel::OnChartLockToggle, this);
    m_ruler->Bind(wxEVT_CHECKBOX, &NavToolsPanel::OnRulerToggle, this);
    m_compass->Bind(wxEVT_CHECKBOX, &NavToolsPanel::OnCompassToggle, this);
    m_ruler_center->Bind(wxEVT_BUTTON, &NavToolsPanel::OnRulerCenter, this);
    m_compass_center->Bind(wxEVT_BUTTON, &NavToolsPanel::OnCompassCenter, this);
    m_bearing->Bind(wxEVT_SPINCTRLDOUBLE, [this](wxSpinDoubleEvent&) { PublishBearing(); });
    m_bearing->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { PublishBearing(); });
    m_radius->Bind(wxEVT_SPINCTRLDOUBLE, [this](wxSpinDoubleEvent&) { PublishRadius(); });
    m_radius->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { PublishRadius(); });
    Bind(wxEVT_CLOSE_WINDOW, &NavToolsPanel::OnClose, this);
    UpdateReadouts();
}

void NavToolsPanel::AllowDestroy() { m_allow_destroy = true; }

void NavToolsPanel::SetEnabledFlags(bool ruler, bool compass) {
    m_updating = true;
    if (m_ruler) {
        m_ruler->SetValue(ruler);
    }
    if (m_compass) {
        m_compass->SetValue(compass);
    }
    m_updating = false;
}

void NavToolsPanel::SetRadiusNm(double radius_nm) {
    if (!m_radius || !std::isfinite(radius_nm)) {
        return;
    }
    m_updating = true;
    m_radius->SetValue(std::clamp(radius_nm, 0.01, 9999.0));
    m_updating = false;
    UpdateReadouts();
}

void NavToolsPanel::UpdateReadouts() {
    if (m_bearing_readout && m_bearing) {
        m_bearing_readout->SetLabel(U8(navtools::FormatBearingPair(m_bearing->GetValue()).c_str()));
    }
    if (m_radius_readout && m_radius) {
        m_radius_readout->SetLabel(U8(navtools::FormatRadiusNm(m_radius->GetValue()).c_str()));
    }
}

void NavToolsPanel::PublishBearing() {
    if (m_updating || !m_host || !m_bearing) {
        return;
    }
    m_host->OnRulerBearing(m_bearing->GetValue());
    UpdateReadouts();
}

void NavToolsPanel::PublishRadius() {
    if (m_updating || !m_host || !m_radius) {
        return;
    }
    m_host->OnCompassRadius(m_radius->GetValue());
    UpdateReadouts();
}

void NavToolsPanel::OnRulerToggle(wxCommandEvent&) {
    if (m_updating || !m_host) {
        return;
    }
    m_host->OnRulerEnabled(m_ruler->GetValue());
}

void NavToolsPanel::OnCompassToggle(wxCommandEvent&) {
    if (m_updating || !m_host) {
        return;
    }
    m_host->OnCompassEnabled(m_compass->GetValue());
}

void NavToolsPanel::OnKeepTogetherToggle(wxCommandEvent&) {
    if (m_updating || !m_host || !m_together) {
        return;
    }
    m_host->OnKeepTogether(m_together->GetValue());
}

void NavToolsPanel::OnSnapToggle(wxCommandEvent&) {
    if (m_updating || !m_host || !m_snap) {
        return;
    }
    m_host->OnSnapEnabled(m_snap->GetValue());
}

void NavToolsPanel::SetChartLock(bool checked) {
    m_updating = true;
    if (m_chart_lock) {
        m_chart_lock->SetValue(checked);
    }
    m_updating = false;
}

void NavToolsPanel::OnChartLockToggle(wxCommandEvent&) {
    if (m_updating || !m_host || !m_chart_lock) {
        return;
    }
    m_host->OnChartLock(m_chart_lock->GetValue());
}

void NavToolsPanel::OnRulerCenter(wxCommandEvent&) {
    m_updating = true;
    m_ruler->SetValue(true);
    m_updating = false;
    if (!m_host) {
        return;
    }
    m_host->OnRulerEnabled(true);
    m_host->OnRulerCenter();
}

void NavToolsPanel::OnCompassCenter(wxCommandEvent&) {
    m_updating = true;
    m_compass->SetValue(true);
    m_updating = false;
    if (!m_host) {
        return;
    }
    m_host->OnCompassEnabled(true);
    m_host->OnCompassCenter();
}

void NavToolsPanel::OnClose(wxCloseEvent& event) {
    if (!m_allow_destroy) {
        if (m_host) {
            m_host->OnPanelClosed();
        }
        Show(false);
        if (event.CanVeto()) {
            event.Veto();
            return;
        }
    }
    event.Skip();
}
