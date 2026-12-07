#pragma once

#include <algorithm>
#include <cstdlib>

namespace navtools {

// Rolagem do painel com o dedo no Android. O wxQt 3.1.0 não rola um
// wxScrolledWindow pelo arrasto e o QScroller não pega o gesto nesse
// widget; o painel acompanha o dedo por esta conta, em pixels de tela.
//
// O wxQt repassa o mesmo toque a cada janela-mãe (painel, área de rolagem,
// moldura), com o mesmo instante: uma cópia do "down" não reinicia o gesto.
struct TouchScrollGesture {
    bool down = false;
    bool dragging = false;
    long stamp = 0;
    int start_y = 0;
    int start_offset = 0;
};

inline void TouchScrollDown(TouchScrollGesture& gesture, int screen_y, int offset, long stamp) {
    if (gesture.down && gesture.stamp == stamp) {
        return;
    }
    gesture = TouchScrollGesture{true, false, stamp, screen_y, std::max(0, offset)};
}

// Novo deslocamento da área (0 no topo) ou -1 se ainda não é arrasto: o dedo
// precisa andar mais que a folga para não virar rolagem num toque.
inline int TouchScrollMove(TouchScrollGesture& gesture, int screen_y, int slop_px, int max_offset) {
    if (!gesture.down) {
        return -1;
    }
    const int dy = screen_y - gesture.start_y;
    if (!gesture.dragging && std::abs(dy) <= std::max(0, slop_px)) {
        return -1;
    }
    gesture.dragging = true;
    return std::clamp(gesture.start_offset - dy, 0, std::max(0, max_offset));
}

enum class TouchRelease { None, Tap, Drag };

// Só o primeiro "up" do toque conta; as cópias seguintes devolvem None.
inline TouchRelease TouchScrollUp(TouchScrollGesture& gesture) {
    if (!gesture.down) {
        return TouchRelease::None;
    }
    const TouchRelease result = gesture.dragging ? TouchRelease::Drag : TouchRelease::Tap;
    gesture.down = false;
    gesture.dragging = false;
    return result;
}

}  // namespace navtools
