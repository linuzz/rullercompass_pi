#pragma once

namespace navtools {

// O gerenciador das marcações abre ao lado no desktop. Numa tela estreita
// (celular), se a coluna dos controles mais a seção não couber na largura
// útil, a seção empilha abaixo em vez de sair da tela.
enum class MarksPanePlacement { Beside, Below };

inline MarksPanePlacement ChooseMarksPanePlacement(int available_width, int body_width, int side_width, int gap) {
    if (available_width <= 0 || body_width < 0 || side_width < 0 || gap < 0) {
        return MarksPanePlacement::Beside;
    }
    const long need = static_cast<long>(body_width) + static_cast<long>(side_width) + static_cast<long>(gap);
    if (need > static_cast<long>(available_width)) {
        return MarksPanePlacement::Below;
    }
    return MarksPanePlacement::Beside;
}

// Toque que substitui o botão direito: com o modo armado e o diálogo aberto,
// o LeftDown coloca o ERBL naquele ponto. Sem o modo, o evento segue o
// caminho do desktop (arraste, trava, menu).
enum class TouchPlaceDecision { Pass, Place };

inline TouchPlaceDecision DecideTouchPlace(bool armed, bool dialog_open, bool left_down) {
    if (armed && dialog_open && left_down) {
        return TouchPlaceDecision::Place;
    }
    return TouchPlaceDecision::Pass;
}

}  // namespace navtools
