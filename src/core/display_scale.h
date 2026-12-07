#pragma once

#include <algorithm>
#include <cmath>

namespace navtools {

// Tamanhos em pixel do plugin foram pensados para o desktop a 96 dpi.
// No Android o OpenCPN desenha em pixels físicos (o SM-S938B tem ~17,7 px/mm)
// e o FromDIP do wxQt 3.1.0 não escala nada. A escala leva um tamanho do
// desktop ao mesmo tamanho físico na tela do aparelho. No desktop vale 1.
constexpr double kDesktopPxPerMm = 96.0 / 25.4;
constexpr double kMinTouchScale = 1.0;
constexpr double kMaxTouchScale = 6.0;

inline double TouchScaleFromDisplay(int width_px, double width_mm) {
    if (width_px <= 0 || !std::isfinite(width_mm) || width_mm <= 0.0) {
        return 1.0;
    }
    const double scale = (static_cast<double>(width_px) / width_mm) / kDesktopPxPerMm;
    if (!std::isfinite(scale)) {
        return 1.0;
    }
    return std::clamp(scale, kMinTouchScale, kMaxTouchScale);
}

// O OpenCPN Android informa a largura física (PlugInGetDisplaySizeMM) da
// orientação em que mediu; não está confirmado se ela acompanha a rotação.
// Usa a largura atual; se a densidade sair do que telas reais têm
// (3 a 30 px/mm), tenta o lado menor, que é a largura em retrato.
constexpr double kMinPlausiblePxPerMm = 3.0;
constexpr double kMaxPlausiblePxPerMm = 30.0;

inline double TouchScaleFromDisplayDims(int width_px, int height_px, double width_mm) {
    if (width_px <= 0 || !std::isfinite(width_mm) || width_mm <= 0.0) {
        return 1.0;
    }
    const double current = static_cast<double>(width_px) / width_mm;
    if (current >= kMinPlausiblePxPerMm && current <= kMaxPlausiblePxPerMm) {
        return TouchScaleFromDisplay(width_px, width_mm);
    }
    const int shorter = height_px > 0 ? std::min(width_px, height_px) : width_px;
    const double portrait = static_cast<double>(shorter) / width_mm;
    if (portrait >= kMinPlausiblePxPerMm && portrait <= kMaxPlausiblePxPerMm) {
        return TouchScaleFromDisplay(shorter, width_mm);
    }
    return TouchScaleFromDisplay(width_px, width_mm);
}

// Arredonda e nunca zera um tamanho que não era zero.
inline int ScalePx(int px, double scale) {
    if (px == 0) {
        return 0;
    }
    const double s = std::isfinite(scale) && scale > 0.0 ? scale : 1.0;
    const int scaled = static_cast<int>(std::lround(static_cast<double>(px) * s));
    if (scaled == 0) {
        return px > 0 ? 1 : -1;
    }
    return scaled;
}

inline float ScalePxF(float px, double scale) {
    const double s = std::isfinite(scale) && scale > 0.0 ? scale : 1.0;
    return static_cast<float>(static_cast<double>(px) * s);
}

// Retângulo simples em pixels de tela, Y para baixo.
struct PxRect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    int Right() const { return x + width; }
    int Bottom() const { return y + height; }
};

// Painel do Android: largura toda da área útil, preso embaixo, com no
// máximo a fração pedida da altura (o resto da carta continua visível) e
// pelo menos a altura mínima, se couber. Em paisagem e no tablet vale a
// mesma regra; o conteúdo rola dentro do painel.
inline PxRect BottomSheetRect(const PxRect& work_area, int content_height, double max_fraction, int min_height) {
    PxRect out;
    if (work_area.width <= 0 || work_area.height <= 0) {
        return out;
    }
    const double fraction = std::isfinite(max_fraction) ? std::clamp(max_fraction, 0.1, 1.0) : 0.5;
    const int cap = std::max(1, static_cast<int>(std::lround(work_area.height * fraction)));
    const int floor_h = std::clamp(min_height, 1, work_area.height);
    int height = std::max(content_height, 1);
    height = std::min(height, cap);
    height = std::max(height, std::min(floor_h, cap));
    out.x = work_area.x;
    out.width = work_area.width;
    out.height = height;
    out.y = work_area.Bottom() - height;
    return out;
}

}  // namespace navtools
