#include "navtools_panel.h"

#include "mode_button_layout.h"
#include "nav_geometry.h"
#include "nav_session.h"

#include <algorithm>
#include <cmath>
#include <functional>

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/clipbrd.h>
#include <wx/control.h>
#include <wx/dcbuffer.h>
#include <wx/dcclient.h>
#include <wx/panel.h>
#include <wx/renderer.h>
#include <wx/settings.h>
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

void DrawModeIcon(wxDC& dc, const wxRect& rect, bool centred, const wxColour& ink) {
    const navtools::ModeIconLayout layout =
        navtools::ModeIconLayoutFor(centred ? navtools::ShipCentreMode::Centred : navtools::ShipCentreMode::OffCentred);
    navtools::CrosshairTick ticks[4];
    navtools::FourCrosshairTicks(layout.crosshair, ticks);
    double hull_x[navtools::kShipHullCount];
    double hull_y[navtools::kShipHullCount];
    navtools::ShipHullLocal(hull_x, hull_y);

    double min_x = ticks[0].from.x;
    double max_x = ticks[0].from.x;
    double min_y = ticks[0].from.y;
    double max_y = ticks[0].from.y;
    auto grow = [&](double x, double y) {
        min_x = std::min(min_x, x);
        max_x = std::max(max_x, x);
        min_y = std::min(min_y, y);
        max_y = std::max(max_y, y);
    };
    for (const navtools::CrosshairTick& tick : ticks) {
        grow(tick.from.x, tick.from.y);
        grow(tick.to.x, tick.to.y);
    }
    for (int i = 0; i < navtools::kShipHullCount; ++i) {
        const navtools::Vec2 northeast = navtools::RotateHullToNorthEast(hull_x[i], hull_y[i]);
        grow(layout.ship.x + northeast.x, layout.ship.y + northeast.y);
    }
    const int pen_w = std::max(1, std::min(rect.width, rect.height) / 14);
    const double span_x = std::max(0.01, max_x - min_x);
    const double span_y = std::max(0.01, max_y - min_y);
    const double scale =
        std::min((rect.width - 2.0 * pen_w) / span_x, (rect.height - 2.0 * pen_w) / span_y);
    const double mid_x = (min_x + max_x) / 2.0;
    const double mid_y = (min_y + max_y) / 2.0;
    const double origin_x = rect.x + rect.width / 2.0;
    const double origin_y = rect.y + rect.height / 2.0;
    auto map = [&](double x, double y) {
        return wxPoint(static_cast<int>(std::lround(origin_x + (x - mid_x) * scale)),
                       static_cast<int>(std::lround(origin_y - (y - mid_y) * scale)));
    };

    const wxDCClipper clip(dc, rect);
    dc.SetPen(wxPen(ink, pen_w));
    dc.SetBrush(*wxTRANSPARENT_BRUSH);
    for (const navtools::CrosshairTick& tick : ticks) {
        dc.DrawLine(map(tick.from.x, tick.from.y), map(tick.to.x, tick.to.y));
    }
    wxPoint polygon[navtools::kShipHullCount];
    for (int i = 0; i < navtools::kShipHullCount; ++i) {
        const navtools::Vec2 northeast = navtools::RotateHullToNorthEast(hull_x[i], hull_y[i]);
        polygon[i] = map(layout.ship.x + northeast.x, layout.ship.y + northeast.y);
    }
    dc.DrawPolygon(navtools::kShipHullCount, polygon);
}

}  // namespace

// wxToggleButton no wxMSW desenha o bitmap pelo BCM_SETIMAGELIST. Um bitmap
// de 24 bits leva o fundo opaco por cima do botão azul, e a imagem de 40 px
// aplicada depois do Fit invade a borda de cima. Este controle pinta o chrome
// nativo e o traço direto no miolo, com margem nas quatro bordas.
class ShipCentreButton : public wxControl {
public:
    ShipCentreButton(wxWindow* parent, const wxString& label, bool centred_glyph)
        : wxControl(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE | wxWANTS_CHARS | wxFULL_REPAINT_ON_RESIZE),
          m_centred_glyph(centred_glyph) {
        SetLabel(label);
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        Bind(wxEVT_PAINT, &ShipCentreButton::OnPaint, this);
        Bind(wxEVT_ERASE_BACKGROUND, [](wxEraseEvent&) {});
        Bind(wxEVT_LEFT_DOWN, &ShipCentreButton::OnLeftDown, this);
        Bind(wxEVT_LEFT_DCLICK, &ShipCentreButton::OnLeftDown, this);
        Bind(wxEVT_LEFT_UP, &ShipCentreButton::OnLeftUp, this);
        Bind(wxEVT_ENTER_WINDOW, &ShipCentreButton::OnEnter, this);
        Bind(wxEVT_LEAVE_WINDOW, &ShipCentreButton::OnLeave, this);
        Bind(wxEVT_KEY_DOWN, &ShipCentreButton::OnKeyDown, this);
        Bind(wxEVT_SET_FOCUS, &ShipCentreButton::OnFocus, this);
        Bind(wxEVT_KILL_FOCUS, &ShipCentreButton::OnFocus, this);
    }

    bool IsSelected() const { return m_selected; }

    void SetValue(bool selected) {
        m_selected = selected;
        wxFont font = GetFont();
        font.SetWeight(selected ? wxFONTWEIGHT_BOLD : wxFONTWEIGHT_NORMAL);
        SetFont(font);
        Refresh();
    }

    bool AcceptsFocus() const override { return IsEnabled(); }

private:
    static int Luma(const wxColour& colour) {
        return (colour.Red() * 30 + colour.Green() * 59 + colour.Blue() * 11) / 100;
    }

    void PaintFace(wxDC& dc, const wxRect& rect, bool pressed) {
        const wxColour face = GetBackgroundColour().IsOk() ? GetBackgroundColour() : wxColour(240, 240, 240);
        int flags = 0;
        if (!IsEnabled()) {
            flags |= wxCONTROL_DISABLED;
        } else if (pressed) {
            flags |= wxCONTROL_PRESSED;
        } else if (m_hover) {
            flags |= wxCONTROL_CURRENT;
        }
        // Noite: o renderer do sistema continua claro. O esquema escuro do
        // OpenCPN fica no fundo do diálogo; o selecionado ganha um azul contido.
        if (Luma(face) < 90) {
            wxColour fill = face;
            if (pressed) {
                fill = wxColour(std::min(255, face.Red() + 24), std::min(255, face.Green() + 52),
                                std::min(255, face.Blue() + 96));
            } else if (m_hover && IsEnabled()) {
                fill = wxColour(std::min(255, face.Red() + 14), std::min(255, face.Green() + 14),
                                std::min(255, face.Blue() + 14));
            }
            dc.SetBrush(wxBrush(fill));
            dc.SetPen(wxPen(GetForegroundColour()));
            dc.DrawRectangle(rect);
            return;
        }
        wxRendererNative::Get().DrawPushButton(this, dc, rect, flags);
    }

    void OnPaint(wxPaintEvent&) {
        wxAutoBufferedPaintDC dc(this);
        const wxRect rect = GetClientRect();
        const wxColour parent = GetParent() ? GetParent()->GetBackgroundColour() : wxColour(240, 240, 240);
        dc.SetBackground(wxBrush(parent.IsOk() ? parent : wxColour(240, 240, 240)));
        dc.Clear();
        const bool pressed = m_selected || m_armed;
        PaintFace(dc, rect, pressed);

        wxFont font = GetFont();
        if (m_selected) {
            font.SetWeight(wxFONTWEIGHT_BOLD);
        }
        dc.SetFont(font);
        const wxString label = GetLabel();
        const wxSize text = dc.GetTextExtent(label.empty() ? wxString(" ") : label);
        const int margin = FromDIP(8);
        const int gap = FromDIP(4);
        const int icon_pref = FromDIP(36);
        const ModeButtonLayout layout =
            LayoutModeButton(rect.width, rect.height, text.x, text.y, margin, gap, icon_pref);

        dc.SetTextForeground(IsEnabled() ? GetForegroundColour() : wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
        dc.SetBackgroundMode(wxTRANSPARENT);
        if (!label.empty()) {
            dc.DrawText(label, layout.text_x, layout.text_y);
        }
        if (layout.icon_side > 4) {
            DrawModeIcon(dc, wxRect(layout.icon_x, layout.icon_y, layout.icon_side, layout.icon_side), m_centred_glyph,
                         dc.GetTextForeground());
        }
        if (HasFocus()) {
            wxRect focus = rect;
            focus.Deflate(FromDIP(3));
            if (focus.width > 0 && focus.height > 0) {
                wxRendererNative::Get().DrawFocusRect(this, dc, focus, 0);
            }
        }
    }

    wxSize DoGetBestSize() const override {
        wxClientDC dc(const_cast<ShipCentreButton*>(this));
        wxFont font = GetFont();
        font.SetWeight(wxFONTWEIGHT_BOLD);
        dc.SetFont(font);
        const wxSize text = dc.GetTextExtent(GetLabel().empty() ? wxString(" ") : GetLabel());
        const int margin = FromDIP(8);
        const int gap = FromDIP(4);
        const int icon = FromDIP(36);
        const int group_w = std::max(icon, text.x);
        return wxSize(group_w + 2 * margin, icon + gap + text.y + 2 * margin);
    }

    void FireToggle() {
        wxCommandEvent event(wxEVT_TOGGLEBUTTON, GetId());
        event.SetEventObject(this);
        event.SetInt(1);
        ProcessWindowEvent(event);
    }

    void OnLeftDown(wxMouseEvent&) {
        if (!IsEnabled()) {
            return;
        }
        m_armed = true;
        if (!HasCapture()) {
            CaptureMouse();
        }
        Refresh();
    }

    void OnLeftUp(wxMouseEvent& event) {
        const bool fire = m_armed && IsEnabled() && GetClientRect().Contains(event.GetPosition());
        m_armed = false;
        if (HasCapture()) {
            ReleaseMouse();
        }
        Refresh();
        if (fire) {
            FireToggle();
        }
    }

    void OnEnter(wxMouseEvent&) {
        m_hover = true;
        Refresh();
    }

    void OnLeave(wxMouseEvent&) {
        m_hover = false;
        Refresh();
    }

    void OnKeyDown(wxKeyEvent& event) {
        const int key = event.GetKeyCode();
        if (key == WXK_SPACE || key == WXK_RETURN || key == WXK_NUMPAD_ENTER) {
            FireToggle();
            return;
        }
        event.Skip();
    }

    void OnFocus(wxFocusEvent& event) {
        Refresh();
        event.Skip();
    }

    bool m_centred_glyph = false;
    bool m_selected = false;
    bool m_armed = false;
    bool m_hover = false;
};

namespace {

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
    m_cent = new ShipCentreButton(body, U8("CENT"), true);
    m_cent->SetToolTip(U8(
        "Centred (CENT). Fixa a linha e o círculo no próprio navio e acompanha o movimento. "
        "Arrastar para mover a linha, a circunferência ou o centro passa para Off centred."));
    m_offcent = new ShipCentreButton(body, U8("OFF CENT"), false);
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
    SetSizer(root);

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
    Fit();
    SetMinSize(GetSize());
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
    m_updating = false;
}

void NavToolsPanel::RestyleShipCentreButtons() {
    if (m_cent) {
        m_cent->SetLabel(U8("CENT"));
        m_cent->Refresh();
    }
    if (m_offcent) {
        m_offcent->SetLabel(U8("OFF CENT"));
        m_offcent->Refresh();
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
