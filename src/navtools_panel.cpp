#include "navtools_panel.h"

#include "display_scale.h"
#include "mode_button_layout.h"
#include "mode_buttons.h"
#include "nav_geometry.h"
#include "nav_session.h"
#include "panel_layout.h"
#include "touch_input.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <map>
#include <memory>
#include <string>

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/clipbrd.h>
#include <wx/control.h>
#include <wx/display.h>
#include <wx/dcbuffer.h>
#include <wx/dcclient.h>
#include <wx/eventfilter.h>
#include <wx/image.h>
#include <wx/log.h>
#include <wx/panel.h>
#include <wx/renderer.h>
#include <wx/scrolbar.h>
#include <wx/scrolwin.h>
#include <wx/settings.h>
#include <wx/sizer.h>
#include <wx/spinbutt.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/textdlg.h>
#include <wx/tglbtn.h>
#include <wx/timer.h>
#include <wx/weakref.h>
#include <wx/wrapsizer.h>

#include "navtools_i18n.h"

#if defined(__WXQT__)
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtGui/QGuiApplication>
#include <QtGui/QInputMethod>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QWidget>

#endif

// O wxQt 3.1.0 do OpenCPN Android não tem FromDIP. No wx 3.2 do desktop
// o método continua o que o painel já usava.
#if !wxCHECK_VERSION(3, 1, 1)
#define FromDIP(value) (value)
#endif

namespace {

wxString U8(const char* text) { return wxString::FromUTF8(text); }

std::string Utf8Of(const wxString& text) {
    const wxScopedCharBuffer buffer = text.utf8_str();
    return buffer.data() ? std::string(buffer.data()) : std::string();
}

wxString FromUtf8(const std::string& text) { return wxString::FromUTF8(text.c_str()); }

// wxQt no Android trata wxFRAME_TOOL_WINDOW como janela flutuante e pode
// colocá-la fora da área útil. O desktop mantém a tool window.
bool TouchLayout() {
#if defined(__OCPN__ANDROID__) || defined(__WXQT__)
    return true;
#else
    return false;
#endif
}

long PanelStyle(wxWindow* parent) {
    if (TouchLayout()) {
        return wxCAPTION | wxCLOSE_BOX | wxRESIZE_BORDER | (parent ? wxFRAME_FLOAT_ON_PARENT : 0);
    }
    return wxCAPTION | wxCLOSE_BOX | wxFRAME_TOOL_WINDOW | (parent ? wxFRAME_FLOAT_ON_PARENT : 0);
}

// Toque (wxQt no Android): caixa, botões e barra de rolagem em milímetros,
// por folha de estilo do Qt; o wxQt 3.1.0 os desenha no tamanho do desktop.
void ApplyTouchStyle(wxWindow* window, double ui) {
#if defined(__WXQT__)
    if (QWidget* widget = window ? window->GetHandle() : nullptr) {
        const std::string sheet = navtools::TouchStyleSheet(navtools::TouchSizesFor(ui));
        widget->setStyleSheet(QString::fromUtf8(sheet.c_str()));
    }
#else
    (void)window;
    (void)ui;
#endif
}

// Campo numérico: teclado de números e pedido explícito para abrir o teclado.
void PrepareNumericKeyboard(wxWindow* text) {
#if defined(__WXQT__)
    if (auto* edit = qobject_cast<QLineEdit*>(text ? text->GetHandle() : nullptr)) {
        edit->setInputMethodHints(Qt::ImhFormattedNumbersOnly);
    }
#else
    (void)text;
#endif
}

void ShowSoftKeyboard(wxWindow* text) {
#if defined(__WXQT__)
    if (QWidget* widget = text ? text->GetHandle() : nullptr) {
        widget->activateWindow();
        widget->setFocus(Qt::OtherFocusReason);
        if (QInputMethod* input = QGuiApplication::inputMethod()) {
            input->show();
        }
    }
#else
    (void)text;
#endif
}

// ✓ no último campo: fecha o teclado e tira o foco do campo. Sem isso o
// teclado do Android ficava aberto depois do ✓ em True bearing.
void HideSoftKeyboard(wxWindow* text) {
#if defined(__WXQT__)
    if (QWidget* widget = text ? text->GetHandle() : nullptr) {
        widget->clearFocus();
    }
    if (QInputMethod* input = QGuiApplication::inputMethod()) {
        input->hide();
    }
#else
    (void)text;
#endif
}

// Botão cujo rótulo muda (Save marking / Cancel selection): largura do
// rótulo mais longo, para o texto não sair cortado. O wxQt 3.1.0 não
// devolve o rótulo em GetLabel, por isso os dois vêm de fora.
void ReserveLabelWidth(wxButton* button, const wxString& shown, const wxString& other) {
    if (!button) {
        return;
    }
    button->SetMinSize(wxSize(-1, button->GetMinSize().GetHeight()));
    button->SetLabel(other);
    button->InvalidateBestSize();
    const int other_width = button->GetBestSize().GetWidth();
    button->SetLabel(shown);
    button->InvalidateBestSize();
    const int width = std::max(other_width, button->GetBestSize().GetWidth());
    button->SetMinSize(wxSize(width + width / 10, button->GetMinSize().GetHeight()));
}

// Mínimos de dedo também pelo wx, caso o Qt não leve a folha de estilo ao
// tamanho preferido: botões com altura de dedo, caixas de marcar quadradas.
void EnlargeForTouch(wxWindow* root, const navtools::TouchSizes& sizes) {
    if (!root) {
        return;
    }
    for (wxWindow* child : root->GetChildren()) {
        if (auto* button = wxDynamicCast(child, wxButton)) {
            const wxSize best = button->GetBestSize();
            const wxSize min = button->GetMinSize();
            button->SetMinSize(wxSize(std::max(min.GetWidth(), best.GetWidth()), std::max(best.GetHeight(), sizes.button)));
        } else if (auto* check = wxDynamicCast(child, wxCheckBox)) {
            const wxSize best = check->GetBestSize();
            check->SetMinSize(wxSize(std::max(best.GetWidth(), sizes.check), std::max(best.GetHeight(), sizes.check)));
        }
        EnlargeForTouch(child, sizes);
    }
}

wxString ClassOf(const wxObject* object) {
    const wxClassInfo* info = object ? object->GetClassInfo() : nullptr;
    return info ? wxString(info->GetClassName()) : wxString("none");
}

// Android (OpenCPN 5.14, wxQt 3.1.0), pelo opencpn.log do SM-S938B:
// - um toque no painel chega como dois ou mais cliques em menos de meio
//   segundo; uma caixa marcava e desmarcava. Só o primeiro clique de cada
//   controle numa rajada vale (RepeatGuard); a caixa repetida volta atrás;
// - o texto de uma caixa de marcar recebe o toque, mas sem a caixa: tocar
//   no texto marca a caixa da mesma linha;
// - o painel não recebe o movimento do dedo (o press e o release chegam
//   juntos), por isso a rolagem é pelos botões ▲ ▼ e pela barra;
// - um toque ao lado do quadrado da caixa (ou que escorrega antes de soltar)
//   chega à caixa mas não a marca: se o press e o release foram na mesma
//   caixa e nenhum clique veio, o filtro marca a caixa (on_box_tap);
// - o painel não se redesenha depois de uma mudança até ser escondido e
//   mostrado de novo: depois de cada clique que vale, on_changed;
// - a rajada também traz um release sem press antes (log da 1.0.17): um
//   clique só vale se um press chegou ao próprio controle antes dele.
// As primeiras 2000 entradas vão para o opencpn.log, com o nome de cada
// controle, para comparar com uma gravação da tela.
class TouchPanelFilter : public wxEventFilter {
public:
    TouchPanelFilter(wxWindow* panel, std::function<bool(wxWindow*)> on_label_tap,
                     std::function<void(wxCheckBox*)> on_box_tap, std::function<void()> on_changed)
        : m_panel(panel),
          m_on_label_tap(std::move(on_label_tap)),
          m_on_box_tap(std::move(on_box_tap)),
          m_on_changed(std::move(on_changed)) {}

    int FilterEvent(wxEvent& event) override {
        const wxEventType type = event.GetEventType();
        if (type != wxEVT_LEFT_DOWN && type != wxEVT_LEFT_DCLICK && type != wxEVT_LEFT_UP && type != wxEVT_MOTION &&
            type != wxEVT_BUTTON &&
            type != wxEVT_CHECKBOX && type != wxEVT_TOGGLEBUTTON) {
            return Event_Skip;
        }
        wxWindow* target = wxDynamicCast(event.GetEventObject(), wxWindow);
        const bool inside = IsInside(target, m_panel);
        if (type == wxEVT_MOTION) {
            // Só para saber se algum movimento do dedo chega ao painel.
            if (inside && static_cast<wxMouseEvent&>(event).LeftIsDown() && m_motions_logged < 10) {
                ++m_motions_logged;
                Log(type, target, inside, event, "");
            }
            return Event_Skip;
        }
        int result = Event_Skip;
        const char* note = "";
        if (type == wxEVT_LEFT_DOWN || type == wxEVT_LEFT_DCLICK) {
            // Segundo toque rápido: o Qt manda um duplo clique no lugar do press.
            if (inside) {
                if (wxDynamicCast(target, wxControl) && !wxDynamicCast(target, wxStaticText)) {
                    m_down_control = target;
                    m_down_fresh = true;
                }
                auto* box = wxDynamicCast(target, wxCheckBox);
                if (box) {
                    m_pressed_box = box;
                    m_box_clicked = false;
                } else if (m_pressed_box && !IsInside(m_pressed_box, target)) {
                    // O press que sobe da caixa aos pais não apaga; um em outro controle apaga.
                    m_pressed_box = nullptr;
                }
            }
        } else if (type == wxEVT_LEFT_UP) {
            if (inside && wxDynamicCast(target, wxStaticText) && m_on_label_tap && m_on_label_tap(target)) {
                note = " tap-label";
            }
            auto* box = wxDynamicCast(target, wxCheckBox);
            if (inside && box && box == m_pressed_box) {
                m_pressed_box = nullptr;
                // O clique nativo, quando vem, chega logo depois do release.
                // Depois dele, se não veio, a caixa é marcada pelo painel.
                // A lista de marcações pode recriar a caixa antes disso.
                wxWeakRef<wxCheckBox> pressed(box);
                m_panel->CallAfter([this, pressed] {
                    if (pressed && !m_box_clicked && m_on_box_tap) {
                        m_on_box_tap(pressed.get());
                    }
                });
            }
        } else if (inside) {
            if (type == wxEVT_CHECKBOX) {
                m_box_clicked = true;
            }
            // Clique do próprio painel (texto da caixa, toque ao lado) não tem press.
            const bool synthetic = m_allow_next;
            m_allow_next = false;
            const bool pressed = synthetic || (target == m_down_control && m_down_fresh);
            if (target == m_down_control) {
                m_down_fresh = false;
            }
            const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
                                 std::chrono::steady_clock::now().time_since_epoch())
                                 .count();
            const bool repeat =
                navtools::IsRepeatedTap(m_guard, reinterpret_cast<std::uintptr_t>(target), static_cast<long long>(now));
            if (repeat || !pressed) {
                if (type == wxEVT_CHECKBOX) {
                    if (auto* box = wxDynamicCast(target, wxCheckBox)) {
                        box->SetValue(!box->GetValue());
                    }
                }
                result = Event_Processed;
                note = repeat ? " repeat-ignored" : " no-press-ignored";
            } else if (m_on_changed) {
                m_on_changed();
            }
        }
        Log(type, target, inside, event, note);
        return result;
    }

    // Para o painel registrar o que faz por conta própria (marcar, redesenhar).
    void Note(const wxString& text) {
        if (m_left <= 0) {
            return;
        }
        --m_left;
        wxLogMessage("navtools touch: %s", text);
    }

    // O próximo clique é do próprio painel e não precisa de press.
    void AllowNext() { m_allow_next = true; }

private:
    static bool IsInside(wxWindow* window, wxWindow* ancestor) {
        for (wxWindow* w = window; w; w = w->GetParent()) {
            if (w == ancestor) {
                return true;
            }
        }
        return false;
    }

    void Log(wxEventType type, wxWindow* target, bool inside, const wxEvent& event, const char* note) {
        if (m_left <= 0) {
            return;
        }
        --m_left;
        const char* what = type == wxEVT_LEFT_DOWN    ? "down"
                           : type == wxEVT_LEFT_DCLICK ? "dclick"
                           : type == wxEVT_LEFT_UP  ? "up"
                           : type == wxEVT_MOTION   ? "motion"
                           : type == wxEVT_BUTTON   ? "button"
                           : type == wxEVT_CHECKBOX ? "checkbox"
                                                    : "toggle";
        wxString detail;
        if (type == wxEVT_LEFT_DOWN || type == wxEVT_LEFT_DCLICK || type == wxEVT_LEFT_UP || type == wxEVT_MOTION) {
            const wxMouseEvent& mouse = static_cast<const wxMouseEvent&>(event);
            detail = wxString::Format(" at %d,%d", mouse.GetX(), mouse.GetY());
        }
        if (target && wxDynamicCast(target, wxControl)) {
            detail += " \"" + target->GetName() + "\"";
        }
        if (auto* box = wxDynamicCast(target, wxCheckBox)) {
            detail += box->GetValue() ? " checked" : " unchecked";
        }
        wxLogMessage("navtools touch: %s on %s (%s)%s%s capture=%s", what, ClassOf(target), inside ? "panel" : "other",
                     detail, note, ClassOf(wxWindow::GetCapture()));
    }

    wxWindow* m_panel = nullptr;
    std::function<bool(wxWindow*)> m_on_label_tap;
    std::function<void(wxCheckBox*)> m_on_box_tap;
    std::function<void()> m_on_changed;
    wxCheckBox* m_pressed_box = nullptr;
    bool m_box_clicked = false;
    wxWindow* m_down_control = nullptr;
    bool m_down_fresh = false;
    bool m_allow_next = false;
    navtools::RepeatGuard m_guard;
    int m_motions_logged = 0;
    int m_left = 2000;
};

// Legenda de cada botão de modo, no máximo 10 caracteres em cada idioma
// (tests/test_i18n.py confere). CENT e OFF CENT não se traduzem.
wxString ModeSubtitleText(navtools::ModeSubtitle subtitle) {
    switch (subtitle) {
        case navtools::ModeSubtitle::Snap:
            return _("Snap");
        case navtools::ModeSubtitle::Free:
            return _("Free");
        case navtools::ModeSubtitle::Locked:
            return _("Locked");
        case navtools::ModeSubtitle::Unlocked:
            return _("Unlocked");
        case navtools::ModeSubtitle::Together:
            return _("Together");
        case navtools::ModeSubtitle::Separate:
            return _("Separate");
        case navtools::ModeSubtitle::Adjust:
            return _("Adjust");
        case navtools::ModeSubtitle::Move:
            return _("Move");
        case navtools::ModeSubtitle::Cent:
            return _("CENT");
        case navtools::ModeSubtitle::OffCent:
            return _("OFF CENT");
    }
    return wxString();
}

}  // namespace

// Botão de modo do painel (Snap, Lock, Together, Adjust, CENT): o ícone de
// data/icons/ do modo ocupa a moldura de cantos arredondados desenhada aqui, e
// a legenda fica embaixo da moldura, tudo no mesmo controle, para o toque na legenda também
// valer no Android. O botão não muda o próprio valor: o clique manda
// wxEVT_TOGGLEBUTTON e o painel troca o modo. Assim o filtro de toque do
// Android descarta a repetição antes de qualquer mudança. Sem o SVG, só a
// legenda. Como o ShipCentreButton da 1.0.8, desenha tudo no miolo, sem o
// bitmap do wxToggleButton do wxMSW.
class ModeIconButton : public wxControl {
public:
    using IconSource = std::function<wxBitmap(const char* name, int side)>;

    ModeIconButton(wxWindow* parent, navtools::PanelMode mode, bool stored, IconSource icons)
        : wxControl(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE | wxWANTS_CHARS | wxFULL_REPAINT_ON_RESIZE),
          m_mode(mode),
          m_stored(stored),
          m_icons(std::move(icons)) {
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        Bind(wxEVT_PAINT, &ModeIconButton::OnPaint, this);
        Bind(wxEVT_ERASE_BACKGROUND, [](wxEraseEvent&) {});
        Bind(wxEVT_LEFT_DOWN, &ModeIconButton::OnLeftDown, this);
        Bind(wxEVT_LEFT_DCLICK, &ModeIconButton::OnLeftDown, this);
        Bind(wxEVT_LEFT_UP, &ModeIconButton::OnLeftUp, this);
        Bind(wxEVT_ENTER_WINDOW, &ModeIconButton::OnEnter, this);
        Bind(wxEVT_LEAVE_WINDOW, &ModeIconButton::OnLeave, this);
        Bind(wxEVT_KEY_DOWN, &ModeIconButton::OnKeyDown, this);
        Bind(wxEVT_SET_FOCUS, &ModeIconButton::OnFocus, this);
        Bind(wxEVT_KILL_FOCUS, &ModeIconButton::OnFocus, this);
        Bind(wxEVT_MOUSE_CAPTURE_LOST, &ModeIconButton::OnCaptureLost, this);
    }

    bool GetValue() const { return m_stored; }

    void SetValue(bool stored) {
        if (stored == m_stored) {
            return;
        }
        m_stored = stored;
        Refresh();
    }

    // Teclas presas (só desktop): o botão mostra o modo em vigor até soltar.
    void SetModifiers(const navtools::ModeModifiers& modifiers) {
        const navtools::ModeFace before = Face();
        m_modifiers = modifiers;
        if (Face().on != before.on) {
            Refresh();
        }
    }

    navtools::ModeFace Face() const { return navtools::ModeButtonFace(m_mode, m_stored, m_modifiers); }

    // Esquema de cores novo ou idioma: redesenha e mede de novo.
    void Restyle() {
        m_cache.clear();
        InvalidateBestSize();
        Refresh();
    }

    // Lado da moldura do ícone em pixels: 48 DIP no desktop; no toque o
    // painel passa o lado do botão de toque (TouchSizes::button).
    void SetFrameSide(int side) {
        m_frame_side = side;
        InvalidateBestSize();
        Refresh();
    }

    bool AcceptsFocus() const override { return IsEnabled(); }

private:
    int FrameSide() const { return m_frame_side > 0 ? m_frame_side : FromDIP(48); }

    static int Luma(const wxColour& colour) {
        return (colour.Red() * 30 + colour.Green() * 59 + colour.Blue() * 11) / 100;
    }

    static wxColour Shift(const wxColour& colour, int red, int green, int blue) {
        auto clamp = [](int value) { return std::max(0, std::min(255, value)); };
        return wxColour(clamp(colour.Red() + red), clamp(colour.Green() + green), clamp(colour.Blue() + blue));
    }

    // Ícone no tamanho em pixels, com os cantos cortados em curva de raio
    // `radius` (alfa transparente fora); um arquivo que falta fica como vazio.
    const wxBitmap& Icon(const char* name, int side, int radius) {
        const std::string key = std::string(name) + "@" + std::to_string(side) + "r" + std::to_string(radius);
        auto found = m_cache.find(key);
        if (found == m_cache.end()) {
            wxBitmap bitmap = m_icons ? m_icons(name, side) : wxBitmap();
            if (bitmap.IsOk() && radius > 0) {
                wxImage image = bitmap.ConvertToImage();
                if (!image.HasAlpha()) {
                    image.InitAlpha();  // também passa a máscara, se houver, para o alfa
                }
                const int w = image.GetWidth();
                const int h = image.GetHeight();
                const int s = std::min(w, h);
                const int ox = (w - s) / 2;
                const int oy = (h - s) / 2;
                unsigned char* alpha = image.GetAlpha();
                for (int y = 0; alpha && y < h; ++y) {
                    for (int x = 0; x < w; ++x) {
                        const int cover = RoundedSquareAlpha(x - ox, y - oy, s, radius);
                        unsigned char& a = alpha[y * w + x];
                        a = static_cast<unsigned char>(a * cover / 255);
                    }
                }
                bitmap = wxBitmap(image);
            }
            found = m_cache.emplace(key, bitmap.IsOk() ? bitmap : wxBitmap()).first;
        }
        return found->second;
    }

    wxSize SubtitleExtent(wxDC& dc) const {
        // Mede as duas legendas: o botão não muda de largura ao trocar o modo.
        int width = 0;
        int height = 0;
        for (bool on : {false, true}) {
            const wxSize text = dc.GetTextExtent(ModeSubtitleText(navtools::ModeButtonFace(m_mode, on, {}).subtitle));
            width = std::max(width, text.x);
            height = std::max(height, text.y);
        }
        return wxSize(width, height);
    }

    void OnPaint(wxPaintEvent&) {
        wxAutoBufferedPaintDC dc(this);
        const wxRect rect = GetClientRect();
        const wxColour parent = GetParent() ? GetParent()->GetBackgroundColour() : wxColour(240, 240, 240);
        const wxColour back = parent.IsOk() ? parent : wxColour(240, 240, 240);
        dc.SetBackground(wxBrush(back));
        dc.Clear();

        const navtools::ModeFace face = Face();
        const bool dark = Luma(back) < 90;
        const bool pressed = m_armed && IsEnabled();
        wxColour fill = dark ? back : wxSystemSettings::GetColour(wxSYS_COLOUR_BTNFACE);
        if (face.on) {
            fill = dark ? Shift(back, 24, 52, 96) : Shift(fill, -30, -18, 10);
        }
        if (pressed) {
            fill = Shift(fill, -16, -16, -16);
        } else if (m_hover && IsEnabled()) {
            fill = Shift(fill, 14, 14, 14);
        }
        const int border = std::max(1, FromDIP(1));
        const wxColour ink = IsEnabled() ? GetForegroundColour() : wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT);
        wxColour edge = face.on ? wxSystemSettings::GetColour(wxSYS_COLOUR_HIGHLIGHT) : Shift(back, -70, -70, -70);
        if (dark) {
            edge = face.on ? Shift(back, 60, 110, 180) : ink;
        }
        dc.SetFont(GetFont());
        const wxString subtitle = ModeSubtitleText(face.subtitle);
        const wxSize text = dc.GetTextExtent(subtitle.empty() ? wxString(" ") : subtitle);
        const int gap = FromDIP(4);
        // Sem margem: a moldura é o quadrado do ícone, no alto e centrado, e a
        // legenda fica embaixo dela.
        const ModeButtonLayout layout =
            LayoutModeButton(rect.width, rect.height, text.x, text.y, 0, gap, FrameSide());
        const wxRect frame(layout.icon_x, layout.icon_y, layout.icon_side, layout.icon_side);
        const double radius = FromDIP(6);
        const int pen = face.on ? 2 * border : border;
        wxRect outline = frame;
        outline.Deflate(pen / 2);
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.SetBrush(wxBrush(fill));
        dc.DrawRoundedRectangle(outline, radius);

        // O ícone enche a moldura até a borda, com os cantos cortados na curva
        // dela; a borda vem por cima.
        wxRect inner = frame;
        inner.Deflate(pen);
        const int side = std::min(inner.width, inner.height);
        const int inner_radius = std::max(0, static_cast<int>(radius) - pen);
        const wxBitmap& icon = side > 4 ? Icon(face.icon, side, inner_radius) : wxNullBitmap;
        if (icon.IsOk()) {
            dc.DrawBitmap(icon, inner.x + (inner.width - icon.GetWidth()) / 2,
                          inner.y + (inner.height - icon.GetHeight()) / 2, true);
        }
        dc.SetPen(wxPen(edge, pen));
        dc.SetBrush(*wxTRANSPARENT_BRUSH);
        dc.DrawRoundedRectangle(outline, radius);
        // Sem o arquivo a moldura fica vazia e a legenda continua embaixo.
        dc.SetTextForeground(ink);
        dc.SetBackgroundMode(wxTRANSPARENT);
        dc.DrawText(subtitle, layout.text_x, layout.text_y);

        if (HasFocus()) {
            wxRect focus = frame;
            focus.Inflate(FromDIP(2));
            focus.Intersect(rect);
            if (focus.width > 0 && focus.height > 0) {
                wxRendererNative::Get().DrawFocusRect(this, dc, focus, 0);
            }
        }
    }

    // Largura: a moldura ou a legenda mais larga do próprio modo; o painel
    // depois iguala os cinco botões (EqualizeModeButtons).
    wxSize DoGetBestSize() const override {
        wxClientDC dc(const_cast<ModeIconButton*>(this));
        dc.SetFont(GetFont());
        const wxSize text = SubtitleExtent(dc);
        const int pad = FromDIP(4);
        const int gap = FromDIP(4);
        const int side = FrameSide();
        return wxSize(std::max(side, text.x) + 2 * pad, side + gap + text.y + pad);
    }

    void FireToggle() {
        wxCommandEvent event(wxEVT_TOGGLEBUTTON, GetId());
        event.SetEventObject(this);
        event.SetInt(m_stored ? 0 : 1);
        ProcessWindowEvent(event);
    }

    void OnLeftDown(wxMouseEvent&) {
        if (!IsEnabled()) {
            return;
        }
        m_armed = true;
        // No toque o Qt já entrega o soltar a este botão; a captura pode ficar presa.
        if (!TouchLayout() && !HasCapture()) {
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

    void OnEnter(wxMouseEvent& event) {
        event.Skip();
        m_hover = true;
        Refresh();
    }

    void OnLeave(wxMouseEvent& event) {
        event.Skip();
        m_hover = false;
        Refresh();
    }

    void OnKeyDown(wxKeyEvent& event) {
        const int key = event.GetKeyCode();
        if (key == WXK_SPACE || key == WXK_RETURN || key == WXK_NUMPAD_ENTER) {
            // Tecla presa não fica trocando o modo. O wxQt 3.1.0 do Android
            // não tem IsAutoRepeat (e ali não há teclado físico).
#if wxCHECK_VERSION(3, 2, 0)
            if (event.IsAutoRepeat()) {
                return;
            }
#endif
            FireToggle();
            return;
        }
        event.Skip();
    }

    void OnFocus(wxFocusEvent& event) {
        Refresh();
        event.Skip();
    }

    void OnCaptureLost(wxMouseCaptureLostEvent&) {
        m_armed = false;
        Refresh();
    }

    navtools::PanelMode m_mode;
    bool m_stored = false;
    navtools::ModeModifiers m_modifiers;
    IconSource m_icons;
    std::map<std::string, wxBitmap> m_cache;
    bool m_armed = false;
    bool m_hover = false;
    int m_frame_side = 0;
};

namespace {

// Os cinco botões de modo com o mesmo tamanho: o do maior entre eles.
void EqualizeModeButtons(const std::vector<ModeIconButton*>& buttons) {
    wxSize size(0, 0);
    for (ModeIconButton* button : buttons) {
        size.IncTo(button->GetBestSize());
    }
    for (ModeIconButton* button : buttons) {
        button->SetMinSize(size);
    }
}

}  // namespace

namespace {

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
                char separator,
                double touch_ui = 0.0)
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
        auto* row = new wxBoxSizer(wxHORIZONTAL);
        if (touch_ui > 0.0) {
            // Toque: as setas do wxSpinButton têm menos de 1 mm no aparelho.
            // Botões − e + do tamanho do dedo, campo largo e teclado numérico.
            m_touch = true;
            const navtools::TouchSizes sizes = navtools::TouchSizesFor(touch_ui);
            m_minus = new wxButton(this, wxID_ANY, U8("\xE2\x88\x92"), wxDefaultPosition, wxSize(sizes.button, sizes.button),
                                   wxBU_EXACTFIT);
            m_plus = new wxButton(this, wxID_ANY, "+", wxDefaultPosition, wxSize(sizes.button, sizes.button),
                                  wxBU_EXACTFIT);
            m_minus->SetMinSize(wxSize(sizes.button, sizes.button));
            m_plus->SetMinSize(wxSize(sizes.button, sizes.button));
            m_text->SetMinSize(wxSize(sizes.field, sizes.button));
            row->Add(m_minus, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
            row->Add(m_text, 1, wxALIGN_CENTER_VERTICAL);
            row->Add(m_plus, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 4);
            SetSizer(row);
            const int width = sizes.field + 2 * sizes.button + 8;
            SetInitialSize(wxSize(width, -1));
            SetMinSize(wxSize(width, -1));
            m_minus->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Step(-1); });
            m_plus->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Step(1); });
            PrepareNumericKeyboard(m_text);
            m_text->Bind(wxEVT_LEFT_UP, [this](wxMouseEvent& event) {
                event.Skip();
                CallAfter([this] { ShowSoftKeyboard(m_text); });
            });
        } else {
            m_spin = new wxSpinButton(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxSP_VERTICAL);
            row->Add(m_text, 1, wxEXPAND);
            row->Add(m_spin, 0, wxEXPAND);
            SetSizer(row);
            SetInitialSize(wxSize(110, -1));
            SetMinSize(wxSize(110, -1));
        }

        m_text->Bind(wxEVT_CHAR_HOOK, [this](wxKeyEvent& event) { OnCharHook(event); });
        m_text->Bind(wxEVT_KEY_DOWN, [this](wxKeyEvent& event) { OnKeyDown(event); });
        m_text->Bind(wxEVT_CHAR, [this](wxKeyEvent& event) { OnChar(event); });
        m_text->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { OnText(); });
        m_text->Bind(wxEVT_TEXT_PASTE, [this](wxClipboardTextEvent& event) { OnPaste(event); });
        m_text->Bind(wxEVT_KILL_FOCUS, [this](wxFocusEvent& event) {
            Commit();
            event.Skip();
        });
        m_text->Bind(wxEVT_MOUSEWHEEL, [this](wxMouseEvent& event) { OnWheel(event); });
        if (m_spin) {
            m_spin->Bind(wxEVT_SPIN_UP, [this](wxSpinEvent&) { Step(1); });
            m_spin->Bind(wxEVT_SPIN_DOWN, [this](wxSpinEvent&) { Step(-1); });
        }
    }

    // Os filhos saem antes dos membros: os eventos deles usam os membros daqui.
    ~DecimalSpin() override {
        m_on_change = nullptr;
        m_on_navigate = nullptr;
        DestroyChildren();
    }

    double GetValue() const {
        double parsed = m_value;
        if (ReadText(parsed)) {
            return parsed;
        }
        return m_value;
    }

    void SetValue(double value) { ShowValue(value, navtools::kDisplayedDecimalSeparator, false); }

    void SetOnChange(std::function<void()> callback) { m_on_change = std::move(callback); }

    // true consome a tecla. Tab e Enter passam por CHAR_HOOK antes de o
    // diálogo navegar, no MSW, no GTK e no wxQt.
    void SetOnNavigate(std::function<bool(bool tab)> callback) { m_on_navigate = std::move(callback); }

    void FocusSelectAll() {
        if (!m_text) {
            return;
        }
        m_text->SetFocus();
        m_text->SelectAll();
        if (m_touch) {
            ShowSoftKeyboard(m_text);
        }
    }

    // Nomes para o log do toque (o wxQt não devolve o rótulo dos botões).
    void NameParts(const wxString& prefix) {
        if (m_minus) {
            m_minus->SetName(prefix + " -");
        }
        if (m_plus) {
            m_plus->SetName(prefix + " +");
        }
        m_text->SetName(prefix + " field");
    }

    void DismissKeyboard() { HideSoftKeyboard(m_text); }

    void AssignTip(const wxString& tip) {
        wxWindow::SetToolTip(tip);
        m_text->SetToolTip(tip);
        if (m_spin) {
            m_spin->SetToolTip(tip);
        }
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
        double parsed = m_value;
        ReadText(parsed);
        ShowValue(parsed, navtools::kDisplayedDecimalSeparator, false);
        Notify();
    }

    void Step(int direction) {
        ShowValue(GetValue() + direction * m_increment, navtools::kDisplayedDecimalSeparator, true);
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

    bool EnterKey(int code) const { return code == WXK_RETURN || code == WXK_NUMPAD_ENTER; }

    bool PlainTab(const wxKeyEvent& event) const {
        return event.GetKeyCode() == WXK_TAB && !event.HasModifiers();
    }

    // Aplica o texto e, se o painel consumir a tecla, não deixa o diálogo
    // mover o foco por conta própria.
    bool DispatchNav(bool tab) {
        Commit();
        return m_on_navigate && m_on_navigate(tab);
    }

    void OnCharHook(wxKeyEvent& event) {
        const bool enter = EnterKey(event.GetKeyCode());
        const bool tab = PlainTab(event);
        if (enter || tab) {
            m_nav_from_hook = true;
            if (DispatchNav(tab)) {
                return;
            }
            m_nav_from_hook = false;
        } else {
            m_nav_from_hook = false;
        }
        event.Skip();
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
        if (EnterKey(code)) {
            if (!m_nav_from_hook) {
                DispatchNav(false);
            }
            m_nav_from_hook = false;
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
    wxButton* m_minus = nullptr;
    wxButton* m_plus = nullptr;
    bool m_touch = false;
    std::function<void()> m_on_change;
    std::function<bool(bool tab)> m_on_navigate;
    bool m_nav_from_hook = false;
};

NavToolsPanel::NavToolsPanel(wxWindow* parent, NavToolsHost* host, const NavToolsState& state)
    : wxFrame(parent, wxID_ANY, _("Nautical tools"), wxDefaultPosition, wxDefaultSize, PanelStyle(parent)),
      m_host(host) {
    const double touch_ui = TouchLayout() ? (m_host ? m_host->UiScale() : 1.0) : 0.0;
    if (TouchLayout()) {
        // Antes dos filhos: o estilo vale para cada controle criado depois.
        ApplyTouchStyle(this, touch_ui);
        m_touch_log = std::make_unique<TouchPanelFilter>(
            this, [this](wxWindow* label) { return TapLabel(label); },
            [this](wxCheckBox* box) { TapBox(box, "box-tap"); }, [this] { RequestTouchRepaint(); });
        wxEvtHandler::AddFilter(m_touch_log.get());
    }
    auto* root = new wxBoxSizer(wxHORIZONTAL);
    wxWindow* controls_parent = this;
    if (TouchLayout()) {
        m_controls_scroll = new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL | wxBORDER_NONE);
        m_controls_scroll->SetScrollRate(0, navtools::ScalePx(16, touch_ui));
        // Redesenha depois de rolar: no aparelho ficavam restos da posição anterior.
        auto repaint = [this](wxScrollWinEvent& event) {
            event.Skip();
            RequestTouchRepaint();
        };
        m_controls_scroll->Bind(wxEVT_SCROLLWIN_TOP, repaint);
        m_controls_scroll->Bind(wxEVT_SCROLLWIN_BOTTOM, repaint);
        m_controls_scroll->Bind(wxEVT_SCROLLWIN_LINEUP, repaint);
        m_controls_scroll->Bind(wxEVT_SCROLLWIN_LINEDOWN, repaint);
        m_controls_scroll->Bind(wxEVT_SCROLLWIN_PAGEUP, repaint);
        m_controls_scroll->Bind(wxEVT_SCROLLWIN_PAGEDOWN, repaint);
        m_controls_scroll->Bind(wxEVT_SCROLLWIN_THUMBTRACK, repaint);
        m_controls_scroll->Bind(wxEVT_SCROLLWIN_THUMBRELEASE, repaint);
        controls_parent = m_controls_scroll;
        m_controls_host = m_controls_scroll;
    }
    auto* body = new wxPanel(controls_parent);
    m_controls = body;
    auto* sizer = new wxBoxSizer(wxVERTICAL);


    // Os cinco modos numa fileira de botões com ícone e legenda (1.0.19). O
    // texto das antigas caixas fica no nome do controle e na dica.
    auto icons = [this](const char* name, int side) {
        return m_host ? m_host->ModeIconBitmap(name, side) : wxBitmap();
    };
    // Grade de 3 colunas: células iguais, e o quarto e o quinto botões descem
    // para a segunda linha em vez de sair pela borda (Android).
    auto* mode_row = new wxGridSizer(3, 6, 6);
    auto add_mode = [&](navtools::PanelMode mode, bool stored, const wxString& label, const wxString& tip) {
        auto* button = new ModeIconButton(body, mode, stored, icons);
        button->SetName(label);
        button->SetToolTip(tip.empty() ? label : label + "\n\n" + tip);
        if (TouchLayout()) {
            button->SetFrameSide(navtools::TouchSizesFor(touch_ui).button);
        }
        mode_row->Add(button, 0, wxALIGN_CENTER_HORIZONTAL);
        m_mode_buttons.push_back(button);
        return button;
    };
    m_snap = add_mode(navtools::PanelMode::Snap, state.snap_enabled, _("Snap to tangent/center (or Shift)"), _(
        "With the two tools separate, the ruler (EBL) snaps to the center or the tangent of the dividers (VRM), and the "
        "dividers (VRM) snap to the line. Hold Shift to snap for that drag only. It stays inactive while Alt, or adjust "
        "radius/angle, is rotating the line or changing the radius."));
    m_chart_lock = add_mode(navtools::PanelMode::Lock, false, _("Lock on the chart (or Ctrl)"), _(
        "The click passes through the ruler (EBL) and the dividers (VRM) and selects the chart object. Hold Ctrl to lock only "
        "while the key is down. When checked, it turns itself off after 10 minutes and is not saved."));
    m_together = add_mode(navtools::PanelMode::Together, state.keep_together,
                          _("Keep ruler (EBL) and dividers (VRM) together"), _(
        "The ruler (EBL) passes through the center of the dividers (VRM). Dragging the line, the circumference, or the cross "
        "moves both. With Alt, or with adjust radius/angle, the line rotates the bearing and the circumference "
        "changes the radius. Center moves both to the center of the chart."));
    m_adjust = add_mode(navtools::PanelMode::Adjust, state.adjust_on_drag,
                        _("Adjust radius/angle while dragging (or Alt)"), _(
        "Dragging the circumference changes the radius, and dragging the line rotates the true bearing about the "
        "anchor. The cross keeps moving the center. When this is off, hold Alt to adjust for that drag only. The "
        "option is saved."));
    // O diálogo abre em OFF CENT; a dica acompanha o modo (SetShipCentreMode).
    m_cent = add_mode(navtools::PanelMode::Cent, false, "CENT", wxString());
    EqualizeModeButtons(m_mode_buttons);
    sizer->Add(mode_row, 0, wxBOTTOM, 8);

    if (TouchLayout()) {
        m_center_here = new wxButton(body, wxID_ANY, _("Center ERBL here"));
        m_center_here->SetToolTip(
            _("Tap the chart to place the ruler (EBL) and the dividers (VRM) at that point."));
        sizer->Add(m_center_here, 0, wxBOTTOM, 8);
    }

    m_ruler = AddCheck(body, sizer, _("Parallel ruler (EBL)"), 2);
    m_ruler->SetValue(state.ruler_enabled);
    m_ruler->SetToolTip(_("Draws a rhumb line at the true bearing."));

    const char separator = navtools::kDisplayedDecimalSeparator;

    sizer->Add(new wxStaticText(body, wxID_ANY, _("True bearing (°)")), 0, wxTOP, 2);
    auto* bearing_row = new wxBoxSizer(wxHORIZONTAL);
    m_bearing = new DecimalSpin(body,
                                0.0,
                                359.9,
                                navtools::NormalizeBearing(state.ruler_bearing_deg),
                                0.1,
                                1,
                                separator,
                                touch_ui);
    m_bearing->AssignTip(_(
        "From 0.0° to 359.9°. 000° is true north and 090° is east. A point or a comma can be typed or pasted, "
        "without selecting the text."));
    bearing_row->Add(m_bearing, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
    m_ruler_center = new wxButton(body, wxID_ANY, _("Center"));
    m_ruler_center->SetToolTip(_(
        "Places the ruler (EBL) at the center of the visible chart and turns it on. With the two kept together, it "
        "centers the dividers (VRM) as well."));
    bearing_row->Add(m_ruler_center, 0, wxALIGN_CENTER_VERTICAL);
    sizer->Add(bearing_row, 0, wxTOP, 2);
    m_bearing_readout = new wxStaticText(body, wxID_ANY, wxEmptyString);
    sizer->Add(m_bearing_readout, 0, TouchLayout() ? (wxTOP | wxEXPAND) : wxTOP, 2);

    sizer->AddSpacer(10);

    m_compass = AddCheck(body, sizer, _("Nautical dividers (VRM)"), 2);
    m_compass->SetValue(state.compass_enabled);
    m_compass->SetToolTip(_("Draws a circle of constant geodesic distance."));

    sizer->Add(new wxStaticText(body, wxID_ANY, _("Radius (NM)")), 0, wxTOP, 2);
    auto* radius_row = new wxBoxSizer(wxHORIZONTAL);
    m_radius = new DecimalSpin(body,
                               0.01,
                               9999.0,
                               std::max(0.01, state.compass_radius_nm),
                               0.1,
                               2,
                               separator,
                               touch_ui);
    m_radius->AssignTip(_(
        "Nautical miles. Decimals are accepted, for example 0.50 or 2.50. A point or a comma can be typed or "
        "pasted, without selecting the text."));
    radius_row->Add(m_radius, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
    m_compass_center = new wxButton(body, wxID_ANY, _("Center"));
    m_compass_center->SetToolTip(_(
        "Places the dividers (VRM) at the center of the visible chart and turns them on. With the two kept together, it "
        "centers the ruler (EBL) as well."));
    radius_row->Add(m_compass_center, 0, wxALIGN_CENTER_VERTICAL);
    sizer->Add(radius_row, 0, wxTOP, 2);
    m_radius_readout = new wxStaticText(body, wxID_ANY, wxEmptyString);
    sizer->Add(m_radius_readout, 0, TouchLayout() ? (wxTOP | wxEXPAND) : wxTOP, 2);

    m_quick = new wxButton(body, wxID_ANY, _("New ERBL"));
    m_quick->SetToolTip(_(
        "Turns on the EBL and the VRM and selects Radius (NM), ready to type, then moves to True bearing (°)."));
    sizer->Add(m_quick, 0, wxTOP, 8);

    auto* mark_row = new wxBoxSizer(wxHORIZONTAL);
    m_save_mark = new wxButton(body, wxID_ANY, _("Save marking"));
    m_save_mark->SetToolTip(_(
        "Arms a selection on the chart. Drag a rectangle, or click for a circle about 2 cm across. The part of the "
        "live ERBL inside the area is saved in pencil gray."));
    m_toggle_marks = new wxButton(body, wxID_ANY, _("Show markings"));
    m_toggle_marks->SetToolTip(_("Saved markings"));
    mark_row->Add(m_save_mark, 0, wxRIGHT, 6);
    mark_row->Add(m_toggle_marks, 0);
    sizer->Add(mark_row, 0, wxTOP, 10);

    body->SetSizer(sizer);
    wxBoxSizer* scroll_sizer = nullptr;
    if (TouchLayout()) {
        scroll_sizer = new wxBoxSizer(wxVERTICAL);
        scroll_sizer->Add(body, 0, wxEXPAND);
        m_controls_scroll->SetSizer(scroll_sizer);
    } else {
        m_controls_host = body;
    }

    // No toque as marcações ficam dentro da mesma rolagem, abaixo dos
    // controles: numa caixa à parte ficavam com 1 cm de altura (gravação 1.0.17).
    m_marks_side = new wxPanel(TouchLayout() ? static_cast<wxWindow*>(m_controls_scroll) : static_cast<wxWindow*>(this));
    auto* side = new wxBoxSizer(wxVERTICAL);
    auto* side_title = new wxStaticText(m_marks_side, wxID_ANY, _("Saved markings"));
    side_title->SetToolTip(_("Time is UTC."));
    side->Add(side_title, 0, wxLEFT | wxRIGHT | wxTOP, 8);
    m_marks_empty = new wxStaticText(m_marks_side, wxID_ANY, _("No saved markings"));
    side->Add(m_marks_empty, 0, wxLEFT | wxRIGHT | wxTOP, 8);
    m_marks_rows = new wxBoxSizer(wxVERTICAL);
    if (TouchLayout()) {
        m_marks_list = new wxPanel(m_marks_side);
        m_marks_list->SetSizer(m_marks_rows);
        side->Add(m_marks_list, 0, wxEXPAND | wxALL, 4);
    } else {
        m_marks_scroll =
            new wxScrolledWindow(m_marks_side, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL | wxBORDER_NONE);
        m_marks_scroll->SetScrollRate(0, FromDIP(16));
        m_marks_scroll->SetMinSize(FromDIP(wxSize(300, 180)));
        m_marks_scroll->SetSizer(m_marks_rows);
        m_marks_list = m_marks_scroll;
        side->Add(m_marks_scroll, 1, wxEXPAND | wxALL, 4);
    }
    m_delete_all = new wxButton(m_marks_side, wxID_ANY, _("Delete all"));
    m_delete_all->SetToolTip(_("Deletes every saved marking."));
    side->Add(m_delete_all, 0, wxLEFT | wxRIGHT | wxBOTTOM, 8);
    m_marks_side->SetSizer(side);
    if (scroll_sizer) {
        scroll_sizer->Add(m_marks_side, 0, wxEXPAND | wxTOP, 8);
        scroll_sizer->Show(m_marks_side, false);
    } else {
        m_marks_side->SetMinSize(FromDIP(wxSize(320, 240)));
    }

    // No toque o painel ocupa a largura toda: os controles ficam com o espaço.
    root->Add(m_controls_host, TouchLayout() ? 1 : 0, wxEXPAND | wxALL, 8);
    if (!scroll_sizer) {
        root->Add(m_marks_side, 0, wxEXPAND | wxTOP | wxBOTTOM | wxRIGHT, 8);
        root->Show(m_marks_side, false);
    }
    if (TouchLayout()) {
        // Barra fixa em cima, fora da rolagem: ▲ ▼ rolam o painel e Close fica
        // sempre à vista (a janela do Android não tem barra de título nem X).
        m_touch_bar = new wxPanel(this);
        auto* bar = new wxBoxSizer(wxHORIZONTAL);
        auto* up = new wxButton(m_touch_bar, wxID_ANY, U8("\xE2\x96\xB2"));
        auto* down = new wxButton(m_touch_bar, wxID_ANY, U8("\xE2\x96\xBC"));
        m_close = new wxButton(m_touch_bar, wxID_ANY, _("Close"));
        const navtools::TouchSizes sizes = navtools::TouchSizesFor(touch_ui);
        up->SetMinSize(wxSize(2 * sizes.button, sizes.button));
        down->SetMinSize(wxSize(2 * sizes.button, sizes.button));
        bar->Add(up, 0, wxRIGHT, 8);
        bar->Add(down, 0);
        bar->AddStretchSpacer(1);
        bar->Add(m_close, 0);
        m_touch_bar->SetSizer(bar);
        up->SetName("up");
        down->SetName("down");
        up->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ScrollPage(-1); });
        down->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ScrollPage(1); });
        m_touch_outer = new wxBoxSizer(wxVERTICAL);
        m_touch_outer->Add(m_touch_bar, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 8);
        m_touch_outer->Add(root, 1, wxEXPAND);
        SetSizer(m_touch_outer);
    } else {
        SetSizer(root);
    }

    m_together->Bind(wxEVT_TOGGLEBUTTON, &NavToolsPanel::OnKeepTogetherToggle, this);
    m_snap->Bind(wxEVT_TOGGLEBUTTON, &NavToolsPanel::OnSnapToggle, this);
    m_adjust->Bind(wxEVT_TOGGLEBUTTON, &NavToolsPanel::OnAdjustDragToggle, this);
    m_chart_lock->Bind(wxEVT_TOGGLEBUTTON, &NavToolsPanel::OnChartLockToggle, this);
    m_cent->Bind(wxEVT_TOGGLEBUTTON, &NavToolsPanel::OnCentred, this);
    if (!TouchLayout()) {
        // Tecla solta fora da carta: o próximo movimento sobre os botões corrige.
        for (ModeIconButton* button : m_mode_buttons) {
            button->Bind(wxEVT_MOTION, [this](wxMouseEvent& event) {
                event.Skip();
                SetHeldModifiers(event.ShiftDown(), event.ControlDown(), event.AltDown());
            });
        }
    }
    m_ruler->Bind(wxEVT_CHECKBOX, &NavToolsPanel::OnRulerToggle, this);
    m_compass->Bind(wxEVT_CHECKBOX, &NavToolsPanel::OnCompassToggle, this);
    m_ruler_center->Bind(wxEVT_BUTTON, &NavToolsPanel::OnRulerCenter, this);
    m_compass_center->Bind(wxEVT_BUTTON, &NavToolsPanel::OnCompassCenter, this);
    m_save_mark->Bind(wxEVT_BUTTON, &NavToolsPanel::OnSaveMark, this);
    m_quick->Bind(wxEVT_BUTTON, &NavToolsPanel::OnQuickErbl, this);
    m_toggle_marks->Bind(wxEVT_BUTTON, &NavToolsPanel::OnToggleMarks, this);
    if (m_center_here) {
        m_center_here->Bind(wxEVT_BUTTON, &NavToolsPanel::OnCenterHere, this);
    }
    if (m_close) {
        m_close->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); });
    }
    m_delete_all->Bind(wxEVT_BUTTON, &NavToolsPanel::OnPencilDeleteAll, this);
    m_bearing->SetOnChange([this] { PublishBearing(); });
    m_radius->SetOnChange([this] { PublishRadius(); });
    m_radius->SetOnNavigate([this](bool) {
        NoteTouch("keyboard: next on radius");
        CallAfter([this] {
            if (m_bearing) {
                m_bearing->FocusSelectAll();
            }
        });
        return true;
    });
    m_bearing->SetOnNavigate([this](bool tab) {
        if (TouchLayout() && !tab) {
            // ✓ no teclado do Android: o valor já foi aplicado; fecha o teclado.
            NoteTouch("keyboard: done on bearing");
            CallAfter([this] {
                if (m_bearing) {
                    m_bearing->DismissKeyboard();
                }
                RequestTouchRepaint();
            });
        }
        return !tab;
    });
    if (TouchLayout()) {
        m_ruler_center->SetName("ruler Center");
        m_compass_center->SetName("dividers Center");
        m_quick->SetName("New ERBL");
        m_save_mark->SetName("Save marking");
        m_toggle_marks->SetName("Show markings");
        m_delete_all->SetName("Delete all");
        if (m_center_here) {
            m_center_here->SetName("Center ERBL here");
        }
        if (m_close) {
            m_close->SetName("Close");
        }
        m_bearing->NameParts("bearing");
        m_radius->NameParts("radius");
        m_repaint_timer.SetOwner(this);
        Bind(wxEVT_TIMER, [this](wxTimerEvent& event) {
            if (&event.GetTimer() == &m_repaint_timer) {
                RequestTouchRepaint();
            } else {
                event.Skip();
            }
        });
#if defined(__WXQT__)
        // Teclado do Android abrindo e fechando: registra e redesenha depois.
        QInputMethod* input = QGuiApplication::inputMethod();
        QWidget* context = GetHandle();
        if (input && context) {
            const QMetaObject::Connection connection =
                QObject::connect(input, &QInputMethod::visibleChanged, context, [this] {
                    const QInputMethod* method = QGuiApplication::inputMethod();
                    NoteTouch(method && method->isVisible() ? "keyboard shown" : "keyboard hidden");
                    RequestTouchRepaint(300);
                });
            m_disconnect_keyboard = [connection] { QObject::disconnect(connection); };
        }
#endif
    }
    Bind(wxEVT_CLOSE_WINDOW, &NavToolsPanel::OnClose, this);
    Bind(wxEVT_CHAR_HOOK, [this](wxKeyEvent& event) {
        // Foco no painel: as teclas não passam pelo KeyboardEventHook da carta.
        SetHeldModifiers(event.ShiftDown(), event.ControlDown(), event.AltDown());
        if (m_pencil_armed && event.GetKeyCode() == WXK_ESCAPE && !event.HasModifiers()) {
            if (m_host) {
                m_host->OnCancelPencilSelect();
            }
            return;
        }
        event.Skip();
    });
    UpdateReadouts();
    SetShipCentreMode(false);
    RestyleModeButtons();
    Fit();
    if (TouchLayout()) {
        KeepInsideWorkArea();
    } else {
        SetMinSize(GetSize());
    }
}

NavToolsPanel::~NavToolsPanel() {
    // Nenhum evento de um filho chega mais ao plugin.
    m_host = nullptr;
    m_repaint_timer.Stop();
    if (m_disconnect_keyboard) {
        m_disconnect_keyboard();
    }
    if (m_touch_log) {
        wxEvtHandler::RemoveFilter(m_touch_log.get());
    }
    // Os controles saem enquanto os membros do painel ainda existem.
    DestroyChildren();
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
    RequestTouchRepaint(150);
}

void NavToolsPanel::SetRadiusNm(double radius_nm) {
    if (!m_radius || !std::isfinite(radius_nm)) {
        return;
    }
    m_updating = true;
    m_radius->SetValue(std::clamp(radius_nm, 0.01, 9999.0));
    m_updating = false;
    UpdateReadouts();
    // Durante um arrasto chega a cada movimento: no máximo um redesenho a cada 150 ms.
    RequestTouchRepaint(150);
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
    RequestTouchRepaint(150);
}

void NavToolsPanel::UpdateReadouts() {
    if (m_bearing_readout && m_bearing) {
        m_bearing_readout->SetLabel(U8(navtools::FormatBearingPair(m_bearing->GetValue()).c_str()));
    }
    if (m_radius_readout && m_radius) {
        m_radius_readout->SetLabel(U8(navtools::FormatRadiusNm(m_radius->GetValue()).c_str()));
    }
    if (!TouchLayout()) {
        return;
    }
    // wxQt 3.1.0: o texto criado vazio guarda a largura de vazio e mostra só
    // o primeiro caractere ("0", "2"). O mínimo acompanha o texto novo.
    bool grew = false;
    for (wxStaticText* readout : {m_bearing_readout, m_radius_readout}) {
        if (!readout) {
            continue;
        }
        readout->InvalidateBestSize();
        const wxSize best = readout->GetBestSize();
        if (best != readout->GetMinSize()) {
            readout->SetMinSize(best);
            grew = true;
        }
    }
    if (grew && m_controls) {
        m_controls->Layout();
        if (m_controls_scroll) {
            m_controls_scroll->FitInside();
        }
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

// O botão não muda sozinho: cada clique que passou pelo filtro de toque
// troca o modo aqui e avisa o host, como a caixa de marcar fazia.
bool NavToolsPanel::FlipMode(ModeIconButton* button) {
    if (m_updating || !m_host || !button) {
        return false;
    }
    button->SetValue(!button->GetValue());
    NoteTouch(wxString::Format("mode \"%s\" %s", button->GetName(), button->GetValue() ? "on" : "off"));
    RequestTouchRepaint();
    return true;
}

void NavToolsPanel::OnKeepTogetherToggle(wxCommandEvent&) {
    if (FlipMode(m_together)) {
        m_host->OnKeepTogether(m_together->GetValue());
    }
}

void NavToolsPanel::OnSnapToggle(wxCommandEvent&) {
    if (FlipMode(m_snap)) {
        m_host->OnSnapEnabled(m_snap->GetValue());
    }
}

void NavToolsPanel::OnAdjustDragToggle(wxCommandEvent&) {
    if (FlipMode(m_adjust)) {
        m_host->OnAdjustOnDrag(m_adjust->GetValue());
    }
}

void NavToolsPanel::SetChartLock(bool checked) {
    m_updating = true;
    if (m_chart_lock) {
        m_chart_lock->SetValue(checked);
    }
    m_updating = false;
    // A trava que expira sozinha (10 min) troca o ícone; no Android, à força.
    RequestTouchRepaint(150);
}

void NavToolsPanel::SetShipCentreMode(bool centred) {
    m_updating = true;
    if (m_cent) {
        m_cent->SetValue(centred);
        const wxString tip = centred
                                 ? _("Centred (CENT). Fixes the line and the circle on own ship and follows the "
                                     "movement. Dragging to move the line, the circumference, or the center switches "
                                     "to Off centred.")
                                 : _("Off centred (OFF CENT). The line and the circle stay free on the chart and do "
                                     "not follow the ship.");
        m_cent->SetToolTip(tip);
    }
    m_updating = false;
    RequestTouchRepaint(150);
}

void NavToolsPanel::SetHeldModifiers(bool shift, bool ctrl, bool alt) {
    if (TouchLayout()) {
        return;
    }
    navtools::ModeModifiers held;
    held.shift = shift;
    held.ctrl = ctrl;
    held.alt = alt;
    if (held == m_held) {
        return;
    }
    m_held = held;
    for (ModeIconButton* button : {m_snap, m_chart_lock, m_adjust}) {
        if (button) {
            button->SetModifiers(held);
        }
    }
}

void NavToolsPanel::RestyleModeButtons() {
    for (ModeIconButton* button : m_mode_buttons) {
        button->Restyle();
    }
    EqualizeModeButtons(m_mode_buttons);
    if (m_controls) {
        m_controls->Layout();
    }
}

void NavToolsPanel::OnCentred(wxCommandEvent&) {
    if (m_updating || !m_host || !m_cent) {
        return;
    }
    const bool centred = !m_cent->GetValue();
    SetShipCentreMode(centred);
    NoteTouch(wxString::Format("mode \"CENT\" %s", centred ? "on" : "off"));
    m_host->OnShipCentreMode(centred);
}

void NavToolsPanel::OnChartLockToggle(wxCommandEvent&) {
    if (FlipMode(m_chart_lock)) {
        m_host->OnChartLock(m_chart_lock->GetValue());
    }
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

void NavToolsPanel::OnSaveMark(wxCommandEvent&) {
    if (m_host) {
        m_host->OnSavePencilMark();
    }
}

void NavToolsPanel::OnQuickErbl(wxCommandEvent&) {
    if (!m_host) {
        return;
    }
    m_updating = true;
    if (m_ruler) {
        m_ruler->SetValue(true);
    }
    if (m_compass) {
        m_compass->SetValue(true);
    }
    m_updating = false;
    m_host->OnQuickErbl();
    CallAfter([this] {
        if (m_radius) {
            m_radius->FocusSelectAll();
        }
    });
}

void NavToolsPanel::SetPencilArmed(bool armed) {
    m_pencil_armed = armed;
    if (!m_save_mark) {
        return;
    }
    m_save_mark->SetLabel(armed ? _("Cancel selection") : _("Save marking"));
    if (armed) {
        m_save_mark->SetToolTip(_(
            "Drag a rectangle, or click for a circle about 2 cm across. Click again or press Esc to cancel."));
        m_save_mark->SetBackgroundColour(wxColour(20, 92, 168));
        m_save_mark->SetForegroundColour(*wxWHITE);
    } else {
        m_save_mark->SetToolTip(_(
            "Arms a selection on the chart. Drag a rectangle, or click for a circle about 2 cm across. The part of "
            "the live ERBL inside the area is saved in pencil gray."));
        m_save_mark->SetBackgroundColour(wxNullColour);
        m_save_mark->SetForegroundColour(wxNullColour);
    }
    m_save_mark->InvalidateBestSize();
    if (GetSizer()) {
        Layout();
    }
    if (TouchLayout()) {
        // O botão mora dentro da rolagem: o Layout da janela não o alcança.
        if (m_controls) {
            m_controls->Layout();
        }
        NoteTouch(wxString::Format("panel set: Save marking %s", armed ? "armed" : "idle"));
        RequestTouchRepaint();
    }
}

void NavToolsPanel::OnToggleMarks(wxCommandEvent&) {
    m_marks_open = !m_marks_open;
    if (!TouchLayout()) {
        if (wxSizer* sizer = GetSizer()) {
            sizer->Show(m_marks_side, m_marks_open);
        }
        if (m_toggle_marks) {
            m_toggle_marks->SetLabel(m_marks_open ? _("Hide markings") : _("Show markings"));
        }
        Layout();
        Fit();
        return;
    }
    if (m_toggle_marks) {
        m_toggle_marks->SetLabel(m_marks_open ? _("Hide markings") : _("Show markings"));
    }
    ApplyTouchMarksLayout();
}

void NavToolsPanel::OnCenterHere(wxCommandEvent&) {
    if (!m_host || !m_center_here) {
        return;
    }
    SetCenterTouchArmed(!m_center_touch_armed);
    m_host->OnCenterErblTouch(m_center_touch_armed);
}

void NavToolsPanel::SetCenterTouchArmed(bool armed) {
    m_center_touch_armed = armed;
    if (!m_center_here) {
        return;
    }
    m_center_here->SetLabel(armed ? _("Tap the chart") : _("Center ERBL here"));
    if (TouchLayout()) {
        // Ao tocar na carta o plugin desarma o botão: sem redesenho a tela
        // continuava em "Tap the chart" e o toque seguinte armava de novo.
        if (m_controls) {
            m_controls->Layout();
        }
        NoteTouch(wxString::Format("panel set: Center ERBL here %s", armed ? "armed" : "idle"));
        RequestTouchRepaint();
    }
}

wxRect NavToolsWorkArea(const wxWindow* window) {
    int index = window ? wxDisplay::GetFromWindow(const_cast<wxWindow*>(window)) : wxNOT_FOUND;
    if (index == wxNOT_FOUND) {
        index = 0;
    }
    if (index < 0 || static_cast<unsigned int>(index) >= wxDisplay::GetCount()) {
        return wxRect(0, 0, 800, 600);
    }
    return wxDisplay(index).GetClientArea();
}

// Android e tablet: painel na largura toda, preso embaixo da carta, com no
// máximo metade da altura; o conteúdo rola. Rótulos longos quebram linha.
void NavToolsPanel::KeepInsideWorkArea() {
    if (!TouchLayout()) {
        return;
    }
    const double ui = m_host ? m_host->UiScale() : 1.0;
    EnlargeForTouch(this, navtools::TouchSizesFor(ui));
    wxRect area = NavToolsWorkArea(this);
    if (wxWindow* parent = GetParent()) {
        const wxRect canvas = parent->GetScreenRect();
        if (canvas.GetWidth() > 0 && canvas.GetHeight() > 0) {
            const wxRect inside = area.Intersect(canvas);
            if (inside.GetWidth() > 0 && inside.GetHeight() > 0) {
                area = inside;
            }
        }
    }
    ReserveLabelWidth(m_save_mark, m_pencil_armed ? _("Cancel selection") : _("Save marking"),
                      m_pencil_armed ? _("Save marking") : _("Cancel selection"));
    ReserveLabelWidth(m_toggle_marks, m_marks_open ? _("Hide markings") : _("Show markings"),
                      m_marks_open ? _("Show markings") : _("Hide markings"));
    ReserveLabelWidth(m_center_here, m_center_touch_armed ? _("Tap the chart") : _("Center ERBL here"),
                      m_center_touch_armed ? _("Center ERBL here") : _("Tap the chart"));
    // As marcações ficam na mesma rolagem, abaixo dos controles.
    const int controls_width = area.GetWidth() - 16;
    const int box_width = m_ruler ? m_ruler->GetBestSize().GetWidth() : 0;
    const int scrollbar = navtools::TouchSizesFor(ui).scroll_bar;
    m_touch_wrap = std::max(navtools::ScalePx(80, ui), controls_width - box_width - 6 - scrollbar);
    WrapTouchLabels(m_touch_wrap);
    if (m_controls) {
        m_controls->InvalidateBestSize();
    }

    int content = (m_controls ? m_controls->GetBestSize().GetHeight() : 0) + 16;
    if (m_marks_open && m_marks_side) {
        m_marks_side->InvalidateBestSize();
        content += m_marks_side->GetBestSize().GetHeight() + 8;
    }
    if (m_touch_bar) {
        m_touch_bar->InvalidateBestSize();
        content += m_touch_bar->GetBestSize().GetHeight() + 8;
    }
    const navtools::PxRect sheet = navtools::BottomSheetRect(
        navtools::PxRect{area.GetX(), area.GetY(), area.GetWidth(), area.GetHeight()}, content, 0.5,
        navtools::ScalePx(180, ui));
    if (sheet.width <= 0 || sheet.height <= 0) {
        return;
    }
    SetMinSize(wxDefaultSize);
    SetSize(sheet.x, sheet.y, sheet.width, sheet.height);
    if (m_controls_scroll) {
        if (wxSizer* inner = m_controls_scroll->GetSizer()) {
            inner->Layout();
        }
        m_controls_scroll->FitInside();
    }
    Layout();
    // Diagnóstico: só as primeiras colocações, para não encher o opencpn.log.
    static int placements_logged = 0;
    if (placements_logged >= 200) {
        return;
    }
    ++placements_logged;
    int display_w = 0;
    int display_h = 0;
    wxDisplaySize(&display_w, &display_h);
    const wxRect placed = GetScreenRect();
    wxLogMessage("navtools panel: scale %.2f display %dx%d area %d,%d %dx%d panel %d,%d %dx%d content %d", ui,
                 display_w, display_h, area.GetX(), area.GetY(), area.GetWidth(), area.GetHeight(), placed.GetX(),
                 placed.GetY(), placed.GetWidth(), placed.GetHeight(), content);
}

wxCheckBox* NavToolsPanel::AddCheck(wxWindow* parent, wxSizer* sizer, const wxString& label, int bottom_gap) {
    if (!TouchLayout()) {
        auto* box = new wxCheckBox(parent, wxID_ANY, label);
        sizer->Add(box, 0, wxBOTTOM, bottom_gap);
        return box;
    }
    // O wxQt não quebra o rótulo do wxCheckBox: no toque o texto vai num
    // wxStaticText que quebra linha, e tocar nele também marca a caixa.
    auto* row = new wxBoxSizer(wxHORIZONTAL);
    auto* box = new wxCheckBox(parent, wxID_ANY, wxEmptyString);
    box->SetName(label);
    auto* text = new wxStaticText(parent, wxID_ANY, label);
    row->Add(box, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
    row->Add(text, 1, wxALIGN_CENTER_VERTICAL);
    sizer->Add(row, 0, wxEXPAND | wxBOTTOM, bottom_gap);
    m_touch_labels.emplace_back(text, label);
    m_label_boxes.emplace_back(text, box);
    return box;
}

// Toque no texto de uma caixa de marcar: marca ou desmarca a caixa da
// mesma linha. O evento sintético passa pelo guarda de repetição do filtro.
bool NavToolsPanel::TapLabel(wxWindow* label) {
    for (const auto& entry : m_label_boxes) {
        if (entry.first != label) {
            continue;
        }
        wxCheckBox* box = entry.second;
        if (!box || !box->IsEnabled()) {
            return false;
        }
        TapBox(box, "label-tap");
        return true;
    }
    return false;
}

// Marca ou desmarca a caixa e manda o mesmo evento de um clique; o evento
// passa pelo guarda de repetição do filtro, que desfaz se for repetição.
void NavToolsPanel::TapBox(wxCheckBox* box, const char* why) {
    if (!box || !box->IsEnabled()) {
        return;
    }
    box->SetValue(!box->GetValue());
    if (auto* filter = static_cast<TouchPanelFilter*>(m_touch_log.get())) {
        filter->Note(wxString::Format("%s set \"%s\" %s", why, box->GetName(), box->GetValue() ? "checked" : "unchecked"));
        filter->AllowNext();
    }
    wxCommandEvent changed(wxEVT_CHECKBOX, box->GetId());
    changed.SetEventObject(box);
    changed.SetInt(box->GetValue() ? 1 : 0);
    box->GetEventHandler()->ProcessEvent(changed);
}

// Android: o painel não aparecia mudado (caixa marcada, rolagem) até ser
// escondido e mostrado de novo. Depois de cada mudança: redesenho pelo wx e
// pelo Qt e um movimento de 1 pixel e volta, que faz o Android recompor a
// janela como o esconder e mostrar, sem piscar.
void NavToolsPanel::NoteTouch(const wxString& text) {
    if (auto* filter = static_cast<TouchPanelFilter*>(m_touch_log.get())) {
        filter->Note(text);
    }
}

void NavToolsPanel::RequestTouchRepaint(int delay_ms) {
    if (!TouchLayout()) {
        return;
    }
    if (delay_ms > 0) {
        // Mudanças em sequência (arrasto na carta): um redesenho por intervalo.
        if (!m_repaint_timer.IsRunning()) {
            m_repaint_timer.StartOnce(delay_ms);
        }
        return;
    }
    if (m_repaint_pending) {
        return;
    }
    m_repaint_pending = true;
    CallAfter([this] {
        m_repaint_pending = false;
        if (!IsShown()) {
            return;
        }
        if (m_controls_scroll) {
            m_controls_scroll->Refresh();
        }
        Refresh();
        Update();
#if defined(__WXQT__)
        if (QWidget* widget = GetHandle()) {
            widget->update();
            widget->repaint();
        }
#endif
        const wxPoint at = GetPosition();
        // Para cima: o painel encosta embaixo na área útil.
        Move(at.x, at.y - 1);
        CallAfter([this, at] {
            if (IsShown()) {
                Move(at);
            }
        });
        int view_x = 0;
        int view_y = 0;
        if (m_controls_scroll) {
            m_controls_scroll->GetViewStart(&view_x, &view_y);
        }
        NoteTouch(wxString::Format("repaint at %d,%d scroll %d bearing %.1f radius %.2f", at.x, at.y, view_y,
                                   m_bearing ? m_bearing->GetValue() : 0.0, m_radius ? m_radius->GetValue() : 0.0));
    });
}

// ▲ ▼: rola quase uma tela do painel por toque.
void NavToolsPanel::ScrollPage(int direction) {
    if (!m_controls_scroll) {
        return;
    }
    int ux = 0;
    int uy = 0;
    m_controls_scroll->GetScrollPixelsPerUnit(&ux, &uy);
    const int unit = std::max(1, uy);
    const int page = std::max(1, m_controls_scroll->GetClientSize().GetHeight() * 4 / 5 / unit);
    int vx = 0;
    int vy = 0;
    m_controls_scroll->GetViewStart(&vx, &vy);
    m_controls_scroll->Scroll(-1, std::max(0, vy + direction * page));
    NoteTouch(wxString::Format("scroll page %s from %d", direction < 0 ? "up" : "down", vy));
    RequestTouchRepaint();
}

void NavToolsPanel::WrapTouchLabels(int width) {
    for (auto& entry : m_touch_labels) {
        entry.first->SetLabel(entry.second);
        if (width > 0) {
            entry.first->Wrap(width);
        }
    }
}

void NavToolsPanel::ApplyTouchMarksLayout() {
    if (!m_controls_scroll || !m_marks_side) {
        return;
    }
    // As marcações ficam na rolagem dos controles, abaixo deles.
    if (wxSizer* inner = m_controls_scroll->GetSizer()) {
        inner->Show(m_marks_side, m_marks_open);
        inner->Layout();
    }
    KeepInsideWorkArea();
    if (m_marks_open) {
        // Rola até o título "Saved markings".
        int ux = 0;
        int uy = 0;
        m_controls_scroll->GetScrollPixelsPerUnit(&ux, &uy);
        const wxPoint top = m_controls_scroll->CalcUnscrolledPosition(m_marks_side->GetPosition());
        m_controls_scroll->Scroll(-1, std::max(0, top.y / std::max(1, uy)));
    }
    NoteTouch(wxString::Format("markings %s", m_marks_open ? "shown" : "hidden"));
    RequestTouchRepaint();
}

const std::string* NavToolsPanel::PencilIdOf(wxWindow* window) const {
    if (!window) {
        return nullptr;
    }
    const int index = window->GetId() - 1000;
    if (index < 0 || static_cast<size_t>(index) >= m_row_ids.size()) {
        return nullptr;
    }
    return &m_row_ids[static_cast<size_t>(index)];
}

void NavToolsPanel::RebuildPencilList() {
    if (!m_marks_rows || !m_marks_list || !m_marks_empty) {
        return;
    }
    m_marks_rows->Clear(true);
    m_row_ids.clear();
    m_marks_empty->Show(m_pencil_entries.empty());
    if (m_delete_all) {
        m_delete_all->Enable(!m_pencil_entries.empty());
    }
    for (size_t i = 0; i < m_pencil_entries.size(); ++i) {
        const PencilListEntry& entry = m_pencil_entries[i];
        const int row_id = 1000 + static_cast<int>(m_row_ids.size());
        m_row_ids.push_back(entry.id);
        auto* row = new wxPanel(m_marks_list);
        auto* column = new wxBoxSizer(wxVERTICAL);
        auto* top = new wxBoxSizer(wxHORIZONTAL);
        auto* show = new wxCheckBox(row, row_id, wxEmptyString);
        show->SetValue(entry.visible);
        show->SetToolTip(_("Show or hide this marking."));
        auto* text = new wxStaticText(row, wxID_ANY, FromUtf8(entry.summary));
        // No toque o texto usa a largura do painel (em 220 px virava três linhas).
        // Menos 12 px: a lista fica 8 px mais para dentro e a caixa tem 4 px de folga.
        text->Wrap(TouchLayout() && m_touch_wrap > 12 ? m_touch_wrap - 12 : FromDIP(220));
        if (TouchLayout()) {
            const wxString number = wxString::Format("mark %d", static_cast<int>(i) + 1);
            show->SetName(number + " show");
        }
        top->Add(show, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
        top->Add(text, 1, wxEXPAND);
        column->Add(top, 0, wxEXPAND);
        auto* buttons = new wxBoxSizer(wxHORIZONTAL);
        auto* center = new wxButton(row, row_id, _("Center chart"));
        center->SetToolTip(_("Centers the chart on this saved marking."));
        auto* edit = new wxButton(row, row_id, _("Edit"));
        edit->SetToolTip(_("Name or note"));
        auto* erase = new wxButton(row, row_id, _("Delete"));
        erase->SetToolTip(_("Deletes this saved marking."));
        if (TouchLayout()) {
            const wxString number = wxString::Format("mark %d", static_cast<int>(i) + 1);
            center->SetName(number + " Center chart");
            edit->SetName(number + " Edit");
            erase->SetName(number + " Delete");
        }
        buttons->Add(center, 0, wxRIGHT, 4);
        buttons->Add(edit, 0, wxRIGHT, 4);
        buttons->Add(erase, 0);
        column->Add(buttons, 0, wxTOP, 2);
        row->SetSizer(column);
        show->Bind(wxEVT_CHECKBOX, &NavToolsPanel::OnPencilShow, this);
        center->Bind(wxEVT_BUTTON, &NavToolsPanel::OnPencilCenter, this);
        edit->Bind(wxEVT_BUTTON, &NavToolsPanel::OnPencilEdit, this);
        erase->Bind(wxEVT_BUTTON, &NavToolsPanel::OnPencilDelete, this);
        m_marks_rows->Add(row, 0, wxEXPAND | wxBOTTOM, 8);
    }
    if (TouchLayout()) {
        EnlargeForTouch(m_marks_list, navtools::TouchSizesFor(m_host ? m_host->UiScale() : 1.0));
    }
    if (m_marks_scroll) {
        m_marks_scroll->FitInside();
    }
    m_marks_list->Layout();
    if (m_marks_side) {
        m_marks_side->Layout();
    }
    if (TouchLayout()) {
        // A lista mudou depois do toque (salvar, apagar, renomear): sem
        // redesenho os botões da marcação apagada ficavam na tela.
        NoteTouch(wxString::Format("markings list: %d", static_cast<int>(m_pencil_entries.size())));
        if (m_marks_open) {
            KeepInsideWorkArea();
        }
        RequestTouchRepaint();
    }
}

void NavToolsPanel::ApplyPencilList(const std::vector<PencilListEntry>& entries) {
    m_pencil_entries = entries;
    const int generation = ++m_pencil_generation;
    CallAfter([this, generation] {
        if (generation != m_pencil_generation || m_allow_destroy) {
            return;
        }
        RebuildPencilList();
    });
}

void NavToolsPanel::SetPencilMarks(const std::vector<PencilListEntry>& entries) { ApplyPencilList(entries); }

void NavToolsPanel::OnPencilShow(wxCommandEvent& event) {
    if (m_updating || !m_host) {
        return;
    }
    const std::string* id = PencilIdOf(wxDynamicCast(event.GetEventObject(), wxWindow));
    if (!id) {
        return;
    }
    m_host->OnPencilVisible(*id, event.IsChecked());
}

void NavToolsPanel::OnPencilCenter(wxCommandEvent& event) {
    if (!m_host) {
        return;
    }
    const std::string* id = PencilIdOf(wxDynamicCast(event.GetEventObject(), wxWindow));
    if (id) {
        m_host->OnPencilCenterChart(*id);
    }
}

void NavToolsPanel::OnPencilEdit(wxCommandEvent& event) {
    if (!m_host) {
        return;
    }
    const std::string* id = PencilIdOf(wxDynamicCast(event.GetEventObject(), wxWindow));
    if (!id) {
        return;
    }
    std::string current;
    for (const PencilListEntry& entry : m_pencil_entries) {
        if (entry.id == *id) {
            current = entry.name;
            break;
        }
    }
    wxTextEntryDialog dialog(this, _("Name or note"), _("Saved markings"), FromUtf8(current));
    if (dialog.ShowModal() != wxID_OK) {
        return;
    }
    m_host->OnPencilRename(*id, Utf8Of(dialog.GetValue()));
}

void NavToolsPanel::OnPencilDelete(wxCommandEvent& event) {
    if (!m_host) {
        return;
    }
    const std::string* id = PencilIdOf(wxDynamicCast(event.GetEventObject(), wxWindow));
    if (id) {
        m_host->OnPencilDelete(*id);
    }
}

void NavToolsPanel::OnPencilDeleteAll(wxCommandEvent&) {
    if (m_host) {
        m_host->OnPencilDeleteAll();
    }
}

void NavToolsPanel::OnClose(wxCloseEvent& event) {
    NoteTouch("panel closed");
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
