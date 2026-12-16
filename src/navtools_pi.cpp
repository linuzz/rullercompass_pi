#include "navtools_pi.h"

#include "display_scale.h"
#include "erbl_icon.h"
#include "overlay_draw.h"
#include "panel_layout.h"

#include <wx/app.h>
#include <wx/cursor.h>
#include <wx/display.h>
#include <wx/eventfilter.h>
#include <wx/file.h>
#include <wx/fileconf.h>
#include <wx/filename.h>
#include <wx/geometry.h>
#include <wx/image.h>
#include <wx/log.h>
#include <wx/menu.h>
#include <wx/timer.h>
#include <wx/window.h>

#include "navtools_i18n.h"

#include <chrono>
#include <cmath>
#include <ctime>
#include <functional>
#include <limits>
#include <string>
#include <utility>

namespace {

constexpr char kErblPath[] =
#include "erbl_path.inc"
    ;

// A chapa cobre o viewBox inteiro. O OpenCPN compõe o SVG do plugin por cima
// do fundo do estilo (BuildPluginIcon); um pixel transparente vira esse fundo,
// que no MUI_flat é o quadrado cinza-claro. A chapa opaca tampa esse quadrado.
std::string ErblSvg(const char* background, const char* fill) {
    return std::string("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"32\" height=\"32\" viewBox=\"0 0 32 32\">"
                       "<rect x=\"-1\" y=\"-1\" width=\"34\" height=\"34\" fill=\"") +
           background + "\"/><path fill=\"" + fill + "\" d=\"" + kErblPath + "\"/></svg>";
}

struct ToolbarPalette {
    const char* infix;
    const char* plate;
    const char* glyph;
    const char* rollover;
    const char* toggled_plate;
    const char* toggled_glyph;
};

// O dia não passa por SetBitmapBrightness. Crepúsculo multiplica o valor HSV
// por 0,8 e a noite por 0,5, inclusive a chapa. A barra em si usa GREY3 de
// cada esquema (40, 20 e 10), que não é esse escurecimento. A chapa normal
// entra mais clara para sair, depois do escurecimento, na cor da barra.
// A chapa toggled é o #898989 dos ícones MUI selecionados; o OpenCPN escurece
// esses ícones do mesmo jeito, então ela não é pré-compensada.
ToolbarPalette PaletteFor(PI_ColorScheme scheme) {
    switch (scheme) {
        case PI_GLOBAL_COLOR_SCHEME_DUSK:
            return {"dusk_", "#191919", "#B4B4B4", "#FFFFFF", "#898989", "#FFFFFF"};
        case PI_GLOBAL_COLOR_SCHEME_NIGHT:
            return {"night_", "#141414", "#B4B4B4", "#FFFFFF", "#898989", "#FFFFFF"};
        case PI_GLOBAL_COLOR_SCHEME_RGB:
        case PI_GLOBAL_COLOR_SCHEME_DAY:
        case PI_N_COLOR_SCHEMES:
        default:
            return {"", "#282828", "#B4B4B4", "#FFFFFF", "#898989", "#FFFFFF"};
    }
}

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

navtools::Vec2 ProjectLatLon(PlugIn_ViewPort* viewport, navtools::LatLon point) {
    wxPoint2DDouble pixel;
    GetDoubleCanvasPixLL(viewport, &pixel, point.lat, point.lon);
    return {pixel.m_x, pixel.m_y};
}

navtools::LatLon UnprojectPixel(PlugIn_ViewPort* viewport, navtools::Vec2 pixel) {
    if (!std::isfinite(pixel.x) || !std::isfinite(pixel.y)) {
        return {};
    }
    double lat = 0;
    double lon = 0;
    // GetCanvasLLPix só aceita wxPoint. A inversa do pixel arredondado fica até
    // meio pixel fora do ponto que o snap calculou; MatchProjectedPixel devolve
    // a lat/lon que GetDoubleCanvasPixLL desenha de novo nesse pixel.
    GetCanvasLLPix(viewport, wxPoint(static_cast<int>(std::lround(pixel.x)), static_cast<int>(std::lround(pixel.y))), &lat,
                   &lon);
    return navtools::MatchProjectedPixel(pixel, {lat, lon}, [viewport](navtools::LatLon point) {
        return ProjectLatLon(viewport, point);
    });
}

// O OpenCPN grava o PNG do LoadSVG numa cache cujo nome é só o caminho do
// arquivo (SVGBitmapCache, com wxBitmapBundle). Até a 1.0.6 o estado normal ia
// para navtools_pi_toolbar.svg com o símbolo antigo; a 1.0.7 trocou o desenho
// e o estado não selecionado continuou a servir esse PNG. O nome leva a versão
// para a cache não reaproveitar o ícone velho. Fora do dia, o esquema entra no
// nome: reescrever o mesmo caminho não invalida essa cache.
wxString ToolbarSvgFile(const char* state) {
    return wxString::FromUTF8("navtools_") + wxString::FromUTF8(NAVTOOLS_VERSION) + "_" +
           wxString::FromUTF8(state) + ".svg";
}

wxString WriteToolbarSvg(const wxString& file_name, const char* background, const char* fill) {
    wxFileName file(wxFileName::GetTempDir(), file_name);
    wxFile output(file.GetFullPath(), wxFile::write);
    if (output.IsOpened()) {
        const std::string svg = ErblSvg(background, fill);
        output.Write(wxString::FromUTF8(svg.c_str(), svg.size()));
        output.Close();
    }
    return file.GetFullPath();
}

struct ToolbarSvgSet {
    wxString normal;
    wxString rollover;
    wxString toggled;
};

ToolbarSvgSet WriteToolbarIcons(PI_ColorScheme scheme) {
    const ToolbarPalette palette = PaletteFor(scheme);
    const std::string normal_state = std::string(palette.infix) + "normal";
    const std::string rollover_state = std::string(palette.infix) + "rollover";
    const std::string toggled_state = std::string(palette.infix) + "toggled";
    ToolbarSvgSet files;
    files.normal = WriteToolbarSvg(ToolbarSvgFile(normal_state.c_str()), palette.plate, palette.glyph);
    files.rollover =
        WriteToolbarSvg(ToolbarSvgFile(rollover_state.c_str()), palette.plate, palette.rollover);
    files.toggled = WriteToolbarSvg(ToolbarSvgFile(toggled_state.c_str()), palette.toggled_plate,
                                    palette.toggled_glyph);
    return files;
}

bool ToolbarIconsReady(const ToolbarSvgSet& files) {
    return !files.normal.empty() && wxFileName::FileExists(files.normal) &&
           wxFileName::FileExists(files.rollover) && wxFileName::FileExists(files.toggled);
}

wxBitmap MakeErblBitmap() {
    unsigned char coverage[navtools::kErblIconSize * navtools::kErblIconSize];
    navtools::RasterErblIcon(coverage);
    wxImage image(navtools::kErblIconSize, navtools::kErblIconSize);
    image.InitAlpha();
    unsigned char* rgb = image.GetData();
    unsigned char* alpha = image.GetAlpha();
    constexpr unsigned char kGray = 0xE0;
    for (int i = 0; i < navtools::kErblIconSize * navtools::kErblIconSize; ++i) {
        rgb[i * 3] = kGray;
        rgb[i * 3 + 1] = kGray;
        rgb[i * 3 + 2] = kGray;
        alpha[i] = coverage[i];
    }
    return wxBitmap(image);
}

#if defined(__WXMSW__)
#define NAVTOOLS_EXPORT __declspec(dllexport)
#else
#define NAVTOOLS_EXPORT __attribute__((visibility("default")))
#endif

// Android: dedo em vez de mouse. Alvos em milímetros e sem CaptureMouse: no
// wxQt 3.1.0 o grabMouse do Qt fica preso se o soltar do dedo não chega ao
// plugin, e aí nenhum toque alcança o painel. O Qt já entrega o arrasto ao
// widget que recebeu o toque, sem captura.
#if defined(__OCPN__ANDROID__)
constexpr bool kTouchInput = true;
#else
constexpr bool kTouchInput = false;
#endif

navtools::HitThresholds HitFor(double ui) { return kTouchInput ? navtools::TouchHit(ui) : navtools::ScaledHit(ui); }

double SnapPxFor(double ui) {
    return kTouchInput ? navtools::TouchPx(navtools::kTouchSnapMm, ui) : navtools::kSnapThresholdPx * ui;
}

double SlopPxFor(double ui) {
    return kTouchInput ? navtools::TouchPx(navtools::kTouchSlopMm, ui) : navtools::kAreaDragSlopPx * ui;
}

// OpenCPN Android: o glChartCanvas arrasta a carta pelo evento de gesto do
// wxQt do OpenCPN (wxEVT_QT_PANGESTURE = wxEVT_USER_FIRST) e dá zoom pelo
// de pinça (wxEVT_QT_PINCHGESTURE = wxEVT_USER_FIRST + 1), em
// wx/qt/private/wxQtGesture.h do OCPNAndroidCommon. Esses eventos não passam
// pelo MouseEventHook, e com o gesto ativo a carta para de mandar o toque ao
// plugin: a linha andava um instante e depois a carta inteira ia junto.
// Enquanto o plugin arrasta a régua, o compasso ou a seleção, o gesto é
// descartado; fora disso a carta arrasta e dá zoom como sempre.
class ChartGestureBlock : public wxEventFilter {
public:
    explicit ChartGestureBlock(std::function<bool()> dragging) : m_dragging(std::move(dragging)) {}

    int FilterEvent(wxEvent& event) override {
        const wxEventType type = event.GetEventType();
        if (type != wxEVT_USER_FIRST && type != wxEVT_USER_FIRST + 1) {
            return Event_Skip;
        }
        if (!m_dragging || !m_dragging()) {
            return Event_Skip;
        }
        // Contado aqui e registrado numa linha só, no fim do arrasto.
        ++m_blocked;
        return Event_Processed;
    }

    int TakeBlocked() { return std::exchange(m_blocked, 0); }

private:
    std::function<bool()> m_dragging;
    int m_blocked = 0;
};

const char* DragName(navtools::DragTarget target) {
    switch (target) {
    case navtools::DragTarget::Ruler:
        return "line";
    case navtools::DragTarget::CompassCenter:
        return "centre";
    case navtools::DragTarget::CompassRing:
        return "circle";
    default:
        return "none";
    }
}

// Android: começo e fim de cada arrasto no opencpn.log, para comparar com a
// gravação da tela. No máximo 400 linhas.
int g_drag_log_left = 400;

void CaptureForDrag(wxWindow* window) {
    if (!kTouchInput && window && !window->HasCapture()) {
        window->CaptureMouse();
    }
}

}  // namespace

struct ChartLockTimer : wxEvtHandler {
    std::function<void()> fire;
    wxTimer timer;

    ChartLockTimer() {
        timer.SetOwner(this);
        Bind(wxEVT_TIMER, [this](wxTimerEvent&) {
            if (fire) {
                fire();
            }
        });
    }

    ~ChartLockTimer() override { timer.Stop(); }

    void Arm(int milliseconds) { timer.Start(milliseconds, true); }

    void Halt() { timer.Stop(); }
};

extern "C" NAVTOOLS_EXPORT opencpn_plugin* create_pi(void* plugin_manager) {
    return new navtools_pi(plugin_manager);
}

extern "C" NAVTOOLS_EXPORT void destroy_pi(opencpn_plugin* plugin) { delete plugin; }

navtools_pi::navtools_pi(void* plugin_manager) : opencpn_plugin_118(plugin_manager) { EnsureLocaleCatalog(); }

navtools_pi::~navtools_pi() {
    m_shutting_down = true;
    StopChartLockTimer();
    if (m_gesture_block) {
        wxEvtHandler::RemoveFilter(m_gesture_block.get());
        m_gesture_block.reset();
    }
}

int navtools_pi::Init() {
    EnsureLocaleCatalog();
    LoadConfig();
    m_tool_id = InstallToolbarTool();
    // No wxQt do Android (wxWidgets 3.1.0), o wxMenuItem cria o QAction com
    // parent->GetHandle(): pai nulo derruba o OpenCPN ao ativar o plugin.
    // O pai vive enquanto o processo viver, para o QAction nunca perder o dono
    // nem ser apagado duas vezes; o OpenCPN só copia o texto e o id do item.
    static wxMenu* const s_menu_parent = new wxMenu();
    auto* item = new wxMenuItem(s_menu_parent, wxID_ANY, _("Center ERBL here"));
    m_center_dividers_id = AddCanvasContextMenuItem(item, this);
    if (m_center_dividers_id < 0) {
        delete item;
    }
    if (kTouchInput && !m_gesture_block) {
        m_gesture_block = std::make_unique<ChartGestureBlock>([this] {
            return m_drag != navtools::DragTarget::None || m_area.phase == navtools::AreaPhase::Down;
        });
        wxEvtHandler::AddFilter(m_gesture_block.get());
    }
    return WANTS_OVERLAY_CALLBACK | WANTS_OPENGL_OVERLAY_CALLBACK | WANTS_MOUSE_EVENTS | WANTS_KEYBOARD_EVENTS |
           WANTS_CONFIG | INSTALLS_TOOLBAR_TOOL | WANTS_LATE_INIT | WANTS_CURSOR_LATLON | INSTALLS_CONTEXTMENU_ITEMS |
           WANTS_NMEA_EVENTS;
}

bool navtools_pi::DeInit() {
    m_shutting_down = true;
    if (m_gesture_block) {
        wxEvtHandler::RemoveFilter(m_gesture_block.get());
        m_gesture_block.reset();
    }
    if (m_center_dividers_id >= 0) {
        RemoveCanvasContextMenuItem(m_center_dividers_id);
        m_center_dividers_id = -1;
    }
    StopChartLockTimer();
    CancelDrag(false);
    m_area = {};
    m_area_preview = false;
    ReleaseAreaCapture();
    ShowSelectCursor(false);
    SaveConfig();
    if (m_tool_id >= 0) {
        RemovePlugInTool(m_tool_id);
        m_tool_id = -1;
    }
    if (m_panel) {
        // delete na hora: Destroy() adia a exclusão para o tempo ocioso, e numa
        // atualização o OpenCPN já descarregou a biblioteca até lá.
        m_panel->AllowDestroy();
        m_panel->Hide();
        delete m_panel;
        m_panel = nullptr;
    }
    return true;
}

void navtools_pi::LateInit() {
    if (m_panel_open) {
        ShowPanel(true, false);
    }
}

int navtools_pi::GetAPIVersionMajor() { return 1; }
int navtools_pi::GetAPIVersionMinor() { return 18; }
int navtools_pi::GetPlugInVersionMajor() { return 1; }
int navtools_pi::GetPlugInVersionMinor() { return 0; }
int navtools_pi::GetPlugInVersionPatch() { return 20; }
int navtools_pi::GetPlugInVersionPost() { return 0; }
const char* navtools_pi::GetPlugInVersionPre() { return ""; }
const char* navtools_pi::GetPlugInVersionBuild() { return ""; }

wxBitmap* navtools_pi::GetPlugInBitmap() {
    static wxBitmap* bitmap = nullptr;
    if (!bitmap) {
        bitmap = new wxBitmap(MakeErblBitmap());
    }
    return bitmap;
}

wxString navtools_pi::GetCommonName() { return _("NavTools"); }

wxString navtools_pi::GetShortDescription() { return _("Parallel ruler (EBL) and nautical dividers (VRM)"); }

wxString navtools_pi::GetLongDescription() {
    wxString text = _(
        "Draws on the chart a parallel ruler (EBL) on the chosen true bearing and nautical dividers (VRM) with a geodesic "
        "radius in nautical miles.\n\n"
        "There is one ruler (EBL) and one pair of dividers (VRM) at a time. Both can be dragged and keep the anchor in "
        "latitude and longitude, so they follow pan and zoom. They can be kept together, with the ruler (EBL) passing "
        "through the center of the dividers (VRM); the line can snap to the tangent and the center, or the click can be "
        "locked to the chart. Dragging moves the line, the circumference, and the cross; Alt, or the adjust "
        "control in the panel, rotates the bearing and changes the radius. The ruler (EBL)'s direction is the bearing "
        "on the Mercator chart, stable under zoom. Numeric fields accept a point or a comma, typed or pasted, "
        "without selecting the text. The chart context menu has Center ERBL here, which places the ruler (EBL) and the "
        "dividers (VRM) at the right-click point even when they are not kept together, switches from CENT to OFF CENT, "
        "and opens the window there instead of at the center of the view. Opening the window from the toolbar shows the "
        "ruler (EBL) and the dividers (VRM) at the center of the visible chart. Closing the window, or releasing the "
        "toolbar button, hides both and gives the click back to the chart. CENT fixes both on own ship; OFF CENT leaves "
        "them free. Dragging to move releases CENT. The window always opens in OFF CENT. Saving the current "
        "ERBL asks for an area on the chart and keeps, in pencil gray, only the part that falls inside, fixed in "
        "latitude and longitude. The range and the bearing show when the pointer rests on the mark. New ERBL selects "
        "the range, then the true bearing. It hides when the window closes and comes back when the window opens.\n\n");
    wxString version = _(
        "Version %s. OpenCPN API 1.18. On Windows, the DLL is Win32 for official OpenCPN 5.12.");
    version.Replace("%s", wxString::FromUTF8(NAVTOOLS_VERSION));
    text += version;
    return text;
}

int navtools_pi::GetToolbarToolCount() { return 1; }

void navtools_pi::OnToolbarToolCallback(int) {
    const bool show = !DialogIsOpen();
    ShowPanel(show, show);
}

void navtools_pi::SetColorScheme(PI_ColorScheme scheme) {
    m_scheme = scheme;
    if (m_tool_id > 0) {
        const ToolbarSvgSet icons = WriteToolbarIcons(scheme);
        if (ToolbarIconsReady(icons)) {
            SetToolbarToolBitmapsSVG(m_tool_id, icons.normal, icons.rollover, icons.toggled);
        }
    }
    if (m_panel) {
        DimeWindow(m_panel);
        m_panel->RestyleModeButtons();
    }
    RefreshCanvases();
}

void navtools_pi::SetCurrentViewPort(PlugIn_ViewPort& viewport) { Remember(&viewport); }

void navtools_pi::SetCursorLatLon(double lat, double lon) { navtools::RememberCursorLatLon(m_chart_click, {lat, lon}); }

void navtools_pi::SetPositionFix(PlugIn_Position_Fix& pfix) { NoteOwnship(pfix.Lat, pfix.Lon); }

void navtools_pi::SetPositionFixEx(PlugIn_Position_Fix_Ex& pfix) { NoteOwnship(pfix.Lat, pfix.Lon); }

void navtools_pi::PrepareContextMenu(int) { navtools::FreezeChartClick(m_chart_click); }

void navtools_pi::OnContextMenuItemCallback(int id) {
    if (m_shutting_down || m_center_dividers_id < 0 || id != m_center_dividers_id) {
        return;
    }
    navtools::LatLon where;
    if (!navtools::ChartClickAnchor(m_chart_click, where)) {
        return;
    }
    CenterErblAt(where);
}

bool navtools_pi::RenderOverlay(wxDC& dc, PlugIn_ViewPort* viewport) {
    Remember(viewport);
    if (!viewport || !m_panel_open) {
        return false;
    }
    bool drew = false;
    const navtools::PencilDraw pencil = MakePencil(*viewport);
    if (!pencil.empty()) {
        navtools::DrawPencilDC(dc, pencil, SchemeFrom(m_scheme), LabelFont(), UiScale());
        drew = true;
    }
    if (m_ruler_enabled || m_compass_enabled) {
        navtools::DrawOverlayDC(dc, MakeModel(*viewport), SchemeFrom(m_scheme), LabelFont(), UiScale());
        drew = true;
    }
    if (m_area_preview) {
        navtools::DrawSelectionBoxDC(dc, m_area_rect, SchemeFrom(m_scheme), UiScale());
        drew = true;
    }
    return drew;
}

bool navtools_pi::RenderGLOverlay(wxGLContext*, PlugIn_ViewPort* viewport) {
    Remember(viewport);
    if (!viewport || !m_panel_open) {
        return false;
    }
    bool drew = false;
    const navtools::PencilDraw pencil = MakePencil(*viewport);
    if (!pencil.empty()) {
        navtools::DrawPencilGL(pencil, SchemeFrom(m_scheme), LabelFont(), viewport->pix_width, viewport->pix_height,
                               UiScale());
        drew = true;
    }
    if (m_ruler_enabled || m_compass_enabled) {
        navtools::DrawOverlayGL(MakeModel(*viewport), SchemeFrom(m_scheme), LabelFont(), viewport->pix_width,
                                viewport->pix_height, UiScale());
        drew = true;
    }
    if (m_area_preview) {
        navtools::DrawSelectionBoxGL(m_area_rect, SchemeFrom(m_scheme), viewport->pix_width, viewport->pix_height,
                                     UiScale());
        drew = true;
    }
    return drew;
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
    // Desktop: os botões Snap, Lock e Adjust mostram Shift, Ctrl e Alt presos.
    // Um soltar perdido fora da carta se corrige no próximo evento do mouse.
    TrackHeldModifiers(event.ShiftDown(), event.ControlDown(), event.AltDown());
    // O RightDown abre o menu da carta. A coordenada fica registrada mesmo com
    // o diálogo fechado, com Travar na carta ou com Ctrl, e o evento não é
    // consumido: o retorno continua false para o OpenCPN mostrar o popup.
    if (event.RightDown()) {
        CaptureChartRightClick(event);
    }
    if (HandleAreaPointer(event)) {
        return true;
    }
    if (event.Moving() && m_area.phase != navtools::AreaPhase::Down) {
        UpdatePencilHover(event);
    }
    PollChartLock();
    // No Android o painel arma este toque no lugar do botão direito. O menu
    // de contexto do desktop não passa por aqui: o flag só fica verdadeiro
    // quando o botão do painel, ausente no desktop, é pressionado.
    const navtools::TouchPlaceDecision touch =
        navtools::DecideTouchPlace(m_center_touch_armed, DialogIsOpen(), event.LeftDown());
    if (touch == navtools::TouchPlaceDecision::Place) {
        const PlugIn_ViewPort* viewport = ViewportForEvent(event);
        if (!viewport && m_vp_valid) {
            viewport = &m_viewport;
        }
        if (viewport) {
            double lat = 0;
            double lon = 0;
            GetCanvasLLPix(const_cast<PlugIn_ViewPort*>(viewport), wxPoint(event.GetX(), event.GetY()), &lat, &lon);
            m_center_touch_armed = false;
            if (m_panel) {
                m_panel->SetCenterTouchArmed(false);
            }
            CenterErblAt({lat, lon});
            return true;
        }
    }
    const navtools::PointerDecision closed = navtools::DecideDialogPointer(DialogIsOpen(), m_drag != navtools::DragTarget::None);
    if (closed.pass_to_chart) {
        if (closed.end_drag) {
            CancelDrag(true);
        }
        return false;
    }
    const navtools::PointerDecision gate = navtools::DecideChartPointer(
        m_drag != navtools::DragTarget::None, m_chart_lock, event.ControlDown(), LockNowSeconds());
    if (gate.pass_to_chart) {
        if (gate.end_drag) {
            CancelDrag(true);
        }
        return false;
    }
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
        const navtools::DragTarget hit = navtools::HitTestOverlay(model, mouse, HitFor(UiScale()));
        if (hit == navtools::DragTarget::None) {
            return false;
        }
        m_drag = hit;
        if (kTouchInput && g_drag_log_left > 0) {
            --g_drag_log_left;
            wxLogMessage("navtools drag: %s started at %d,%d", DragName(hit), event.GetX(), event.GetY());
        }
        m_grab_px = mouse;
        m_grab_ll = hit == navtools::DragTarget::Ruler ? m_ruler_anchor : m_compass_center;
        m_grab_anchor_px = ProjectLatLon(const_cast<PlugIn_ViewPort*>(viewport), m_grab_ll);
        m_grab_radius_nm = m_radius_nm;
        if (hit == navtools::DragTarget::CompassRing) {
            const navtools::LatLon pointer = UnprojectPixel(const_cast<PlugIn_ViewPort*>(viewport), mouse);
            m_grab_distance_nm = navtools::GeodesicDistanceNm(m_compass_center, pointer);
        } else {
            m_grab_distance_nm = 0;
        }
        CaptureForDrag(Canvas());
        return true;
    }

    if (m_drag != navtools::DragTarget::None && (event.Dragging() || event.LeftIsDown())) {
        auto tools = Snapshot();
        auto* view = const_cast<PlugIn_ViewPort*>(viewport);
        const navtools::DragMotion motion = navtools::DragMotionFor(m_drag, event.AltDown(), tools.adjust_on_drag);
        const navtools::ShipCentreMode released = navtools::ShipCentreAfterDrag(m_ship_centre, motion);
        if (released != m_ship_centre) {
            m_ship_centre = released;
            m_ownship_holding = false;
            if (m_panel) {
                m_panel->SetShipCentreMode(false);
            }
        }
        navtools::DragSample sample;
        sample.grab_radius_nm = m_grab_radius_nm;
        sample.grab_distance_nm = m_grab_distance_nm;
        sample.pointer_px = mouse;
        sample.rotation_rad = viewport->rotation;
        sample.anchor_px = ProjectLatLon(view, m_ruler_anchor);
        const navtools::Vec2 moved_px = navtools::MovedAnchorPixel(m_grab_anchor_px, m_grab_px, mouse);
        sample.moved_ll = UnprojectPixel(view, moved_px);
        if (motion == navtools::DragMotion::MoveRuler || motion == navtools::DragMotion::MoveCompass) {
            if (navtools::SnapGestureActive(tools, event.ShiftDown())) {
                const navtools::DragTarget snap_target = motion == navtools::DragMotion::MoveRuler
                                                             ? navtools::DragTarget::Ruler
                                                             : navtools::DragTarget::CompassCenter;
                sample.moved_ll = SnapDrag(snap_target, sample.moved_ll, *viewport);
            }
        } else if (motion == navtools::DragMotion::AdjustRadius) {
            const navtools::LatLon pointer = UnprojectPixel(view, mouse);
            sample.pointer_distance_nm = navtools::GeodesicDistanceNm(m_compass_center, pointer);
        }
        const navtools::DragFeedback feedback = navtools::ApplyDragMotion(tools, m_drag, event.AltDown(), sample);
        ApplySession(tools);
        if (m_panel && feedback == navtools::DragFeedback::Radius) {
            m_panel->SetRadiusNm(m_radius_nm);
        } else if (m_panel && feedback == navtools::DragFeedback::Bearing) {
            m_panel->SetBearingDeg(m_bearing_deg);
        }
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
    auto tools = Snapshot();
    navtools::CenterCoupledTool(tools, navtools::DragTarget::Ruler, {viewport->clat, viewport->clon});
    ApplySession(tools);
    ReassertOwnshipAnchors();
    if (m_panel) {
        m_panel->SetEnabledFlags(m_ruler_enabled, m_compass_enabled);
    }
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
    auto tools = Snapshot();
    navtools::SetCompassRadius(tools, radius_nm);
    ApplySession(tools);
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
    auto tools = Snapshot();
    navtools::CenterCoupledTool(tools, navtools::DragTarget::CompassCenter, {viewport->clat, viewport->clon});
    ApplySession(tools);
    ReassertOwnshipAnchors();
    if (m_panel) {
        m_panel->SetEnabledFlags(m_ruler_enabled, m_compass_enabled);
    }
    SaveConfig();
    RefreshCanvases();
}

void navtools_pi::OnKeepTogether(bool enabled) {
    auto tools = Snapshot();
    navtools::SetKeepTogether(tools, enabled);
    ApplySession(tools);
    SaveConfig();
    RefreshCanvases();
}

void navtools_pi::OnSnapEnabled(bool enabled) {
    m_snap_enabled = enabled;
    SaveConfig();
}

void navtools_pi::OnAdjustOnDrag(bool enabled) {
    m_adjust_on_drag = enabled;
    SaveConfig();
}

void navtools_pi::OnChartLock(bool checked) {
    if (m_shutting_down) {
        return;
    }
    if (checked) {
        m_chart_lock = navtools::ArmChartLock(LockNowSeconds());
        StartChartLockTimer();
    } else {
        m_chart_lock = navtools::DisarmChartLock();
        StopChartLockTimer();
    }
    if (m_drag != navtools::DragTarget::None &&
        navtools::ChartPointerBlocked(m_chart_lock, false, LockNowSeconds())) {
        CancelDrag(true);
    }
}

void navtools_pi::PollChartLock() {
    if (!m_chart_lock.checked || m_shutting_down) {
        return;
    }
    const navtools::ChartLockState next = navtools::AdvanceChartLock(m_chart_lock, LockNowSeconds());
    if (next.checked) {
        return;
    }
    m_chart_lock = next;
    StopChartLockTimer();
    if (m_panel) {
        m_panel->SetChartLock(false);
    }
}

void navtools_pi::OnChartLockExpired() {
    if (m_shutting_down) {
        return;
    }
    const double deadline = m_chart_lock.started_at + navtools::kChartLockSeconds;
    m_chart_lock = navtools::AdvanceChartLock(m_chart_lock, deadline);
    if (m_panel) {
        m_panel->SetChartLock(m_chart_lock.checked);
    }
}

void navtools_pi::StartChartLockTimer() {
    if (m_shutting_down) {
        return;
    }
    if (!m_lock_timer) {
        m_lock_timer = std::make_unique<ChartLockTimer>();
        m_lock_timer->fire = [this] { OnChartLockExpired(); };
    }
    const int milliseconds = static_cast<int>(navtools::kChartLockSeconds * 1000.0);
    m_lock_timer->Arm(milliseconds);
}

void navtools_pi::StopChartLockTimer() {
    if (!m_lock_timer) {
        return;
    }
    m_lock_timer->fire = nullptr;
    m_lock_timer->Halt();
    m_lock_timer.reset();
}

double navtools_pi::LockNowSeconds() const {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void navtools_pi::OnPanelClosed() {
    if (m_shutting_down || !m_panel) {
        return;
    }
    ShowPanel(false, false);
}

void navtools_pi::SyncPencilPanel() {
    if (!m_panel) {
        return;
    }
    std::vector<PencilListEntry> entries;
    entries.reserve(m_pencil_marks.size());
    for (const navtools::PencilMark& mark : m_pencil_marks) {
        PencilListEntry entry;
        entry.id = mark.id;
        entry.name = mark.name;
        entry.summary = navtools::PencilMarkSummary(mark);
        entry.visible = mark.visible;
        entries.push_back(std::move(entry));
    }
    m_panel->SetPencilMarks(entries);
}

const navtools::PencilMark* navtools_pi::FindPencil(const std::string& id) const {
    for (const navtools::PencilMark& mark : m_pencil_marks) {
        if (mark.id == id) {
            return &mark;
        }
    }
    return nullptr;
}

void navtools_pi::OnSavePencilMark() {
    if (m_shutting_down) {
        return;
    }
    const navtools::AreaUpdate update = navtools::AdvanceAreaGesture(m_area, navtools::AreaEvent::Toggle, {});
    m_area = update.gesture;
    m_area_preview = false;
    if (m_area.phase == navtools::AreaPhase::Idle) {
        ReleaseAreaCapture();
        ShowSelectCursor(false);
    } else {
        ShowSelectCursor(true);
    }
    if (m_panel) {
        m_panel->SetPencilArmed(m_area.phase != navtools::AreaPhase::Idle);
    }
    RefreshCanvases();
}

void navtools_pi::OnCancelPencilSelect() {
    if (m_shutting_down) {
        return;
    }
    CancelAreaSelect();
}

void navtools_pi::OnQuickErbl() {
    if (m_shutting_down) {
        return;
    }
    if (!m_ruler_enabled) {
        m_ruler_enabled = true;
    }
    if (!m_compass_enabled) {
        m_compass_enabled = true;
    }
    EnsureAnchors();
    if (m_panel) {
        m_panel->SetEnabledFlags(m_ruler_enabled, m_compass_enabled);
    }
    SaveConfig();
    RefreshCanvases();
}

void navtools_pi::OnPencilVisible(const std::string& id, bool visible) {
    if (m_shutting_down) {
        return;
    }
    auto tools = Snapshot();
    if (!navtools::SetPencilVisible(tools, id, visible)) {
        return;
    }
    ApplySession(tools);
    SyncPencilPanel();
    SaveConfig();
    RefreshCanvases();
}

void navtools_pi::OnPencilCenterChart(const std::string& id) {
    const navtools::PencilMark* mark = FindPencil(id);
    if (!mark || m_shutting_down) {
        return;
    }
    const navtools::LatLon focus = navtools::PencilFocus(*mark);
    const PlugIn_ViewPort* viewport = ViewportForInput();
    const double scale = viewport && viewport->view_scale_ppm > 0.0 ? viewport->view_scale_ppm : 0.0;
    wxWindow* canvas = Canvas();
    if (canvas) {
        CanvasJumpToPosition(canvas, focus.lat, focus.lon, scale);
    } else {
        JumpToPosition(focus.lat, focus.lon, scale);
    }
    RefreshCanvases();
}

void navtools_pi::OnPencilRename(const std::string& id, const std::string& name) {
    if (m_shutting_down) {
        return;
    }
    auto tools = Snapshot();
    if (!navtools::RenamePencilMark(tools, id, name)) {
        return;
    }
    ApplySession(tools);
    SyncPencilPanel();
    SaveConfig();
}

void navtools_pi::OnPencilDelete(const std::string& id) {
    if (m_shutting_down) {
        return;
    }
    auto tools = Snapshot();
    if (!navtools::DeletePencilMark(tools, id)) {
        return;
    }
    ApplySession(tools);
    SyncPencilPanel();
    SaveConfig();
    RefreshCanvases();
}

void navtools_pi::OnCenterErblTouch(bool armed) { m_center_touch_armed = armed; }

void navtools_pi::OnPencilDeleteAll() {
    if (m_shutting_down) {
        return;
    }
    auto tools = Snapshot();
    navtools::DeleteAllPencilMarks(tools);
    ApplySession(tools);
    SyncPencilPanel();
    SaveConfig();
    RefreshCanvases();
}

void navtools_pi::LoadConfig() {
    wxFileConfig* config = GetOCPNConfigObject();
    if (!config) {
        return;
    }
    config->SetPath("/PlugIns/navtools_pi");
    navtools::ConfigValues values;
    for (const char* key : navtools::kPluginConfigKeys) {
        wxString text;
        if (config->Read(wxString::FromUTF8(key), &text)) {
            values[key] = text.ToStdString();
        }
    }
    navtools::ToolSession tools = navtools::ImportPluginSettings(values);
    if (tools.keep_together) {
        navtools::AlignCoupled(tools);
    }
    if (!tools.panel_open) {
        navtools::HideToolsForClosedDialog(tools);
    }
    ApplySession(tools);
}

void navtools_pi::SaveConfig() {
    wxFileConfig* config = GetOCPNConfigObject();
    if (!config) {
        return;
    }
    config->SetPath("/PlugIns/navtools_pi");
    const navtools::ConfigValues values = navtools::ExportPluginSettings(Snapshot());
    for (const char* key : navtools::kPluginConfigKeys) {
        const auto found = values.find(key);
        if (found == values.end()) {
            continue;
        }
        config->Write(wxString::FromUTF8(key), wxString::FromUTF8(found->second.c_str()));
    }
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
    state.keep_together = m_keep_together;
    state.snap_enabled = m_snap_enabled;
    state.adjust_on_drag = m_adjust_on_drag;
    m_panel = new NavToolsPanel(Canvas(), this, state);
    SyncPencilPanel();
    DimeWindow(m_panel);
    if (m_panel_x >= 0 && m_panel_y >= 0) {
        m_panel->SetPosition(wxPoint(m_panel_x, m_panel_y));
    } else if (wxWindow* canvas = Canvas()) {
        m_panel->SetPosition(canvas->ClientToScreen(wxPoint(28, 28)));
    }
    m_panel->KeepInsideWorkArea();
}

// center_on_chart fica true só na abertura pelo botão da barra, que põe as
// duas ferramentas no centro do viewport. false é o restauro da sessão e o
// menu Center ERBL here: o clique já está nas âncoras e não pode ser trocado
// pelo centro da vista.
void navtools_pi::ShowPanel(bool show, bool center_on_chart) {
    EnsurePanel();
    if (!m_panel) {
        return;
    }
    ResetShipCentreMode();
    if (!show) {
        m_center_touch_armed = false;
        m_panel->SetCenterTouchArmed(false);
        CancelAreaSelect();
        m_hover_on = false;
        m_hover_text.clear();
        const wxPoint position = m_panel->GetPosition();
        m_panel_x = position.x;
        m_panel_y = position.y;
        if (m_drag != navtools::DragTarget::None) {
            CancelDrag(false);
        }
        auto tools = Snapshot();
        tools.panel_x = m_panel_x;
        tools.panel_y = m_panel_y;
        navtools::HideToolsForClosedDialog(tools);
        ApplySession(tools);
        m_center_on_next_view = false;
        m_panel->SetEnabledFlags(false, false);
        m_panel->Show(false);
    } else if (center_on_chart) {
        const PlugIn_ViewPort* viewport = ViewportForInput();
        if (!viewport && m_vp_valid) {
            viewport = &m_viewport;
        }
        navtools::LatLon center;
        center.lat = std::numeric_limits<double>::quiet_NaN();
        center.lon = center.lat;
        if (viewport) {
            center.lat = viewport->clat;
            center.lon = viewport->clon;
        }
        auto tools = Snapshot();
        m_center_on_next_view = !navtools::ShowToolsCentered(tools, center);
        ApplySession(tools);
        m_panel->SetEnabledFlags(m_ruler_enabled, m_compass_enabled);
        m_panel->Show(true);
        m_panel->Raise();
        m_panel->KeepInsideWorkArea();
    } else {
        m_center_on_next_view = false;
        m_panel_open = true;
        m_panel->SetEnabledFlags(m_ruler_enabled, m_compass_enabled);
        m_panel->Show(true);
        m_panel->Raise();
        m_panel->KeepInsideWorkArea();
    }
    if (m_tool_id >= 0) {
        SetToolbarItemState(m_tool_id, show);
    }
    m_panel->RestyleModeButtons();
    SaveConfig();
    RefreshCanvases();
}

bool navtools_pi::DialogIsOpen() const { return m_panel && m_panel->IsShown(); }

void navtools_pi::ResetShipCentreMode() {
    m_ship_centre = navtools::ShipCentreMode::OffCentred;
    m_ownship_holding = false;
    if (m_panel) {
        m_panel->SetShipCentreMode(false);
    }
}

void navtools_pi::NoteOwnship(double lat, double lon) {
    const navtools::OwnshipFix fix = navtools::MakeOwnshipFix(lat, lon);
    if (!fix.valid) {
        return;
    }
    m_ownship_fix = fix;
    if (m_ship_centre != navtools::ShipCentreMode::Centred || m_shutting_down) {
        return;
    }
    ApplyOwnship(!m_ownship_holding);
}

void navtools_pi::ApplyOwnship(bool engage) {
    if (!m_ownship_fix.valid || m_ship_centre != navtools::ShipCentreMode::Centred) {
        return;
    }
    auto tools = Snapshot();
    const bool moved = engage ? navtools::EngageShipCentre(tools, m_ownship_fix)
                              : navtools::PlaceAnchorsOnOwnship(tools, m_ownship_fix);
    if (!moved) {
        return;
    }
    if (engage) {
        m_ownship_holding = true;
    }
    ApplySession(tools);
    if (m_panel) {
        m_panel->SetEnabledFlags(m_ruler_enabled, m_compass_enabled);
    }
    RefreshCanvases();
}

void navtools_pi::ReassertOwnshipAnchors() {
    if (m_ship_centre != navtools::ShipCentreMode::Centred || !m_ownship_fix.valid) {
        return;
    }
    auto tools = Snapshot();
    if (!navtools::PlaceAnchorsOnOwnship(tools, m_ownship_fix)) {
        return;
    }
    ApplySession(tools);
}

void navtools_pi::OnShipCentreMode(bool centred) {
    if (m_shutting_down) {
        return;
    }
    m_ship_centre = centred ? navtools::ShipCentreMode::Centred : navtools::ShipCentreMode::OffCentred;
    m_ownship_holding = false;
    if (!centred) {
        return;
    }
    m_center_on_next_view = false;
    if (!m_ownship_fix.valid) {
        return;
    }
    ApplyOwnship(true);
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
    if (m_center_on_next_view && m_panel_open && m_ship_centre == navtools::ShipCentreMode::OffCentred) {
        auto tools = Snapshot();
        if (navtools::ShowToolsCentered(tools, {viewport->clat, viewport->clon})) {
            m_center_on_next_view = false;
            ApplySession(tools);
            if (m_panel) {
                m_panel->SetEnabledFlags(true, true);
            }
            SaveConfig();
            RefreshCanvases();
        }
    }
    EnsureAnchors();
}

void navtools_pi::EnsureAnchors() {
    if (!m_vp_valid) {
        return;
    }
    auto tools = Snapshot();
    navtools::PlaceIfNeeded(tools, {m_viewport.clat, m_viewport.clon});
    ApplySession(tools);
}

navtools::ToolSession navtools_pi::Snapshot() const {
    navtools::ToolSession tools;
    tools.ruler_enabled = m_ruler_enabled;
    tools.ruler_placed = m_ruler_placed;
    tools.ruler_anchor = m_ruler_anchor;
    tools.ruler_bearing_deg = m_bearing_deg;
    tools.compass_enabled = m_compass_enabled;
    tools.compass_placed = m_compass_placed;
    tools.compass_center = m_compass_center;
    tools.compass_radius_nm = m_radius_nm;
    tools.keep_together = m_keep_together;
    tools.snap_enabled = m_snap_enabled;
    tools.adjust_on_drag = m_adjust_on_drag;
    tools.panel_x = m_panel_x;
    tools.panel_y = m_panel_y;
    tools.panel_open = m_panel_open;
    tools.pencil_marks = m_pencil_marks;
    tools.pencil_seq = m_pencil_seq;
    return tools;
}

void navtools_pi::ApplySession(const navtools::ToolSession& tools) {
    m_ruler_enabled = tools.ruler_enabled;
    m_ruler_placed = tools.ruler_placed;
    m_ruler_anchor = tools.ruler_anchor;
    m_bearing_deg = tools.ruler_bearing_deg;
    m_compass_enabled = tools.compass_enabled;
    m_compass_placed = tools.compass_placed;
    m_compass_center = tools.compass_center;
    m_radius_nm = tools.compass_radius_nm;
    m_keep_together = tools.keep_together;
    m_snap_enabled = tools.snap_enabled;
    m_adjust_on_drag = tools.adjust_on_drag;
    m_panel_x = tools.panel_x;
    m_panel_y = tools.panel_y;
    m_panel_open = tools.panel_open;
    m_pencil_marks = tools.pencil_marks;
    m_pencil_seq = tools.pencil_seq;
}

void navtools_pi::CaptureChartRightClick(const wxMouseEvent& event) {
    navtools::BeginChartRightClick(m_chart_click);
    const PlugIn_ViewPort* viewport = ViewportForEvent(event);
    if (!viewport) {
        return;
    }
    double lat = 0;
    double lon = 0;
    GetCanvasLLPix(const_cast<PlugIn_ViewPort*>(viewport), wxPoint(event.GetX(), event.GetY()), &lat, &lon);
    navtools::RememberChartRightClick(m_chart_click, {lat, lon});
}

void navtools_pi::CenterErblAt(navtools::LatLon where) {
    auto tools = Snapshot();
    if (!navtools::CenterErblHere(tools, where)) {
        return;
    }
    ApplySession(tools);
    // Não recentrar no viewport nem devolver as âncoras ao navio. O modo sai
    // de CENT antes de a janela abrir, para um fix que chegue no meio do Show
    // não puxar as âncoras.
    m_center_on_next_view = false;
    m_ship_centre = navtools::ShipCentreAfterErblCenter(m_ship_centre);
    m_ownship_holding = false;
    ShowPanel(true, false);
}

const PlugIn_ViewPort* navtools_pi::ViewportForEvent(const wxMouseEvent& event) const {
    if (wxWindow* source = wxDynamicCast(event.GetEventObject(), wxWindow)) {
        const auto found = m_viewports.find(source);
        if (found != m_viewports.end()) {
            return &found->second;
        }
    }
    if (const PlugIn_ViewPort* focused = ViewportForInput()) {
        return focused;
    }
    return m_vp_valid ? &m_viewport : nullptr;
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
    frame.ui_scale = UiScale();

    PlugIn_ViewPort copy = viewport;
    // GetDoubleCanvasPixLL projeta a âncora da régua sem arredondar para wxPoint.
    // A direção da reta não usa essa diferença de pixels.
    return navtools::BuildOverlay(state, frame, [&copy](navtools::LatLon point) { return ProjectLatLon(&copy, point); });
}

void navtools_pi::ReleaseAreaCapture() {
    if (!m_area_captured) {
        return;
    }
    m_area_captured = false;
    wxWindow* canvas = Canvas();
    if (canvas && canvas->HasCapture()) {
        canvas->ReleaseMouse();
    }
}

void navtools_pi::ShowSelectCursor(bool on) {
    static wxCursor cross(wxCURSOR_CROSS);
    if (on) {
        SetCursor_PlugIn(&cross);
        m_select_cursor = true;
        return;
    }
    if (m_select_cursor) {
        SetCursor_PlugIn(nullptr);
        m_select_cursor = false;
    }
}

void navtools_pi::CancelAreaSelect() {
    const bool was_armed = m_area.phase != navtools::AreaPhase::Idle || m_area_preview;
    m_area = {};
    m_area_preview = false;
    ReleaseAreaCapture();
    ShowSelectCursor(false);
    if (m_panel) {
        m_panel->SetPencilArmed(false);
    }
    if (was_armed) {
        RefreshCanvases();
    }
}

double navtools_pi::ClickRadiusPx() const {
    double ppi = 0.0;
    double scale = 1.0;
    wxWindow* window = Canvas();
    if (!window) {
        window = m_panel;
    }
    if (window) {
        scale = window->GetContentScaleFactor();
        // O wxQt do OpenCPN Android não tem wxDisplay::GetPPI nem wxGetDisplayPPI.
        // Sem PPI, PencilClickRadiusPx usa 96 DPI vezes a escala do conteúdo.
#if wxCHECK_VERSION(3, 1, 2) && !defined(__OCPN__ANDROID__)
        const int index = wxDisplay::GetFromWindow(window);
        if (index != wxNOT_FOUND) {
            const wxSize size = wxDisplay(index).GetPPI();
            ppi = size.GetHeight() > 0 ? static_cast<double>(size.GetHeight()) : static_cast<double>(size.GetWidth());
        }
#endif
    }
#if wxCHECK_VERSION(3, 1, 2) && !defined(__OCPN__ANDROID__)
    if (!(ppi > 1.0)) {
        const wxSize size = wxGetDisplayPPI();
        ppi = size.GetHeight() > 0 ? static_cast<double>(size.GetHeight()) : static_cast<double>(size.GetWidth());
    }
#endif
#if defined(__OCPN__ANDROID__)
    // Sem PPI no wxQt: a densidade vem da escala da tela (96 dpi vezes a escala).
    ppi = 96.0 * UiScale();
    scale = 1.0;
#endif
    return navtools::PencilClickRadiusPx(ppi, scale);
}

// Desktop: 1, para nada mudar. Android: tamanho físico do desktop a 96 dpi,
// pela largura em pixels e em milímetros que o OpenCPN mede da tela.
double navtools_pi::UiScale() const {
#if defined(__OCPN__ANDROID__)
    int width_px = 0;
    int height_px = 0;
    wxDisplaySize(&width_px, &height_px);
    return navtools::TouchScaleFromDisplayDims(width_px, height_px, PlugInGetDisplaySizeMM());
#else
    return 1.0;
#endif
}

void navtools_pi::CommitAreaSelection(bool circle, navtools::Vec2 point, navtools::RectD rect) {
    const PlugIn_ViewPort* viewport = ViewportForInput();
    if (!viewport && m_vp_valid) {
        viewport = &m_viewport;
    }
    if (!viewport) {
        RefreshCanvases();
        return;
    }
    auto* view = const_cast<PlugIn_ViewPort*>(viewport);
    navtools::PencilArea area;
    if (circle) {
        const double nm = navtools::PixelSpanToNm(ClickRadiusPx(), viewport->view_scale_ppm);
        area = navtools::MakeGeoCircle(UnprojectPixel(view, point), nm);
    } else {
        auto at = [&](double x, double y) { return UnprojectPixel(view, {x, y}); };
        area = navtools::MakeGeoQuad(at(rect.xmin, rect.ymin), at(rect.xmax, rect.ymin), at(rect.xmax, rect.ymax),
                                     at(rect.xmin, rect.ymax));
    }
    auto tools = Snapshot();
    if (!navtools::SavePencilMark(tools, area, static_cast<double>(std::time(nullptr)))) {
        RefreshCanvases();
        return;
    }
    ApplySession(tools);
    SyncPencilPanel();
    SaveConfig();
    RefreshCanvases();
}

void navtools_pi::UpdatePencilHover(const wxMouseEvent& event) {
    if (!m_panel_open) {
        if (m_hover_on) {
            m_hover_on = false;
            m_hover_text.clear();
            RefreshCanvases();
        }
        return;
    }
    const PlugIn_ViewPort* viewport = ViewportForEvent(event);
    if (!viewport && m_vp_valid) {
        viewport = &m_viewport;
    }
    if (!viewport) {
        return;
    }
    const navtools::Vec2 mouse{static_cast<double>(event.GetX()), static_cast<double>(event.GetY())};
    navtools::ViewFrame frame;
    frame.bounds = {0, 0, static_cast<double>(viewport->pix_width), static_cast<double>(viewport->pix_height)};
    frame.view_scale_ppm = viewport->view_scale_ppm;
    frame.rotation_rad = viewport->rotation;
    frame.ui_scale = UiScale();
    PlugIn_ViewPort copy = *viewport;
    const navtools::PencilHit hit = navtools::HitTestPencilMarks(
        m_pencil_marks, mouse, frame, [&copy](navtools::LatLon point) { return ProjectLatLon(&copy, point); },
        navtools::kPencilHoverPx * UiScale());
    const bool moved = std::hypot(mouse.x - m_hover_px.x, mouse.y - m_hover_px.y) > 1.0;
    if (hit.hit == m_hover_on && hit.text == m_hover_text && hit.id == m_hover_id && !(hit.hit && moved)) {
        return;
    }
    m_hover_on = hit.hit;
    m_hover_text = hit.hit ? hit.text : std::string();
    m_hover_id = hit.id;
    m_hover_px = mouse;
    RefreshCanvases();
}

bool navtools_pi::HandleAreaPointer(wxMouseEvent& event) {
    if (m_area.phase == navtools::AreaPhase::Idle) {
        return false;
    }
    ShowSelectCursor(true);
    const navtools::Vec2 mouse{static_cast<double>(event.GetX()), static_cast<double>(event.GetY())};
    if (event.GetWheelRotation() != 0) {
        if (m_area.phase == navtools::AreaPhase::Down) {
            m_area.phase = navtools::AreaPhase::Armed;
            m_area.moved = false;
            m_area_preview = false;
            ReleaseAreaCapture();
            RefreshCanvases();
        }
        return false;
    }
    if (event.LeftDown() || event.LeftDClick()) {
        const navtools::AreaUpdate update =
            navtools::AdvanceAreaGesture(m_area, navtools::AreaEvent::PointerDown, mouse,
                                         SlopPxFor(UiScale()));
        m_area = update.gesture;
        m_area_preview = false;
        wxWindow* canvas = Canvas();
        if (!kTouchInput && canvas && !canvas->HasCapture()) {
            canvas->CaptureMouse();
            m_area_captured = true;
        }
        return true;
    }
    if (m_area.phase == navtools::AreaPhase::Down && (event.Dragging() || event.LeftIsDown())) {
        const navtools::AreaUpdate update =
            navtools::AdvanceAreaGesture(m_area, navtools::AreaEvent::PointerMove, mouse,
                                         SlopPxFor(UiScale()));
        m_area = update.gesture;
        m_area_preview = update.preview;
        if (update.preview) {
            m_area_rect = update.preview_rect;
        }
        RefreshCanvases();
        return true;
    }
    if (event.LeftUp() && m_area.phase == navtools::AreaPhase::Down) {
        const navtools::AreaUpdate update = navtools::AdvanceAreaGesture(m_area, navtools::AreaEvent::PointerUp, mouse,
                                                                                 SlopPxFor(UiScale()));
        m_area = update.gesture;
        m_area_preview = false;
        ReleaseAreaCapture();
        ShowSelectCursor(false);
        if (m_panel) {
            m_panel->SetPencilArmed(false);
        }
        if (update.commit_circle || update.commit_quad) {
            CommitAreaSelection(update.commit_circle, update.commit_point, update.commit_rect);
        } else {
            RefreshCanvases();
        }
        return true;
    }
    return false;
}

bool navtools_pi::KeyboardEventHook(wxKeyEvent& event) {
    // Antes da seleção de área: as teclas sempre chegam aos botões de modo, e o
    // retorno continua false, a carta recebe a tecla como antes.
    if (!m_shutting_down) {
        const bool down = event.GetEventType() != wxEVT_KEY_UP;
        const int key = event.GetKeyCode();
        const bool shift = key == WXK_SHIFT ? down : event.ShiftDown();
        const bool ctrl = key == WXK_CONTROL ? down : event.ControlDown();
        const bool alt = key == WXK_ALT ? down : event.AltDown();
        TrackHeldModifiers(shift, ctrl, alt);
    }
    if (m_shutting_down || m_area.phase == navtools::AreaPhase::Idle) {
        return false;
    }
    if (event.GetKeyCode() != WXK_ESCAPE || event.HasModifiers()) {
        return false;
    }
    CancelAreaSelect();
    return true;
}

navtools::PencilDraw navtools_pi::MakePencil(const PlugIn_ViewPort& viewport) const {
    navtools::ViewFrame frame;
    frame.bounds = {0, 0, static_cast<double>(viewport.pix_width), static_cast<double>(viewport.pix_height)};
    frame.view_scale_ppm = viewport.view_scale_ppm;
    frame.rotation_rad = viewport.rotation;
    frame.ui_scale = UiScale();
    PlugIn_ViewPort copy = viewport;
    navtools::PencilDraw draw = navtools::ProjectPencilMarks(m_pencil_marks, frame, [&copy](navtools::LatLon point) {
        return ProjectLatLon(&copy, point);
    });
    if (m_hover_on && !m_hover_text.empty()) {
        draw.labels.push_back(navtools::HoverLabelFor(m_hover_px, m_hover_text, frame));
    }
    return draw;
}

navtools::LatLon navtools_pi::SnapDrag(navtools::DragTarget target,
                                         navtools::LatLon proposed,
                                         const PlugIn_ViewPort& viewport) const {
    auto project = [&viewport](navtools::LatLon point) {
        return ProjectLatLon(const_cast<PlugIn_ViewPort*>(&viewport), point);
    };
    auto unproject = [&viewport](navtools::Vec2 pixel) {
        return UnprojectPixel(const_cast<PlugIn_ViewPort*>(&viewport), pixel);
    };
    if (target == navtools::DragTarget::Ruler) {
        return navtools::SnapRulerToCompass(proposed, m_bearing_deg, m_compass_center, m_radius_nm, project, unproject,
                                            viewport.rotation, SnapPxFor(UiScale()));
    }
    if (target == navtools::DragTarget::CompassCenter) {
        return navtools::SnapCompassToRuler(proposed, m_radius_nm, m_ruler_anchor, m_bearing_deg, project, unproject,
                                            viewport.rotation, SnapPxFor(UiScale()));
    }
    return proposed;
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
    const navtools::DragTarget ended = m_drag;
    m_drag = navtools::DragTarget::None;
    if (kTouchInput && g_drag_log_left > 0) {
        --g_drag_log_left;
        const int blocked = m_gesture_block ? static_cast<ChartGestureBlock*>(m_gesture_block.get())->TakeBlocked() : 0;
        wxLogMessage("navtools drag: %s ended, bearing %.1f radius %.2f, chart pan blocked %d", DragName(ended),
                     m_bearing_deg, m_radius_nm, blocked);
    }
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

void navtools_pi::EnsureLocaleCatalog() {
    if (m_locale_ready) {
        return;
    }
    m_locale_ready = AddLocaleCatalog(wxString::FromUTF8(kNavtoolsCatalog));
}

int navtools_pi::InstallToolbarTool() {
    const ToolbarSvgSet icons = WriteToolbarIcons(m_scheme);
    const wxString tip = _("Nautical tools");
    const wxString help = _("Opens the parallel ruler (EBL) and the nautical dividers (VRM)");
    int tool_id = -1;
    if (ToolbarIconsReady(icons)) {
        tool_id = InsertPlugInToolSVG(tip, icons.normal, icons.rollover, icons.toggled, wxITEM_CHECK, tip, help,
                                      nullptr, -1, 0, this);
    }
    if (tool_id <= 0) {
        wxBitmap* bitmap = GetPlugInBitmap();
        tool_id = InsertPlugInTool(tip, bitmap, bitmap, wxITEM_CHECK, tip, help, nullptr, -1, 0, this);
    }
    return tool_id;
}

void navtools_pi::TrackHeldModifiers(bool shift, bool ctrl, bool alt) {
    if (kTouchInput || !m_panel) {
        return;
    }
    m_panel->SetHeldModifiers(shift, ctrl, alt);
}

// Os ícones de modo vêm do tarball: <dados do plugin>/data/icons/<name>.svg.
wxBitmap navtools_pi::ModeIconBitmap(const char* name, int side) {
    if (!name || side < 1) {
        return wxBitmap();
    }
    const wxString root = GetPluginDataDir("navtools_pi");
    if (root.empty()) {
        return wxBitmap();
    }
    wxFileName path(root, wxString::FromUTF8(name) + ".svg");
    path.AppendDir("data");
    path.AppendDir("icons");
    if (!path.FileExists()) {
        static int missing_logged = 0;
        if (missing_logged < 10) {
            ++missing_logged;
            wxLogMessage("navtools: mode icon missing: %s", path.GetFullPath());
        }
        return wxBitmap();
    }
    const wxBitmap bitmap = GetBitmapFromSVGFile(path.GetFullPath(), static_cast<unsigned int>(side),
                                                 static_cast<unsigned int>(side));
    return bitmap.IsOk() ? bitmap : wxBitmap();
}
