#pragma once

// O que cada botão de modo do painel mostra: o ícone de data/icons/ e a
// legenda. O ícone segue o modo gravado; com Shift, Ctrl ou Alt presos, o
// botão do modo daquela tecla mostra o modo em vigor (ligado) até soltar.
// O valor gravado não muda. O Android não tem teclas modificadoras, então
// ali o botão mostra sempre o modo gravado.

namespace navtools {

enum class PanelMode { Snap, Lock, Together, Adjust, Cent };

enum class ModeSubtitle {
    Snap,
    Free,
    Locked,
    Unlocked,
    Together,
    Separate,
    Adjust,
    Move,
    Cent,
    OffCent,
};

struct ModeModifiers {
    bool shift = false;
    bool ctrl = false;
    bool alt = false;
};

inline bool operator==(const ModeModifiers& a, const ModeModifiers& b) {
    return a.shift == b.shift && a.ctrl == b.ctrl && a.alt == b.alt;
}

inline bool operator!=(const ModeModifiers& a, const ModeModifiers& b) {
    return !(a == b);
}

struct ModeFace {
    const char* icon = "";  // nome do arquivo em data/icons/, sem .svg
    ModeSubtitle subtitle = ModeSubtitle::Free;
    bool on = false;        // modo em vigor (gravado ou pela tecla)
};

// A tecla que força cada modo; Together e CENT não têm tecla.
inline bool ModifierForces(PanelMode mode, const ModeModifiers& modifiers) {
    switch (mode) {
        case PanelMode::Snap:
            return modifiers.shift;
        case PanelMode::Lock:
            return modifiers.ctrl;
        case PanelMode::Adjust:
            return modifiers.alt;
        case PanelMode::Together:
        case PanelMode::Cent:
            break;
    }
    return false;
}

inline ModeFace ModeButtonFace(PanelMode mode, bool stored, const ModeModifiers& modifiers) {
    const bool on = stored || ModifierForces(mode, modifiers);
    ModeFace face;
    face.on = on;
    switch (mode) {
        case PanelMode::Snap:
            face.icon = on ? "snap_on" : "snap_off";
            face.subtitle = on ? ModeSubtitle::Snap : ModeSubtitle::Free;
            break;
        case PanelMode::Lock:
            face.icon = on ? "lock_on" : "lock_off";
            face.subtitle = on ? ModeSubtitle::Locked : ModeSubtitle::Unlocked;
            break;
        case PanelMode::Together:
            face.icon = on ? "together_on" : "together_off";
            face.subtitle = on ? ModeSubtitle::Together : ModeSubtitle::Separate;
            break;
        case PanelMode::Adjust:
            face.icon = on ? "adjust_on" : "adjust_off";
            face.subtitle = on ? ModeSubtitle::Adjust : ModeSubtitle::Move;
            break;
        case PanelMode::Cent:
            face.icon = on ? "cent_on" : "cent_off";
            face.subtitle = on ? ModeSubtitle::Cent : ModeSubtitle::OffCent;
            break;
    }
    return face;
}

// Só Snap, Lock e Adjust mudam com as teclas; o painel redesenha esses três.
inline bool FaceDependsOnModifiers(PanelMode mode) {
    return mode == PanelMode::Snap || mode == PanelMode::Lock || mode == PanelMode::Adjust;
}

}  // namespace navtools
