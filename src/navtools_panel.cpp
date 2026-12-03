#include "navtools_panel.h"

#include "nav_geometry.h"
#include "nav_session.h"

#include <wx/textctrl.h>

#include <algorithm>
#include <cmath>
#include <memory>

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/clipbrd.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>
#include <wx/stattext.h>

#if defined(__WXGTK__) && defined(NAVTOOLS_HAVE_GTK)
#include <gtk/gtk.h>
#endif

namespace {

wxString U8(const char* text) { return wxString::FromUTF8(text); }

std::string Utf8Of(const wxString& text) {
    const wxScopedCharBuffer buffer = text.utf8_str();
    return buffer.data() ? std::string(buffer.data()) : std::string();
}

wxString FromUtf8(const std::string& text) { return wxString::FromUTF8(text.c_str()); }

char AcceptedDecimalChar() {
    const wxString info = wxLocale::GetInfo(wxLOCALE_DECIMAL_POINT, wxLOCALE_CAT_NUMBER);
    if (!info.empty()) {
        const wxChar point = info[0];
        if (point == '.' || point == ',') {
            return static_cast<char>(point);
        }
    }
    return '.';
}

wxTextCtrl* BuddyText(wxSpinCtrlDouble* spin) {
    if (!spin) {
        return nullptr;
    }
    const wxWindowList& children = spin->GetChildren();
    for (wxWindowList::const_iterator it = children.begin(); it != children.end(); ++it) {
        if (auto* text = dynamic_cast<wxTextCtrl*>(*it)) {
            return text;
        }
    }
    return nullptr;
}

void SelectionOf(wxSpinCtrlDouble* spin, wxTextCtrl* buddy, long& from, long& to) {
    from = 0;
    to = 0;
    if (buddy) {
        buddy->GetSelection(&from, &to);
        if (from > to) {
            std::swap(from, to);
        }
        return;
    }
#if defined(__WXGTK__) && defined(NAVTOOLS_HAVE_GTK)
    if (GtkWidget* widget = spin->GetHandle()) {
        GtkEditable* editable = GTK_EDITABLE(widget);
        gint start = 0;
        gint end = 0;
        if (gtk_editable_get_selection_bounds(editable, &start, &end)) {
            from = start;
            to = end;
            if (from > to) {
                std::swap(from, to);
            }
            return;
        }
        from = to = gtk_editable_get_position(editable);
    }
#else
    (void)spin;
#endif
}

long CursorOf(wxSpinCtrlDouble* spin, wxTextCtrl* buddy) {
    if (buddy) {
        return buddy->GetInsertionPoint();
    }
#if defined(__WXGTK__) && defined(NAVTOOLS_HAVE_GTK)
    if (GtkWidget* widget = spin->GetHandle()) {
        return gtk_editable_get_position(GTK_EDITABLE(widget));
    }
#else
    (void)spin;
#endif
    return 0;
}

void ReplaceSlice(wxSpinCtrlDouble* spin, wxTextCtrl* buddy, long from, long to, const wxString& replacement) {
    if (from < 0) {
        from = 0;
    }
    if (to < from) {
        to = from;
    }
    if (buddy) {
        buddy->Replace(from, to, replacement);
        return;
    }
#if defined(__WXGTK__) && defined(NAVTOOLS_HAVE_GTK)
    if (GtkWidget* widget = spin->GetHandle()) {
        GtkEditable* editable = GTK_EDITABLE(widget);
        if (to > from) {
            gtk_editable_delete_text(editable, static_cast<gint>(from), static_cast<gint>(to));
        }
        gint pos = static_cast<gint>(from);
        const wxScopedCharBuffer utf = replacement.utf8_str();
        gtk_editable_insert_text(editable, utf.data() ? utf.data() : "", -1, &pos);
        gtk_editable_set_position(editable, pos);
    }
#else
    (void)spin;
#endif
}

wxString CurrentText(wxSpinCtrlDouble* spin, wxTextCtrl* buddy) {
    if (buddy) {
        return buddy->GetValue();
    }
    return spin->GetTextValue();
}

bool TextHasForeignDecimal(const wxString& text, char accepted) {
    const wxChar other = accepted == ',' ? '.' : ',';
    return text.Find(other) != wxNOT_FOUND;
}

// true quando o evento foi consumido.
bool HandleDecimalKey(wxSpinCtrlDouble* spin, wxKeyEvent& event) {
    if (event.AltDown() && !event.ControlDown()) {
        return false;
    }
    wxTextCtrl* buddy = BuddyText(spin);
    const char accepted = AcceptedDecimalChar();
    const bool paste = (event.ControlDown() && (event.GetUnicodeKey() == 'V' || event.GetUnicodeKey() == 'v')) ||
                       (event.ShiftDown() && event.GetKeyCode() == WXK_INSERT);
    if (paste) {
        if (!wxTheClipboard || !wxTheClipboard->Open()) {
            return false;
        }
        wxTextDataObject data;
        const bool has_text = wxTheClipboard->IsSupported(wxDF_TEXT) && wxTheClipboard->GetData(data);
        wxTheClipboard->Close();
        if (!has_text) {
            return false;
        }
        const wxString clip = data.GetText();
        if (!TextHasForeignDecimal(clip, accepted)) {
            return false;
        }
        const std::string normalized = navtools::DecimalTextForSeparator(Utf8Of(clip), accepted);
        long from = 0;
        long to = 0;
        SelectionOf(spin, buddy, from, to);
        ReplaceSlice(spin, buddy, from, to, FromUtf8(normalized));
        return true;
    }
    if (event.ControlDown() || event.MetaDown()) {
        return false;
    }
    const wxChar key = event.GetUnicodeKey();
    if (key != '.' && key != ',') {
        return false;
    }
    if (key == static_cast<wxChar>(accepted)) {
        return false;
    }
    long from = 0;
    long to = 0;
    SelectionOf(spin, buddy, from, to);
    const wxString value = CurrentText(spin, buddy);
    wxString kept = value;
    if (from >= 0 && to >= from && to <= static_cast<long>(kept.length())) {
        kept.erase(static_cast<size_t>(from), static_cast<size_t>(to - from));
    }
    if (kept.Find(static_cast<wxChar>(accepted)) != wxNOT_FOUND) {
        return true;
    }
    ReplaceSlice(spin, buddy, from, to, wxString(static_cast<wxChar>(accepted)));
    return true;
}

void NormalizeSpinDecimal(wxSpinCtrlDouble* spin, bool& busy) {
    if (busy || !spin) {
        return;
    }
    const char accepted = AcceptedDecimalChar();
    wxTextCtrl* buddy = BuddyText(spin);
    const wxString current = CurrentText(spin, buddy);
    if (!TextHasForeignDecimal(current, accepted)) {
        return;
    }
    const std::string normalized = navtools::DecimalTextForSeparator(Utf8Of(current), accepted);
    if (normalized == Utf8Of(current)) {
        return;
    }
    const wxString shown = FromUtf8(normalized);
    long cursor = CursorOf(spin, buddy);
    if (shown.length() != current.length()) {
        cursor = static_cast<long>(shown.length());
    }
    busy = true;
    if (buddy) {
        buddy->ChangeValue(shown);
        buddy->SetInsertionPoint(std::min(cursor, static_cast<long>(shown.length())));
    } else {
        ReplaceSlice(spin, nullptr, 0, static_cast<long>(current.length()), shown);
        long placed = std::min(cursor, static_cast<long>(shown.length()));
#if defined(__WXGTK__) && defined(NAVTOOLS_HAVE_GTK)
        if (GtkWidget* widget = spin->GetHandle()) {
            gtk_editable_set_position(GTK_EDITABLE(widget), static_cast<gint>(placed));
        }
#else
        (void)placed;
#endif
    }
    busy = false;
}

void InstallFlexibleDecimal(wxSpinCtrlDouble* spin) {
    if (!spin) {
        return;
    }
    auto busy = std::make_shared<bool>(false);
    wxWindow* keys = BuddyText(spin);
    if (!keys) {
        keys = spin;
    }
    keys->Bind(wxEVT_CHAR_HOOK, [spin](wxKeyEvent& event) {
        if (!HandleDecimalKey(spin, event)) {
            event.Skip();
        }
    });
    spin->Bind(wxEVT_TEXT, [spin, busy](wxCommandEvent& event) {
        NormalizeSpinDecimal(spin, *busy);
        event.Skip();
    });
}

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
    m_bearing->SetToolTip(U8(
        "De 0,0° a 359,9°. 000° é o norte verdadeiro e 090° é o leste. "
        "Ponto e vírgula são o mesmo separador decimal."));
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
    m_radius->SetToolTip(U8(
        "Milhas náuticas. Aceita decimais, por exemplo 0,50 ou 2.50. "
        "Ponto e vírgula são o mesmo separador decimal."));
    radius_row->Add(m_radius, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
    m_compass_center = new wxButton(body, wxID_ANY, U8("Centralizar"));
    m_compass_center->SetToolTip(U8(
        "Coloca o compasso no centro da carta visível e o liga. Com os dois juntos, centraliza a régua também."));
    radius_row->Add(m_compass_center, 0, wxALIGN_CENTER_VERTICAL);
    sizer->Add(radius_row, 0, wxTOP, 2);
    m_radius_readout = new wxStaticText(body, wxID_ANY, wxEmptyString);
    sizer->Add(m_radius_readout, 0, wxTOP, 2);

    auto* hint = new wxStaticText(body, wxID_ANY, U8(
        "Arraste a linha, a circunferência ou a cruz para mover. "
        "Alt, ou ajustar raio/ângulo, gira a marcação na linha e muda o raio na circunferência. "
        "A cruz continua movendo o centro. Shift gruda na tangente ou no centro. "
        "Um clique fora da ferramenta deixa o pan e o zoom da carta como estão. "
        "Nos números, ponto e vírgula valem os dois."));
    hint->Wrap(280);
    sizer->Add(hint, 0, wxTOP, 10);

    body->SetSizer(sizer);
    root->Add(body, 1, wxEXPAND | wxALL, 8);
    SetSizerAndFit(root);
    SetMinSize(GetSize());

    m_together->Bind(wxEVT_CHECKBOX, &NavToolsPanel::OnKeepTogetherToggle, this);
    m_snap->Bind(wxEVT_CHECKBOX, &NavToolsPanel::OnSnapToggle, this);
    m_adjust->Bind(wxEVT_CHECKBOX, &NavToolsPanel::OnAdjustDragToggle, this);
    m_chart_lock->Bind(wxEVT_CHECKBOX, &NavToolsPanel::OnChartLockToggle, this);
    m_ruler->Bind(wxEVT_CHECKBOX, &NavToolsPanel::OnRulerToggle, this);
    m_compass->Bind(wxEVT_CHECKBOX, &NavToolsPanel::OnCompassToggle, this);
    m_ruler_center->Bind(wxEVT_BUTTON, &NavToolsPanel::OnRulerCenter, this);
    m_compass_center->Bind(wxEVT_BUTTON, &NavToolsPanel::OnCompassCenter, this);
    m_bearing->Bind(wxEVT_SPINCTRLDOUBLE, [this](wxSpinDoubleEvent&) { PublishBearing(); });
    m_bearing->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { PublishBearing(); });
    m_radius->Bind(wxEVT_SPINCTRLDOUBLE, [this](wxSpinDoubleEvent&) { PublishRadius(); });
    m_radius->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { PublishRadius(); });
    // Depois do Publish*, para reescrever o separador antes de ler o valor.
    InstallFlexibleDecimal(m_bearing);
    InstallFlexibleDecimal(m_radius);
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

double ReadSpin(wxSpinCtrlDouble* spin) {
    if (!spin) {
        return 0.0;
    }
    double parsed = 0.0;
    if (navtools::ParseFlexibleDecimal(Utf8Of(spin->GetTextValue()), parsed)) {
        return parsed;
    }
    return spin->GetValue();
}

void NavToolsPanel::UpdateReadouts() {
    if (m_bearing_readout && m_bearing) {
        m_bearing_readout->SetLabel(U8(navtools::FormatBearingPair(ReadSpin(m_bearing)).c_str()));
    }
    if (m_radius_readout && m_radius) {
        m_radius_readout->SetLabel(U8(navtools::FormatRadiusNm(ReadSpin(m_radius)).c_str()));
    }
}

void NavToolsPanel::PublishBearing() {
    if (m_updating || !m_host || !m_bearing) {
        return;
    }
    m_host->OnRulerBearing(ReadSpin(m_bearing));
    UpdateReadouts();
}

void NavToolsPanel::PublishRadius() {
    if (m_updating || !m_host || !m_radius) {
        return;
    }
    m_host->OnCompassRadius(ReadSpin(m_radius));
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
