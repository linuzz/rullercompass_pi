# Mapa das funcionalidades pedidas pelo Linus

Este mapa lista, uma linha por item, o que continua em vigor em [`FEATURES_LOG.md`](FEATURES_LOG.md).

- Antes de qualquer alteração neste repositório, leia este mapa por inteiro e a [Regra](FEATURES_LOG.md#regra) do log. Ela vale para todo item listado aqui.
- Leia em `FEATURES_LOG.md` a entrada completa de cada item que a alteração toca.
- Quando um item entra, muda ou sai, atualize no mesmo pull request este mapa, o índice "O que continua em vigor" e a entrada de `FEATURES_LOG.md`.

Formato: item · onde fica (só quando há um arquivo ou símbolo do plugin) · entrada no log.

## Em vigor

- Plugin `navtools_pi`: régua paralela e compasso náutico sobre a carta · `src/navtools_pi.cpp` · [1.0.0](FEATURES_LOG.md#v100-plugin)
- Build Win32 para o OpenCPN 5.12 oficial, metadata do Plugin Manager, português legível · [1.0.1](FEATURES_LOG.md#v101-win32)
- Rótulos na orientação certa, no OpenGL e no DC · `RenderOverlay`, `RenderGLOverlay` · [1.0.2](FEATURES_LOG.md#v102-rotulos)
- Release contínua `latest` e tags `v*`, publicadas só pela `main` e pelas tags · `.github/workflows/build-windows.yml` · [1.0.0, release](FEATURES_LOG.md#v100-release), [catálogo](FEATURES_LOG.md#catalogo)
- Catálogo de plugins compartilhado (`linuzz/opencpn-plugin-catalog`) em URL fixa, com a `main` e os PRs abertos nos quatro alvos; este repositório avisa o catálogo e apaga as `pr-<N>` de PRs fechados · `.github/workflows/build-windows.yml` (`notify-catalog`, `pr-cleanup`) · [catálogo compartilhado](FEATURES_LOG.md#catalogo-compartilhado), [catálogo](FEATURES_LOG.md#catalogo)
- Limpeza dos assets antigos da `latest` antes de publicar · [PR #5](FEATURES_LOG.md#pr5-latest)
- Botão de modo para acoplar régua e compasso · [1.0.3, acoplar](FEATURES_LOG.md#v103-acoplar), [1.0.19, botões de modo](FEATURES_LOG.md#v1019-modos)
- Snap com `Shift` ou botão de modo, na tangente ou no centro · [1.0.3, snap](FEATURES_LOG.md#v103-snap), [1.0.19, botões de modo](FEATURES_LOG.md#v1019-modos)
- Trava na carta com `Ctrl` ou botão de modo, contagem oculta de 10 minutos · [1.0.3, trava](FEATURES_LOG.md#v103-trava), [1.0.19, botões de modo](FEATURES_LOG.md#v1019-modos)
- Menu de contexto **Center ERBL here** / **Centralizar ERBL aqui** · `RightDown` · [1.0.11, menu](FEATURES_LOG.md#v111-menu)
- Direção da régua pela projeção Mercator exata · `src/core/nav_geometry.cpp` · [1.0.5, direção](FEATURES_LOG.md#v105-direcao)
- Arraste padrão move o conjunto; raio ou ângulo com `Alt` ou botão de modo · [1.0.5, arraste](FEATURES_LOG.md#v105-arraste), [1.0.19, botões de modo](FEATURES_LOG.md#v1019-modos)
- `.` e `,` como o mesmo separador decimal ao digitar e colar · [1.0.5, decimais](FEATURES_LOG.md#v105-decimais), [1.0.6](FEATURES_LOG.md#v106-virgula)
- Diálogo **Ferramentas náuticas** sem texto de rodapé · [1.0.7, diálogo](FEATURES_LOG.md#v107-dialogo)
- Fechar o diálogo ou soltar o botão esconde linha e círculo e devolve o clique à carta · [1.0.7, diálogo](FEATURES_LOG.md#v107-dialogo)
- Abrir pelo botão da barra mostra linha e círculo no centro da carta visível · [1.0.7, diálogo](FEATURES_LOG.md#v107-dialogo)
- Botão da barra com o símbolo **ERBL** e suas cores · `src/core/erbl_icon.h` · [1.0.10, ícone](FEATURES_LOG.md#v110-erbl)
- **CENT** e **OFF CENT** num botão que alterna; o diálogo abre em **OFF CENT** · `SetPositionFix` · [1.0.7, CENT](FEATURES_LOG.md#v107-cent), [1.0.19, botões de modo](FEATURES_LOG.md#v1019-modos)
- Botões de modo com ícone de `data/icons/`, cantos arredondados e legenda de até 10 caracteres; `Shift`, `Ctrl` e `Alt` presos aparecem no ícone · `ModeIconButton`, `src/core/mode_buttons.h` · [1.0.19, botões de modo](FEATURES_LOG.md#v1019-modos)
- Interface no idioma do OpenCPN; siglas, unidades e nome **NavTools** fixos · `po/pt_BR.po` · [1.0.9, idiomas](FEATURES_LOG.md#v109-i18n)
- Textos da régua com **(EBL)** e do compasso com **(VRM)** · [1.0.11, siglas](FEATURES_LOG.md#v111-siglas)
- Números exibidos com ponto decimal · [1.0.9, números](FEATURES_LOG.md#v109-numeros)
- Gravar a marcação do ERBL por seleção de área · [seleção de área](FEATURES_LOG.md#lapis-area)
- Entrada rápida: **New ERBL** / **Nova ERBL** · `src/navtools_panel.cpp` · [entrada rápida](FEATURES_LOG.md#erbl-rapida)
- Tarballs Linux do Plugin Manager: Ubuntu 24.04 e Flatpak, com os 10 ícones de modo · `cmake/check_linux_tarball.py` · [Linux, fase 1](FEATURES_LOG.md#linux-fase1), [1.0.19, botões de modo](FEATURES_LOG.md#v1019-modos)
- Suporte ao Android: OpenGL ES 2, painel por toque, tarball `android-arm64` · `src/overlay_draw.cpp` · [Android, fase 2](FEATURES_LOG.md#android-fase2)
- Apresentação no Android: painel embaixo, rolagem, tamanhos físicos do desktop · [Android, apresentação](FEATURES_LOG.md#android-apresentacao)
- Este log, este mapa e as instruções que os protegem · `AGENTS.md`, `.cursor/rules/features-log.mdc` · [este log](FEATURES_LOG.md#este-log)
- Leitura pelo mapa: este mapa e a Regra por inteiro, a entrada do log para o que a alteração toca · `FEATURES_MAP.md` · [leitura pelo mapa](FEATURES_LOG.md#este-log-mapa)
