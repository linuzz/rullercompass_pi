# Ícones de modo

Ícones dos modos do painel **Ferramentas náuticas**: um ícone por opção, que
mostra o modo atual; um toque troca o modo. Ainda **não** estão ligados ao
painel nem entram no tarball (`CMakeLists.txt` copia só os SVG da barra, por
nome). A ligação ao painel fica para um ciclo seguinte.

| Opção | Ligado | Desligado |
|---|---|---|
| Snap na tangente/centro (ou Shift) | `snap_on.svg`: a linha encosta no círculo | `snap_off.svg`: a linha longe do círculo |
| Travar na carta (ou Ctrl) | `lock_on.svg`: cadeado fechado | `lock_off.svg`: cadeado aberto |
| Manter régua (EBL) e compasso (VRM) juntos | `together_on.svg`: a linha passa pelo centro do círculo | `together_off.svg`: círculo acima-esquerda, linha abaixo-direita, separados |
| Ajustar raio/ângulo ao arrastar (ou Alt) | `adjust_on.svg`: seta dupla sobre a circunferência, como o **RANGE** da circular | `adjust_off.svg`: a seta vira um raio fixo, sem pontas, dentro do círculo |
| Centro no navio: **CENT** / **OFF CENT** | `cent_on.svg` (CENT): mira e casco no mesmo centro | `cent_off.svg` (OFF CENT): mira acima-esquerda, casco abaixo-direita |

**CENT** / **OFF CENT** seguem o pictograma da IMO MSC.1/Circ.1609 (anexo,
p. 16) e a geometria de `src/core/nav_session.h` (`ModeIconLayoutFor`,
`ShipHullLocal`, `FourCrosshairTicks`): traços da mira cheios, casco como
contorno de 2,5 unidades, proa a nordeste. O painel abre em OFF CENT, então
`cent_off.svg` é o desenho inicial. Os botões CENT / OFF CENT do painel
continuam desenhados em código (1.0.8); estes SVG não os substituem.

## Regras

A referência é o ícone ERBL da barra (`data/toolbar.svg`), da IMO
MSC.1/Circ.1609. Esse ícone não muda.

- `viewBox="0 0 32 32"`, `width` e `height` 32.
- Primeiro elemento: a chapa `<rect x="-1" y="-1" width="34" height="34">`,
  opaca, como no ERBL (o OpenCPN compõe o ícone do plugin sobre um ladrilho
  claro; a chapa o esconde).
- O desenho são formas cheias (`fill`, com `fill-rule` se houver furo). Sem
  `stroke*`, `<text>`, `<style>`, `style=`, gradientes, filtros, máscaras,
  `clipPath`, `<use>` nem referência externa: é o que o nanosvg (wxWidgets
  3.2) e o Android desenham do mesmo jeito.
- Largura mínima de qualquer parte: 2,5 unidades (pouco mais de 1 px a 16 px). O desenho fica
  na área útil de 2 a 30; `_template.svg` mostra essa área e o centro.
- Cores: chapa `#282828`, desenho `#B4B4B4`. `#898989` e `#FFFFFF` ficam
  reservados aos estados toggled e rollover, como no ERBL.
- Ligado e desligado usam as mesmas partes e a mesma chapa. O desligado é o
  pictograma oposto, como **CENT** / **OFF CENT**: muda a forma, não só a cor,
  e sem barra diagonal (a barra é do **SLNC** da circular).
- Nome: `<opção>_on.svg` e `<opção>_off.svg`.
- O ícone mostra o modo gravado. Como `Shift`, `Ctrl` e `Alt` momentâneos e a
  desativação automática da trava (10 min) aparecem fica decidido ao ligar os
  ícones ao painel.

`tests/test_mode_icons.py` confere estas regras.
