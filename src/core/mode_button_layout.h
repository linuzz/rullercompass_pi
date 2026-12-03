#pragma once

// Posição do ícone e do texto dentro dos botões CENT e OFF CENT.
// A origem é o canto superior esquerdo do botão. No tamanho mínimo
// (ícone preferido + texto + margem dos dois lados) o bloco fica
// centralizado e a margem das quatro bordas é exatamente `margin`.

struct ModeButtonLayout {
    int icon_x = 0;
    int icon_y = 0;
    int icon_side = 0;
    int text_x = 0;
    int text_y = 0;
    int text_w = 0;
    int text_h = 0;
};

inline ModeButtonLayout LayoutModeButton(int button_w,
                                          int button_h,
                                          int text_w,
                                          int text_h,
                                          int margin,
                                          int gap,
                                          int icon_side) {
    if (button_w < 1) {
        button_w = 1;
    }
    if (button_h < 1) {
        button_h = 1;
    }
    if (text_w < 0) {
        text_w = 0;
    }
    if (text_h < 0) {
        text_h = 0;
    }
    if (margin < 0) {
        margin = 0;
    }
    if (gap < 0) {
        gap = 0;
    }
    if (icon_side < 1) {
        icon_side = 1;
    }

    const int inner_w = button_w - 2 * margin;
    const int inner_h = button_h - 2 * margin;
    int icon = icon_side;
    if (inner_w > 0 && icon > inner_w) {
        icon = inner_w;
    }
    if (inner_h > 0 && icon + gap + text_h > inner_h) {
        icon = inner_h - gap - text_h;
    }
    if (icon < 1) {
        icon = 1;
    }

    const int group_w = icon > text_w ? icon : text_w;
    const int group_h = icon + gap + text_h;
    int group_x = (button_w - group_w) / 2;
    int group_y = (button_h - group_h) / 2;
    if (group_x < 0) {
        group_x = 0;
    }
    if (group_y < 0) {
        group_y = 0;
    }

    ModeButtonLayout layout;
    layout.icon_side = icon;
    layout.icon_x = group_x + (group_w - icon) / 2;
    layout.icon_y = group_y;
    layout.text_w = text_w;
    layout.text_h = text_h;
    layout.text_x = group_x + (group_w - text_w) / 2;
    layout.text_y = group_y + icon + gap;
    return layout;
}
