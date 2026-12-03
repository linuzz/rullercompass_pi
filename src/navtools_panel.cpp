#include "navtools_panel.h"

#include "nav_geometry.h"
#include "nav_session.h"

#include <algorithm>
#include <cmath>
#include <functional>

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/clipbrd.h>
#include <wx/dcmemory.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/spinbutt.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/tglbtn.h>

namespace {

wxString U8(const char* text) { return wxString::FromUTF8(text); }

std::string Utf8Of(const wxString& text) {
    const wxScopedCharBuffer buffer = text.utf8_str();
    return buffer.data() ? std::string(buffer.data()) : std::string();
}

wxString FromUtf8(const std::string& text) { return wxString::FromUTF8(text.c_str()); }

wxPoint IconPoint(navtools::Vec2 point, wxPoint origin, double pixels) {
    return {origin.x + static_cast<int>(std::lround(point.x * pixels)),
            origin.y - static_cast<int>(std::lround(point.y * pixels))};
}

wxBitmap ShipCentreBitmap(bool centred, const wxColour& ink, const wxColour& face) {
    constexpr int kSize = 40;
    wxBitmap bitmap(kSize, kSize, 24);
    wxMemoryDC dc(bitmap);
    dc.SetBackground(wxBrush(face));
    dc.Clear();
    dc.SetPen(wxPen(ink, 2));
    dc.SetBrush(*wxTRANSPARENT_BRUSH);
    const navtools::ModeIconLayout layout =
        navtools::ModeIconLayoutFor(centred ? navtools::ShipCentreMode::Centred : navtools::ShipCentreMode::OffCentred);
    const wxPoint origin(kSize / 2, kSize / 2);
    constexpr double kPlace = 7.0;
    navtools::CrosshairTick ticks[4];
    navtools::FourCrosshairTicks(layout.crosshair, ticks);
    for (const navtools::CrosshairTick& tick : ticks) {
        dc.DrawLine(IconPoint(tick.from, origin, kPlace), IconPoint(tick.to, origin, kPlace));
    }
    double hull_x[navtools::kShipHullCount];
    double hull_y[navtools::kShipHullCount];
    navtools::ShipHullLocal(hull_x, hull_y);
    const wxPoint ship = IconPoint(layout.ship, origin, kPlace);
    wxPoint polygon[navtools::kShipHullCount];
    constexpr double kHull = 8.0;
    for (int i = 0; i < navtools::kShipHullCount; ++i) {
        const navtools::Vec2 northeast = navtools::RotateHullToNorthEast(hull_x[i], hull_y[i]);
        polygon[i] = wxPoint(ship.x + static_cast<int>(std::lround(northeast.x * kHull)),
                             ship.y - static_cast<int>(std::lround(northeast.y * kHull)));
    }
    dc.DrawPolygon(navtools::kShipHullCount, polygon);
    dc.SelectObject(wxNullBitmap);
    return bitmap;
}

char LocaleSeparator() {
    const wxString info = wxLocale::GetInfo(wxLOCALE_DECIMAL_POINT, wxLOCALE_CAT_NUMBER);
    if (!info.empty() && (info[0] == '.' || info[0] == ',')) {
        return static_cast<char>(info[0]);
    }
    return '.';
}

std::size_t IndexOf(long pos, std::size_t length) {
    if (pos <= 0) {
        return 0;
    }
    const auto index = static_cast<std::size_t>(pos);
    return index > length ? length : index;
}

}  // namespace

// wxSpinCtrlDouble no wxMSW 3.2.8 é o controle genérico: o wxTextCtrl interno
// recebe wxFloatingPointValidator, que em OnChar (valnum.cpp) só aceita o
// separador de wxUILocale::GetCurrent() — a locale C, ".", até UseDefault() —
// e recusa outro separador quando o texto formatado por SetDigits já tem um.
// O wxEVT_CHAR_HOOK da 1.0.5 deixava esse caractere passar, ou o engolia se o
// ponto já estava na tela, e no teclado numérico o hook nem vê a vírgula
// (VK_DECIMAL não vira Unicode no KEYDOWN). Este campo é um wxTextCtrl sem
// validador mais um wxSpinButton: o WM_CHAR chega com ',' ou '.' de verdade.
class DecimalSpin : public wxPanel {
public:
    DecimalSpin(wxWindow* parent,
                double min_value,
                double max_value,
                double initial,
                double increment,
                int digits,
                char separator)
        : wxPanel(parent, wxID_ANY),
          m_min(min_value),
          m_max(max_value),
          m_increment(increment),
          m_digits(digits),
          m_separator(separator == ',' ? ',' : '.') {
        m_value = Clamp(RoundToDigits(initial));
        const wxString shown = FromUtf8(navtools::FormatFixedDecimal(m_value, m_digits, m_separator));
        m_text = new wxTextCtrl(this,
                                wxID_ANY,
                                shown,
                                wxDefaultPosition,
                                wxDefaultSize,
                                wxTE_PROCESS_ENTER);
        m_spin = new wxSpinButton(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxSP_VERTICAL);
        auto* row = new wxBoxSizer(wxHORIZONTAL);
        row->Add(m_text, 1, wxEXPAND);
        row->Add(m_spin, 0, wxEXPAND);
        SetSizer(row);
        SetInitialSize(wxSize(110, -1));
        SetMinSize(wxSize(110, -1));

        m_text->Bind(wxEVT_KEY_DOWN, [this](wxKeyEvent& event) { OnKeyDown(event); });
        m_text->Bind(wxEVT_CHAR, [this](wxKeyEvent& event) { OnChar(event); });
        m_text->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { OnText(); });
        m_text->Bind(wxEVT_TEXT_PASTE, [this](wxClipboardTextEvent& event) { OnPaste(event); });
        m_text->Bind(wxEVT_KILL_FOCUS, [this](wxFocusEvent& event) {
            Commit();
            event.Skip();
        });
        m_text->Bind(wxEVT_MOUSEWHEEL, [this](wxMouseEvent& event) { OnWheel(event); });
        m_spin->Bind(wxEVT_SPIN_UP, [this](wxSpinEvent&) { Step(1); });
        m_spin->Bind(wxEVT_SPIN_DOWN, [this](wxSpinEvent&) { Step(-1); });
    }

    double GetValue() const {
        double parsed = m_value;
        if (ReadText(parsed)) {
            return parsed;
        }
        return m_value;
    }

    void SetValue(double value) {
        const char separator = navtools::DecimalSeparatorIn(Utf8Of(m_text->GetValue()), m_separator);
        ShowValue(value, separator, false);
    }

    void SetOnChange(std::function<void()> callback) { m_on_change = std::move(callback); }

    void AssignTip(const wxString& tip) {
        wxWindow::SetToolTip(tip);
        m_text->SetToolTip(tip);
        m_spin->SetToolTip(tip);
    }

private:
    double RoundToDigits(double value) const {
        double scale = 1.0;
        for (int i = 0; i < m_digits; ++i) {
            scale *= 10.0;
        }
        return std::round(value * scale) / scale;
    }

    double Clamp(double value) const {
        if (!std::isfinite(value)) {
            return m_min;
        }
        return std::clamp(value, m_min, m_max);
    }

    bool ReadText(double& value) const {
        double parsed = 0.0;
        if (!navtools::ParseFlexibleDecimal(Utf8Of(m_text->GetValue()), parsed)) {
            return false;
        }
        value = Clamp(RoundToDigits(parsed));
        return true;
    }

    void ShowValue(double value, char separator, bool select_all) {
        if (separator != '.' && separator != ',') {
            separator = m_separator;
        }
        m_separator = separator;
        m_value = Clamp(RoundToDigits(value));
        const wxString shown = FromUtf8(navtools::FormatFixedDecimal(m_value, m_digits, m_separator));
        if (m_text->GetValue() == shown) {
            if (select_all) {
                m_text->SelectAll();
            }
            return;
        }
        const bool previous = m_internal;
        m_internal = true;
        m_text->ChangeValue(shown);
        if (select_all) {
            m_text->SelectAll();
        } else {
            m_text->SetInsertionPointEnd();
        }
        m_internal = previous;
    }

    void Notify() {
        if (m_on_change) {
            m_on_change();
        }
    }

    void OnText() {
        if (m_internal) {
            return;
        }
        double parsed = 0.0;
        if (!ReadText(parsed)) {
            return;
        }
        m_value = parsed;
        m_separator = navtools::DecimalSeparatorIn(Utf8Of(m_text->GetValue()), m_separator);
        Notify();
    }

    void Commit() {
        if (m_internal) {
            return;
        }
        const std::string text = Utf8Of(m_text->GetValue());
        const char separator = navtools::DecimalSeparatorIn(text, m_separator);
        double parsed = m_value;
        ReadText(parsed);
        ShowValue(parsed, separator, false);
        Notify();
    }

    void Step(int direction) {
        const char separator = navtools::DecimalSeparatorIn(Utf8Of(m_text->GetValue()), m_separator);
        ShowValue(GetValue() + direction * m_increment, separator, true);
        Notify();
    }

    void ApplyTyped(char typed) {
        long from = 0;
        long to = 0;
        m_text->GetSelection(&from, &to);
        const std::string current = Utf8Of(m_text->GetValue());
        const navtools::DecimalEdit edit = navtools::ApplyDecimalSeparator(
            current, IndexOf(from, current.size()), IndexOf(to, current.size()), typed);
        const bool previous = m_internal;
        m_internal = true;
        m_text->ChangeValue(FromUtf8(edit.text));
        m_text->SetInsertionPoint(static_cast<long>(std::min(edit.cursor, edit.text.size())));
        m_internal = previous;
        m_separator = typed;
        OnText();
    }

    void OnKeyDown(wxKeyEvent& event) {
        const int modifiers = event.GetModifiers();
        const int code = event.GetKeyCode();
        if (modifiers == wxMOD_CONTROL && (code == 'A' || code == 'a')) {
            m_text->SelectAll();
            return;
        }
        if (modifiers & (wxMOD_CONTROL | wxMOD_ALT | wxMOD_META)) {
            event.Skip();
            return;
        }
        if (code == WXK_UP || code == WXK_NUMPAD_UP) {
            Step(1);
            return;
        }
        if (code == WXK_DOWN || code == WXK_NUMPAD_DOWN) {
            Step(-1);
            return;
        }
        if (code == WXK_RETURN || code == WXK_NUMPAD_ENTER) {
            Commit();
            return;
        }
        event.Skip();
    }

    void OnChar(wxKeyEvent& event) {
        if (event.ControlDown() || event.AltDown() || event.MetaDown()) {
            event.Skip();
            return;
        }
        const wxChar key = event.GetUnicodeKey();
        if (key == '.' || key == ',') {
            ApplyTyped(static_cast<char>(key));
            return;
        }
        if ((key >= '0' && key <= '9') || key == WXK_NONE) {
            event.Skip();
            return;
        }
        const int code = event.GetKeyCode();
        if (code < WXK_SPACE || code == WXK_DELETE || code == WXK_BACK || code == WXK_TAB || code == WXK_LEFT ||
            code == WXK_RIGHT || code == WXK_HOME || code == WXK_END) {
            event.Skip();
            return;
        }
    }

    void OnPaste(wxClipboardTextEvent& event) {
        if (!wxTheClipboard || !wxTheClipboard->Open()) {
            event.Skip();
            return;
        }
        wxTextDataObject data;
        const bool has_text = wxTheClipboard->IsSupported(wxDF_TEXT) && wxTheClipboard->GetData(data);
        wxTheClipboard->Close();
        if (!has_text) {
            event.Skip();
            return;
        }
        std::string replacement;
        if (!navtools::DecimalPasteReplacement(Utf8Of(data.GetText()), replacement)) {
            return;
        }
        const bool previous = m_internal;
        m_internal = true;
        m_text->ChangeValue(FromUtf8(replacement));
        m_text->SetInsertionPointEnd();
        m_internal = previous;
        m_separator = navtools::DecimalSeparatorIn(replacement, m_separator);
        OnText();
    }

    void OnWheel(wxMouseEvent& event) {
        if (event.GetWheelAxis() != wxMOUSE_WHEEL_VERTICAL || event.GetWheelRotation() == 0) {
            event.Skip();
            return;
        }
        Step(event.GetWheelRotation() > 0 ? 1 : -1);
    }

    double m_min = 0;
    double m_max = 0;
    double m_increment = 0.1;
    double m_value = 0;
    int m_digits = 1;
    char m_separator = '.';
    bool m_internal = false;
    wxTextCtrl* m_text = nullptr;
    wxSpinButton* m_spin = nullptr;
    std::function<void()> m_on_change;
};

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
        "A régua passa pelo centro do compasso. Arrastar a linha, a circunferência ou a cruz move os dois. "
        "Com Alt, ou com ajustar raio/ângulo, a linha gira a marcação e a circunferência muda o raio. "
        "Centralizar leva os dois ao centro da carta."));
    sizer->Add(m_together, 0, wxBOTTOM, 2);

    m_snap = new wxCheckBox(body, wxID_ANY, U8("Grudar na tangente/centro (ou Shift)"));
    m_snap->SetValue(state.snap_enabled);
    m_snap->SetToolTip(U8(
        "Com as duas ferramentas soltas, a régua gruda no centro ou na tangente do compasso, "
        "e o compasso gruda na linha. Segure Shift para grudar só nesse arraste. "
        "Não age enquanto Alt ou ajustar raio/ângulo está girando a linha ou mudando o raio."));
    sizer->Add(m_snap, 0, wxBOTTOM, 2);

    m_adjust = new wxCheckBox(body, wxID_ANY, U8("Ajustar raio/ângulo ao arrastar (ou Alt)"));
    m_adjust->SetValue(state.adjust_on_drag);
    m_adjust->SetToolTip(U8(
        "Arrastar a circunferência muda o raio e arrastar a linha gira a marcação verdadeira "
        "em torno da âncora. A cruz continua movendo o centro. "
        "Desmarcado, segure Alt para ajustar só nesse arraste. A opção fica gravada."));
    sizer->Add(m_adjust, 0, wxBOTTOM, 2);

    m_chart_lock = new wxCheckBox(body, wxID_ANY, U8("Travar na carta (ou Ctrl)"));
    m_chart_lock->SetValue(false);
    m_chart_lock->SetToolTip(U8(
        "O clique atravessa a régua e o compasso e seleciona o objeto da carta. "
        "Segure Ctrl para travar só enquanto a tecla está presa. "
        "Marcado, solta sozinho depois de 10 minutos e não fica gravado."));
    sizer->Add(m_chart_lock, 0, wxBOTTOM, 8);

    auto* mode_row = new wxBoxSizer(wxHORIZONTAL);
    m_cent = new wxToggleButton(body, wxID_ANY, U8("CENT"));
    m_cent->SetToolTip(U8(
        "Centred (CENT). Fixa a linha e o círculo no próprio navio e acompanha o movimento. "
        "Arrastar para mover a linha, a circunferência ou o centro passa para Off centred."));
    m_offcent = new wxToggleButton(body, wxID_ANY, U8("OFF CENT"));
    m_offcent->SetValue(true);
    m_offcent->SetToolTip(U8(
        "Off centred (OFF CENT). A linha e o círculo ficam livres na carta e não seguem o navio."));
    mode_row->Add(m_cent, 0, wxRIGHT, 6);
    mode_row->Add(m_offcent, 0);
    sizer->Add(mode_row, 0, wxBOTTOM, 8);

    m_ruler = new wxCheckBox(body, wxID_ANY, U8("Régua paralela"));
    m_ruler->SetValue(state.ruler_enabled);
    m_ruler->SetToolTip(U8("Desenha uma loxodromia na marcação verdadeira."));
    sizer->Add(m_ruler, 0, wxBOTTOM, 2);

    const char separator = LocaleSeparator();

    sizer->Add(new wxStaticText(body, wxID_ANY, U8("Marcação verdadeira (°)")), 0, wxTOP, 2);
    auto* bearing_row = new wxBoxSizer(wxHORIZONTAL);
    m_bearing = new DecimalSpin(body,
                                0.0,
                                359.9,
                                navtools::NormalizeBearing(state.ruler_bearing_deg),
                                0.1,
                                1,
                                separator);
    m_bearing->AssignTip(U8(
        "De 0,0° a 359,9°. 000° é o norte verdadeiro e 090° é o leste. "
        "Dá para digitar ou colar ponto e vírgula, sem selecionar o texto."));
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
    m_radius = new DecimalSpin(body,
                               0.01,
                               9999.0,
                               std::max(0.01, state.compass_radius_nm),
                               0.1,
                               2,
                               separator);
    m_radius->AssignTip(U8(
        "Milhas náuticas. Aceita decimais, por exemplo 0,50 ou 2.50. "
        "Dá para digitar ou colar ponto e vírgula, sem selecionar o texto."));
    radius_row->Add(m_radius, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
    m_compass_center = new wxButton(body, wxID_ANY, U8("Centralizar"));
    m_compass_center->SetToolTip(U8(
        "Coloca o compasso no centro da carta visível e o liga. Com os dois juntos, centraliza a régua também."));
    radius_row->Add(m_compass_center, 0, wxALIGN_CENTER_VERTICAL);
    sizer->Add(radius_row, 0, wxTOP, 2);
    m_radius_readout = new wxStaticText(body, wxID_ANY, wxEmptyString);
    sizer->Add(m_radius_readout, 0, wxTOP, 2);

    body->SetSizer(sizer);
    root->Add(body, 1, wxEXPAND | wxALL, 8);
    SetSizerAndFit(root);
    SetMinSize(GetSize());

    m_together->Bind(wxEVT_CHECKBOX, &NavToolsPanel::OnKeepTogetherToggle, this);
    m_snap->Bind(wxEVT_CHECKBOX, &NavToolsPanel::OnSnapToggle, this);
    m_adjust->Bind(wxEVT_CHECKBOX, &NavToolsPanel::OnAdjustDragToggle, this);
    m_chart_lock->Bind(wxEVT_CHECKBOX, &NavToolsPanel::OnChartLockToggle, this);
    m_cent->Bind(wxEVT_TOGGLEBUTTON, &NavToolsPanel::OnCentred, this);
    m_offcent->Bind(wxEVT_TOGGLEBUTTON, &NavToolsPanel::OnOffCentred, this);
    m_ruler->Bind(wxEVT_CHECKBOX, &NavToolsPanel::OnRulerToggle, this);
    m_compass->Bind(wxEVT_CHECKBOX, &NavToolsPanel::OnCompassToggle, this);
    m_ruler_center->Bind(wxEVT_BUTTON, &NavToolsPanel::OnRulerCenter, this);
    m_compass_center->Bind(wxEVT_BUTTON, &NavToolsPanel::OnCompassCenter, this);
    m_bearing->SetOnChange([this] { PublishBearing(); });
    m_radius->SetOnChange([this] { PublishRadius(); });
    Bind(wxEVT_CLOSE_WINDOW, &NavToolsPanel::OnClose, this);
    UpdateReadouts();
    SetShipCentreMode(false);
    RestyleShipCentreButtons();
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

void NavToolsPanel::SetBearingDeg(double bearing_deg) {
    if (!m_bearing || !std::isfinite(bearing_deg)) {
        return;
    }
    double shown = navtools::NormalizeBearing(bearing_deg);
    if (shown > 359.9) {
        shown = 359.9;
    }
    m_updating = true;
    m_bearing->SetValue(shown);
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

void NavToolsPanel::OnAdjustDragToggle(wxCommandEvent&) {
    if (m_updating || !m_host || !m_adjust) {
        return;
    }
    m_host->OnAdjustOnDrag(m_adjust->GetValue());
}

void NavToolsPanel::SetChartLock(bool checked) {
    m_updating = true;
    if (m_chart_lock) {
        m_chart_lock->SetValue(checked);
    }
    m_updating = false;
}

void NavToolsPanel::SetShipCentreMode(bool centred) {
    m_updating = true;
    if (m_cent) {
        m_cent->SetValue(centred);
    }
    if (m_offcent) {
        m_offcent->SetValue(!centred);
    }
    wxFont regular = GetFont();
    wxFont bold = regular;
    bold.SetWeight(wxFONTWEIGHT_BOLD);
    if (m_cent) {
        m_cent->SetFont(centred ? bold : regular);
    }
    if (m_offcent) {
        m_offcent->SetFont(centred ? regular : bold);
    }
    m_updating = false;
}

void NavToolsPanel::RestyleShipCentreButtons() {
    const wxColour ink = GetForegroundColour();
    const wxColour face = GetBackgroundColour();
    if (m_cent) {
        m_cent->SetBitmap(ShipCentreBitmap(true, ink, face), wxTOP);
        m_cent->SetLabel(U8("CENT"));
    }
    if (m_offcent) {
        m_offcent->SetBitmap(ShipCentreBitmap(false, ink, face), wxTOP);
        m_offcent->SetLabel(U8("OFF CENT"));
    }
}

void NavToolsPanel::OnCentred(wxCommandEvent&) {
    if (m_updating || !m_host) {
        return;
    }
    SetShipCentreMode(true);
    m_host->OnShipCentreMode(true);
}

void NavToolsPanel::OnOffCentred(wxCommandEvent&) {
    if (m_updating || !m_host) {
        return;
    }
    SetShipCentreMode(false);
    m_host->OnShipCentreMode(false);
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
