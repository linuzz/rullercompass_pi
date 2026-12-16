# Log de funcionalidades pedidas pelo Linus

## Regra

Nenhuma funcionalidade listada neste log pode ser modificada ou removida, a menos que o usuário (Linus) peça expressamente para modificá-la ou retirá-la.

Toda nova funcionalidade expressamente pedida por ele deve ser adicionada a este log no mesmo pull request. O mesmo vale quando ele pede expressamente para alterar ou retirar uma funcionalidade já listada: o log é atualizado nesse mesmo pull request. A entrada antiga permanece no histórico, marcada como substituída, e passa a valer o pedido novo.

Pedido expresso é o que o Linus escreveu: uma funcionalidade, uma mudança de comportamento ou uma remoção. Aceitar um pull request, deixar um agente decidir um detalhe, ou corrigir um defeito de compilação não autoriza mudar o que está descrito aqui.

Quando duas entradas tratam do mesmo ponto, vale a mais recente em que o Linus pediu expressamente a mudança. O histórico anterior não autoriza reverter essa mudança.

Corrigir um defeito que impede uma funcionalidade listada de funcionar como este log descreve não é modificação da funcionalidade. Mudar o comportamento descrito é modificação e exige pedido expresso.

## Como ler

Cada seção abaixo é um pedido expresso do Linus, conferido no `git log` e nos pull requests das versões 1.0.0 a 1.0.7 (PRs #1 a #8, #10 e #11) e nos pedidos da 1.0.8, da 1.0.9, da 1.0.10, da 1.0.11, das marcações gravadas do ERBL, do empacotamento Linux do Plugin Manager, do suporte Android, do catálogo de plugins próprio e da 1.0.19. O estado de cada item é **em vigor** ou **substituído**.

O índice lista só o que continua em vigor. O texto completo de cada pedido está na seção correspondente.

O mapa [`FEATURES_MAP.md`](FEATURES_MAP.md) é a lista lida primeiro: uma linha por item em vigor, com link para a seção correspondente aqui. O índice abaixo continua e é atualizado junto com o mapa. Ver [leitura pelo mapa](#este-log-mapa).

## O que continua em vigor

- Plugin OpenCPN `navtools_pi`: uma régua paralela e um compasso náutico sobre a carta. Ver [1.0.0](#v100-plugin).
- Build Windows Win32 para o OpenCPN 5.12 oficial, com o metadata que o Plugin Manager instala e o português da lista de plugins legível. Ver [1.0.1](#v101-win32). Substitui o alvo Windows x64 da publicação inicial.
- Rótulos desenhados na carta na orientação certa, no OpenGL e no DC. Ver [1.0.2](#v102-rotulos).
- Publicação da release contínua `latest` e das tags `v*`, com os binários Windows, os tarballs Ubuntu e Flatpak e, desde o suporte Android, o tarball `android-arm64`. Ver [1.0.0, release](#v100-release), [Linux, fase 1](#linux-fase1) e [Android, fase 2](#android-fase2). Só a `main` e as tags `v*` publicam; um disparo manual em outro branch não troca a `latest`. Ver [catálogo de plugins](#catalogo).
- Catálogo de plugins compartilhado numa URL fixa (`https://github.com/linuzz/opencpn-plugin-catalog/releases/download/catalog/ocpn-plugins.xml`), com o build da `main` e os builds dos PRs abertos, nos quatro alvos, para instalar e atualizar pelo Plugin Manager sem importar arquivo, inclusive no Android. Cada build tem nome de tarball único. Ver [catálogo compartilhado](#catalogo-compartilhado), que substitui o catálogo próprio do [PR #24](#catalogo).
- Limpeza dos assets antigos da release `latest` antes de publicar arquivos novos. O que fica é o build atual: a DLL Win32, o tarball Windows, os tarballs Linux e o tarball Android. Ver [PR #5](#pr5-latest), [Linux, fase 1](#linux-fase1) e [Android, fase 2](#android-fase2).
- Botão de modo para acoplar régua e compasso, de modo que se movam juntos. Ver [1.0.3, acoplar](#v103-acoplar). A checkbox virou botão com ícone na [1.0.19](#v1019-modos).
- Snap com `Shift` ou o botão de modo **Snap**: a linha gruda na tangente ou no centro do círculo, e o círculo gruda pelas tangentes ou pelo centro na linha, no que estiver mais próximo. Ver [1.0.3, snap](#v103-snap).
- Trava na carta com `Ctrl` ou o botão de modo **Lock**, com contagem regressiva oculta de 10 minutos; ao fim, o botão volta a **Unlocked** sozinho. Ver [1.0.3, trava](#v103-trava) e [1.0.19](#v1019-modos).
- Menu de contexto da carta com **Center ERBL here**. Em português, **Centralizar ERBL aqui**. O clique centraliza a régua (EBL) e o compasso (VRM) nesse ponto, mesmo soltos, passa de **CENT** para **OFF CENT** e abre o diálogo sem trocar o ponto pelo centro do viewport. Ver [1.0.11, menu](#v111-menu). Substitui o texto e o efeito da [1.0.4](#v104-menu).
- Direção da régua pela projeção Mercator exata, estável no zoom. Ver [1.0.5, direção](#v105-direcao).
- Arraste padrão move o conjunto; mudar raio ou ângulo exige `Alt` ou o botão de modo **Adjust**. Ver [1.0.5, arraste](#v105-arraste) e [1.0.19](#v1019-modos). Substitui o arraste da 1.0.0 e a regra da 1.0.3 em que a circunferência só mudava o raio.
- Campos numéricos aceitam `.` e `,` como o mesmo separador decimal. Ver [1.0.5, decimais](#v105-decimais). No Windows, digitar e colar a vírgula funciona desde a [1.0.6](#v106-virgula), entregue no PR #10.
- O diálogo **Ferramentas náuticas** não tem mais o texto de rodapé, e o tamanho acompanha o que ficou. Ver [1.0.7, diálogo](#v107-dialogo). Substitui a frase da 1.0.5 que pedia esse texto.
- Fechar o diálogo ou soltar o botão da barra esconde a linha e o círculo, sincroniza o botão e devolve o clique à carta. Ver [1.0.7, diálogo](#v107-dialogo).
- Abrir o diálogo pelo botão da barra mostra a linha e o círculo no centro da carta visível. Ver [1.0.7, diálogo](#v107-dialogo).
- O botão da barra é o símbolo **ERBL**. No estado normal a chapa é a cor da barra e as letras são o cinza dos ícones nativos; rollover e toggled têm destaque legível. Ver [1.0.10, ícone](#v110-erbl). Substitui o fundo transparente e as cores da [1.0.7](#v107-erbl) e da [1.0.8](#v108-icones). O nome do SVG continua levando a versão, e o ícone do Plugin Manager continua o ERBL de fundo transparente.
- **CENT** fixa a linha e o círculo no próprio navio; **OFF CENT** deixa os dois livres. O diálogo abre sempre em **OFF CENT**. Arrastar para mover passa de **CENT** para **OFF CENT**. Ver [1.0.7, CENT](#v107-cent). Substitui a checkbox de ownship pedida no mesmo ciclo e retirada antes de ser publicada. Desde a [1.0.19](#v1019-modos), um só botão alterna entre os dois, com os ícones `cent_on` / `cent_off`; substitui os dois botões desenhados em código da [1.0.8](#v108-icones).
- A interface visível segue o idioma do OpenCPN. A fonte no código é inglês, com `_()` e o catálogo `opencpn-navtools_pi`. Português (`pt_BR` e `pt`) vem do `.mo`. Inglês, e qualquer idioma sem tradução, fica em inglês. As siglas **EBL**, **VRM**, **ERBL**, **CENT** e **OFF CENT** e as unidades **NM** e **°** não mudam. O nome do plugin continua **NavTools** nos dois idiomas. Ver [1.0.9, idiomas](#v109-i18n) e [1.0.11, siglas](#v111-siglas).
- Os textos da interface que nomeiam a régua levam **(EBL)** e os que nomeiam o compasso levam **(VRM)**, em inglês e em português. Ver [1.0.11, siglas](#v111-siglas).
- Os números exibidos usam ponto decimal, no padrão inglês. Digitar e colar ponto ou vírgula continua intercambiável. Ver [1.0.9, números](#v109-numeros).
- Gravar a marcação do ERBL na carta por seleção de área: retângulo no arraste, ou círculo de cerca de 2 cm no clique ou toque. O traço fica em cinza claro, fixo em latitude e longitude, com range e marcação só no hover, e o gerenciador lateral das marcações salvas. Ver [seleção de área](#lapis-area). Substitui o corte automático da [gravação anterior](#lapis).
- Entrada rápida da ERBL: o botão **New ERBL** (**Nova ERBL**) liga a EBL e o VRM e leva o foco do **Radius (NM)** para a **True bearing (°)**. Ver [entrada rápida](#erbl-rapida).
- Tarballs Linux do Plugin Manager, instaláveis por **Opções → Plugins → Importar plugin**: Ubuntu 24.04 (`ubuntu-x86_64` / `24.04` / `x86_64`) e Flatpak oficial (`flatpak-x86_64` / `25.08` / `x86_64`). Ver [Linux, fase 1](#linux-fase1).
- Suporte ao Android em tablet e celular: desenho do overlay em OpenGL ES 2, painel que cabe na tela e aceita toque para **Centralizar ERBL aqui**, e tarball `android-arm64` / `16` / `arm64`. O desktop registrado acima não muda. Ver [Android, fase 2](#android-fase2).
- Apresentação no Android (celular e tablet, retrato e paisagem): painel na largura toda, embaixo da carta, com no máximo metade da altura, rolagem, rótulos que quebram linha e botão **Close** (**Fechar**); rótulos, traços, cruz e tolerâncias do toque no tamanho físico do desktop. O desktop não muda. Ver [Android, apresentação](#android-apresentacao).
- Os cinco modos (Snap, Lock, Together, Adjust, CENT) são botões de cantos arredondados no painel, com o ícone de `data/icons/` do modo gravado e uma legenda de até 10 caracteres; um toque troca o modo. Com `Shift`, `Ctrl` ou `Alt` presos, o botão do modo da tecla mostra o modo em vigor até soltar (só desktop). Os 10 SVG vão nos tarballs dos quatro alvos. Ver [1.0.19, botões de modo](#v1019-modos).
- Este log, e a proibição de alterar ou remover qualquer funcionalidade listada sem pedido expresso do Linus. Ver [este log](#este-log).
- Leitura pelo mapa: quem altera o repositório lê por inteiro `FEATURES_MAP.md` e a Regra deste log, e lê aqui a seção de cada item que a alteração toca; mapa, índice e seção mudam no mesmo pull request. Ver [leitura pelo mapa](#este-log-mapa). Substitui a leitura do log inteiro pedida em [este log](#este-log).

## Histórico

<a id="v100-plugin"></a>

### 1.0.0 — plugin `navtools_pi` (PR #1)

**Estado:** em vigor, com as alterações posteriores indicadas nas seções seguintes.

**Pedido:** publicar neste repositório (`linuzz/rullercompass_pi`) o código do plugin OpenCPN de régua paralela e compasso náutico (`navtools_pi`), a partir do fonte que o Linus entregou, substituindo o README inicial do GitHub pelo README do plugin, sem deixar arquivos de `uploads/` no repositório. O código do plugin entregue permanece intacto, salvo pedido expresso posterior.

O que esse plugin é, e o que continua valendo:

- Há uma régua paralela e um compasso náutico. Os dois podem ficar ligados ao mesmo tempo. Continua havendo só uma de cada.
- O painel da barra chama-se **Ferramentas náuticas**. **Régua paralela** e **Compasso náutico** ligam cada ferramenta. **Centralizar** põe a ferramenta no centro da carta visível. Com os dois acoplados, **Centralizar** em qualquer um dos botões põe os dois no centro (pedido da 1.0.3).
- **Régua paralela.** Reta na marcação verdadeira, de `0,0°` a `359,9°`. `000°` é o norte e o sentido é horário. O rótulo mostra a marcação e a recíproca, por exemplo `045.0° / 225.0°`. A linha é uma loxodromia: na carta de Mercator continua reta e com a mesma marcação. A âncora fica em latitude e longitude, então a régua acompanha o pan e o zoom. A marcação é verdadeira. O plugin não aplica declinação magnética. A direção na tela, a partir da 1.0.5, sai da projeção Mercator exata e não de uma corda entre dois pixels.
- **Compasso náutico.** Círculo cujo raio é uma distância geodésica em milhas náuticas, de `0,01` a `9999`. O círculo é calculado na esfera em que 1 minuto de latitude vale 1 NM e só depois projetado para a tela, ponto a ponto, de modo que o raio permaneça o mesmo em qualquer latitude e em qualquer zoom. No centro há uma cruz. Um raio aponta o norte verdadeiro. O rótulo mostra o valor, por exemplo `2.5 NM`.
- Há desenho para os dois modos gráficos do OpenCPN no Windows: OpenGL (`RenderGLOverlay` / `RenderGLOverlayMultiCanvas`) e DC (`RenderOverlay` / `RenderOverlayMultiCanvas`). Desligar o OpenGL nas opções de exibição não esconde as ferramentas. As cores acompanham o esquema dia, crepúsculo e noite. A orientação dos rótulos está na 1.0.2.
- Um clique fora da ferramenta, o botão do meio e a roda do mouse continuam com o pan e o zoom normais da carta.
- O painel, a marcação, o raio, as âncoras e a posição da janela são gravados no `wxFileConfig` do OpenCPN, em `/PlugIns/navtools_pi`. Acoplar, grudar e ajustar raio/ângulo também ficam gravados (1.0.3 e 1.0.5). Travar na carta não fica gravado.
- O workflow `.github/workflows/build-windows.yml` dispara em `push` na `main`, em `pull_request` e em `workflow_dispatch`, com build de Windows e de Linux e com upload dos artefatos `.dll` e `.tar.gz`. O alvo Windows x64 desse primeiro pedido foi substituído pelo Win32 na 1.0.1. O job de Linux permanece.
- **Correção de defeito, não modificação** (relatada pelo Linus em 2026-12-08): atualizar o plugin pelo Plugin Manager fechava o OpenCPN. `DeInit()` chamava `Destroy()` no painel, que adia a exclusão para depois de o OpenCPN descarregar a biblioteca. `DeInit()` passa a esconder e excluir o painel antes de retornar, e os destrutores do painel e dos campos numéricos excluem os controles filhos enquanto os próprios membros ainda existem. O que o painel faz, mostra e grava não muda. A versão sobe para `1.0.21`, para o Plugin Manager tratar o pacote corrigido como atualização; a `1.0.20` foi o primeiro build de teste, com o mesmo código.

O arraste descrito na 1.0.0 (mover pela linha, pela cruz ou pela circunferência sem mudar marcação nem raio) foi substituído pela [1.0.5](#v105-arraste).

<a id="v100-release"></a>

### 1.0.0 — release contínua `latest` e tags `v*` (PR #2)

**Estado:** em vigor. O título e os binários deixaram de ser x64 na 1.0.1. A limpeza dos assets da `latest` entrou no [PR #5](#pr5-latest). A versão do plugin neste pedido ainda era `1.0.0`. Duas frases foram **substituídas** pelo [catálogo de plugins](#catalogo): em `pull_request` passa a existir a pré-release `pr-<N>` (a `latest` continua sem mudar), e o `workflow_dispatch` só publica a `latest` quando roda na `main`.

**Pedido:** o workflow publica automaticamente `navtools_pi.dll` e o `.tar.gz` instalável no OpenCPN nas GitHub Releases.

- `permissions: contents: write` no workflow ou no job de Windows.
- O workflow também dispara em tags `v*`, além de `push` na `main`, `pull_request` e `workflow_dispatch`.
- Publicar ou atualizar a release quando o workflow roda em `push` na `main`, em tag `v*` ou em `workflow_dispatch`. Em `pull_request` a release não muda.
- Tag `v*`: cria ou atualiza a release com o nome da tag, sem mexer nas outras releases.
- `push` na `main` ou `workflow_dispatch`: cria ou atualiza a release contínua de tag `latest` e substitui os assets pela compilação mais recente da `main`.
- O upload de artefato do Actions continua, inclusive nos pull requests. A partir do [empacotamento Linux](#linux-fase1), a release também leva os tarballs Ubuntu e Flatpak; a DLL e o tarball Windows continuam.
- O README aponta o download para a aba Releases: `https://github.com/linuzz/rullercompass_pi/releases`.

<a id="v101-win32"></a>

### 1.0.1 — build Win32 para o OpenCPN 5.12 (PR #3)

**Estado:** em vigor. Substitui o alvo Windows x64 da 1.0.0. O nome do tarball e a `<tarball-url>` foram ampliados pelo [catálogo de plugins](#catalogo): cada build ganha um sufixo no nome (`.b<run>` na `main`, `.pr<N>.<run>` num PR; nenhum em tag `v*`), e um build de PR aponta para a pré-release `pr-<N>` com a versão `<X.Y.Z>+pr<N>.<run>`. O Windows-1252 e o resto desta seção não mudam.

**Pedido:** o OpenCPN 5.12.4-0 oficial no Windows é um processo de 32 bits (`C:\Program Files (x86)\OpenCPN\`, `wxmsw32u_core_vc14x.dll` sem sufixo `_x64`). A DLL x64 falhava com o erro 193 (`is not a valid Win32 application`). O plugin tem de instalar e carregar nesse OpenCPN, e o português da lista de plugins não pode aparecer quebrado (`RÃ©gua paralela e compasso nÃ¡utico sobre a carta`).

O que permanece:

- Build Windows Win32 (`-A Win32`), wxWidgets 3.2.x de 32 bits (`vc14x_dll`), link contra `wxmsw32u_core_vc14x.dll` e `wxbase32u_vc14x.dll`, sem sufixo `_x64`, e contra a `opencpn.lib` de 32 bits de `OpenCPN/opencpn-libs` (`api-18` / `msvc-wx32`).
- A DLL depende só do que o OpenCPN 5.12 e o Windows já fornecem. No CI, `dumpbin /headers` mostra `machine (x86)` e `dumpbin /dependents` mostra `wxmsw32u_core_vc14x.dll`, `wxbase32u_vc14x.dll` e `opencpn.exe`, sem DLL `_x64`.
- O `metadata.xml` declara `<target>msvc-wx32</target>`, `<target-version>10</target-version>` e `<target-arch>x86</target-arch>`, no padrão dos plugins Win32 oficiais conferidos para o `OCPN_OSDetail` `x86_64 ; msvc-wx32 ; 10`. O `x86_64` desse detalhe é a CPU da máquina, não o ABI do processo.
- `<tarball-url>` aponta para o arquivo real da release `latest` (`https://github.com/linuzz/rullercompass_pi/releases/download/latest/<nome-do-tarball>.tar.gz`). Sem essa URL o Plugin Manager procura um tarball de nome vazio no cache.
- O resumo em português na lista de plugins aparece legível. No OpenCPN 5.12 esse resumo é mostrado com a página ANSI do Windows, então o `metadata.xml` empacotado vai em Windows-1252. Voltar esse arquivo empacotado para UTF-8 reintroduz o texto quebrado que o Linus pediu para corrigir. Os textos da janela do plugin continuam UTF-8, lidos com `wxString::FromUTF8`, e o MSVC compila as fontes com `/utf-8`.
- A release publica a `navtools_pi.dll` de 32 bits e o `.tar.gz` correspondente. O nome do pacote segue `navtools_pi-<versão>_msvc-wx32-10-x86.tar.gz`.
- Antes de importar por cima de uma DLL que falhou ao carregar, o OpenCPN precisa ser fechado e a `navtools_pi.dll` antiga apagada de `C:\Program Files (x86)\OpenCPN\plugins\` e de `%LOCALAPPDATA%\opencpn\plugins\`. O bump para `1.0.1` foi pedido para o Plugin Manager tratar o pacote como versão nova depois dessa falha.

<a id="v102-rotulos"></a>

### 1.0.2 — rótulos na orientação certa (PR #4)

**Estado:** em vigor.

**Pedido:** no OpenCPN no Windows com OpenGL ativo, os rótulos desenhados sobre a carta (`2 NM` e `233.0° / 053.0°`) apareciam de cabeça para baixo, espelhados no eixo Y, dentro das caixinhas. A orientação vertical no OpenGL fica correta. O caminho DC (`RenderOverlay`) continua com o texto na orientação normal, sem inversão. A versão do plugin passou a `1.0.2`, e o tarball a `navtools_pi-1.0.2_msvc-wx32-10-x86.tar.gz`.

<a id="pr5-latest"></a>

### Limpeza da release `latest` (PR #5)

**Estado:** em vigor. Não houve bump de versão; o plugin continuava na `1.0.2` quando o pedido entrou.

**Pedido:** na release contínua `latest`, os `.tar.gz` de versões anteriores se acumulavam (`navtools_pi-1.0.0_…`, `navtools_pi-1.0.1_…`, `navtools_pi-1.0.2_…` juntos), porque o upload só substitui arquivos com o mesmo nome.

- Antes de publicar a release `latest`, o workflow remove os assets antigos que não fazem parte do build atual.
- Depois da publicação, a `latest` mostra apenas a versão mais recente. Na época deste pedido isso era `navtools_pi-<versão>_msvc-wx32-10-x86.tar.gz` e `navtools_pi.dll`. O conjunto de arquivos foi **ampliado** pelo [empacotamento Linux](#linux-fase1) e pelo [suporte Android](#android-fase2): entram também os tarballs Ubuntu, Flatpak e `android-arm64` dessa compilação. A limpeza não muda. O que não saiu do build atual sai da `latest`.
- Tags `v*` continuam só criando ou atualizando a release daquela tag, sem mexer nas outras.

<a id="v103-acoplar"></a>

### 1.0.3 — acoplar régua e compasso (PR #6)

**Estado:** em vigor. A versão passou de `1.0.2` para `1.0.3`.

**1.0.19:** a checkbox virou o botão de modo **Together** / **Separate** (**Juntos** / **Separados**), com o texto antigo na dica; o que faz e a gravação continuam os desta seção. Ver [1.0.19, botões de modo](#v1019-modos).

**Pedido:** checkbox no painel **Ferramentas náuticas**, em português, com o texto **Manter régua e compasso juntos**, gravado no `wxFileConfig` junto com as demais configurações. O texto visível passou a **Manter régua (EBL) e compasso (VRM) juntos** na [1.0.11](#v111-siglas). O que a checkbox faz continua o desta seção.

- Marcado, alinha imediatamente os dois no mesmo ponto geográfico: a régua passa pelo centro do compasso. Se só a régua já tinha posição, o compasso vai até ela.
- Arrastar a régua move o centro do compasso e mantém o raio.
- Arrastar a cruz do centro do compasso move a régua e mantém a marcação verdadeira.
- **Centralizar**, em qualquer um dos dois botões, centraliza os dois no centro da carta.
- Desmarcado, cada um volta a se mover sozinho.
- Os rótulos da marcação (`233.0° / 053.0°`) e do raio (`0.23 NM`) não se sobrepõem quando os dois compartilham o centro. A marcação fica acima do raio.

O pedido original desta versão dizia que arrastar a circunferência só alterava o raio, sem deslocar o centro nem a régua. Isso foi **substituído** pela [1.0.5](#v105-arraste): no modo padrão, a circunferência move o conjunto e o raio fica fixo.

<a id="v103-snap"></a>

### 1.0.3 — snap (PR #6)

**Estado:** em vigor, no mesmo PR e na mesma versão `1.0.3`.

**1.0.19:** o checkbox virou o botão de modo **Snap** / **Free** (**Grudado** / **Solto**); com `Shift` preso o botão mostra **Snap**. Ver [1.0.19, botões de modo](#v1019-modos).

**Pedido:** grudar a régua e o compasso quando o usuário segura `Shift` durante o arraste, ou quando o checkbox **Grudar na tangente/centro (ou Shift)** está marcado. O checkbox fica gravado no `wxFileConfig`. `Shift` gruda só naquele arraste.

Vale com o acoplamento desmarcado e as duas ferramentas visíveis. Com **Manter régua e compasso juntos** marcado, o acoplamento continua movendo os dois juntos e o snap não briga com ele.

- Arrastando a linha: ela gruda no encaixe mais próximo entre as duas tangentes paralelas à marcação atual (uma de cada lado do círculo, à distância do raio) e o centro do círculo, se esse encaixe estiver dentro de um limiar confortável de cerca de 14 a 18 pixels na tela. Fora do limiar, nada gruda. O limiar vigente é 16 pixels.
- Arrastando o círculo: o centro gruda no encaixe mais próximo entre o centro sobre a linha e as duas tangências (distância perpendicular do centro à linha igual ao raio), no mesmo limiar.
- A tangência usa a mesma geometria com que o círculo é desenhado, para a linha encostar na circunferência que aparece na carta, ou exatamente na cruz. A partir da 1.0.5, o snap usa a mesma direção exata da reta desenhada. No modo padrão da 1.0.5, o snap também vale quando o movimento é feito pela circunferência, não só pela cruz.

<a id="v103-trava"></a>

### 1.0.3 — trava na carta (PR #6)

**Estado:** em vigor, no mesmo PR e na mesma versão `1.0.3`.

**1.0.19:** o checkbox virou o botão de modo **Locked** / **Unlocked** (**Travado** / **Destravado**); com `Ctrl` preso o botão mostra **Locked**, e ao fim dos 10 minutos volta a **Unlocked** sozinho. Continua sem contagem e sem gravar. Ver [1.0.19, botões de modo](#v1019-modos).

**Pedido:** travar a régua e o compasso na carta para não interferir na seleção de objetos, enquanto `Ctrl` está preso (`ControlDown`) ou enquanto o checkbox **Travar na carta (ou Ctrl)** está marcado.

- Os dois continuam desenhados nas suas coordenadas geográficas, mas não podem ser selecionados nem arrastados. Clique, arraste e movimento do mouse ignoram o hit-test da linha, do centro e da circunferência e voltam para o OpenCPN, que pode selecionar e arrastar waypoints, rotas ou qualquer objeto próximo ou por baixo.
- Se já havia um arraste quando a trava entra, o arraste termina na hora.
- Marcar o checkbox inicia um timer oculto de 10 minutos (600 segundos). Não há contagem regressiva nem texto de timer na interface. Ao completar os 10 minutos, o checkbox se desmarca sozinho.
- Desmarcar antes dos 10 minutos cancela o timer. Marcar de novo reinicia os 10 minutos.
- O checkbox não fica gravado entre sessões. O OpenCPN abre sempre destravado.
- O timer é parado no `DeInit` e no destrutor do plugin, para descarregar o plugin sem crash.
- O botão direito continua abrindo o menu da carta com a trava ou com `Ctrl` ativos (pedido da 1.0.4, que usa esse clique).

<a id="v104-menu"></a>

### 1.0.4 — Center chart dividers here (PR #7)

**Estado:** em vigor quanto à instalação do item, à captura da coordenada do `RightDown` (também com a trava ou `Ctrl`) e ao fato de a tela atualizar e a posição gravar. O texto do item, centralizar só o compasso (e a régua só com o acoplamento) e não abrir o diálogo foram **substituídos** pela [1.0.11](#v111-menu).

**Pedido:** opção no menu de contexto (botão direito na carta) com o texto exato `Center chart dividers here`. Esse texto e o efeito descrito abaixo deixaram de valer na [1.0.11](#v111-menu).

- O item entra no menu de contexto da carta em `Init()` (`AddCanvasContextMenuItem`) e sai em `DeInit()` (`RemoveCanvasContextMenuItem`). `OnContextMenuItemCallback` trata o id, com as capacidades necessárias (`WANTS_CURSOR_LATLON` e a instalação de itens de menu de contexto).
- A coordenada é a do ponto em que o botão direito foi clicado na carta, não a do cursor que o OpenCPN continua atualizando enquanto o mouse se move sobre o menu. O clique é capturado no `RightDown`, com a conversão da carta, também com **Travar na carta** ou `Ctrl` ativos, sem consumir o botão direito. `SetCursorLatLon` só serve de fallback.
- A ação põe o compasso náutico nessa coordenada. Se o compasso estava oculto, passa a aparecer, e o checkbox do painel acompanha quando o painel está aberto.
- Com **Manter régua e compasso juntos** marcado, a régua vai para o mesmo ponto.
- A tela é atualizada e a posição é gravada como no restante do plugin.

<a id="v105-direcao"></a>

### 1.0.5 — direção Mercator estável no zoom (PR #8)

**Estado:** em vigor. A versão passou de `1.0.4` para `1.0.5`.

**Pedido:** a direção da régua paralela vem da projeção Mercator exata. A linha reta não desvia ao dar zoom in ou zoom out, mesmo longe do ponto central.

- A direção na tela sai da marcação verdadeira já com a rotação da carta (`ScreenDirectionFromTrueBearing`), e não da diferença entre dois pixels inteiros separados por uma corda curta.
- A âncora é projetada em ponto flutuante (`GetDoubleCanvasPixLL`), sem arredondar para pixel inteiro.
- O snap usa essa mesma direção, para continuar coincidindo com a reta desenhada.

<a id="v105-arraste"></a>

### 1.0.5 — arraste move; ajuste só com `Alt` ou checkbox (PR #8)

**Estado:** em vigor. Substitui o arraste da [1.0.0](#v100-plugin) e a regra da [1.0.3](#v103-acoplar) em que arrastar a circunferência só mudava o raio.

**1.0.19:** o checkbox virou o botão de modo **Adjust** / **Move** (**Ajustar** / **Mover**); com `Alt` preso o botão mostra **Adjust**. Ver [1.0.19, botões de modo](#v1019-modos).

**Pedido:** por padrão, o arraste move o conjunto e mantém distância e ângulo. Modificar o raio (distância) ou o ângulo exige segurar `Alt` ou marcar o checkbox.

Checkbox no painel **Ferramentas náuticas**: **Ajustar raio/ângulo ao arrastar (ou Alt)**, gravado no `wxFileConfig`. O texto curto do rodapé do painel descrevia esse comportamento; a [1.0.7](#v107-dialogo) removeu esse bloco. O arraste continua o desta seção.

Sem `Alt` e com o checkbox desmarcado (mover):

- Arrastar a linha reta move a régua e mantém o ângulo. Se **Manter régua e compasso juntos** estiver marcado, o compasso vai junto. O snap entra se `Shift` ou o checkbox de snap estiver ativo.
- Arrastar a cruz do centro ou a circunferência move o compasso e mantém o raio. Na circunferência, o offset entre o clique inicial e o centro é preservado: o círculo acompanha o mouse e não salta para baixo do ponteiro. Se os dois estão acoplados, a régua vai junto. O snap entra se estiver ativo.

Com `Alt` (`AltDown`) ou com o checkbox marcado (ajustar):

- Arrastar a circunferência modifica o raio em milhas náuticas e atualiza o painel na hora.
- Arrastar a linha modifica a marcação verdadeira, girando em torno da âncora (o centro do compasso, quando estão acoplados), respeitando a rotação da carta, e atualiza o campo de marcação na hora. O giro não fica instável se o cursor estiver quase em cima da âncora.
- Arrastar a cruz do centro continua só movendo o centro.

<a id="v105-decimais"></a>

### 1.0.5 — ponto e vírgula nos campos numéricos (PR #8)

**Estado:** em vigor. No Windows, a digitação da vírgula foi corrigida na [1.0.6](#v106-virgula), PR #10. A exibição do número já formatado passa a usar sempre ponto, pelo pedido da [1.0.9](#v109-numeros). A digitação e a colagem desta seção não mudam.

**Pedido:** nos campos **Marcação verdadeira (°)** e **Raio (NM)**, ponto (`.`) e vírgula (`,`) são o mesmo separador decimal, de forma intercambiável, na digitação e ao colar. Não é preciso selecionar opção nenhuma e não depende do locale do Windows nem do wxWidgets. As setas de incremento continuam funcionando. `233,5` e `233.5` são a mesma marcação. `0,23` e `0.23` são o mesmo raio.

<a id="v106-virgula"></a>

### 1.0.6 — digitar a vírgula no Windows (PR #10)

**Estado:** em vigor. Entregue no PR #10, mergeado em 2026-12-03. A versão do plugin nessa entrega é `1.0.6`.

**Pedido:** no Windows (OpenCPN Win32, `msvc-wx32`, wxWidgets 3.2.8), o teste da `1.0.5` (PR #8) ainda não deixava escrever a vírgula no campo. Digitar e colar `.` e `,` tem de funcionar nos campos de marcação verdadeira e de raio, em qualquer locale, sem precisar selecionar o texto antes. As setas, a edição pelo teclado, a confirmação (Enter ou saída do campo) e a sincronização com o desenho na carta continuam funcionando. A versão do plugin sobe de `1.0.5` para `1.0.6` no pull request que entregar essa correção.

O pedido da [1.0.5](#v105-decimais) permanece. Esta seção foi marcada como entregue no pedido da 1.0.7, que encontrou o PR #10 já mergeado.

<a id="v107-dialogo"></a>

### 1.0.7 — diálogo, visibilidade e centro

**Estado:** em vigor. A versão passa de `1.0.6` para `1.0.7`.

**Pedido:**

- Retirar o bloco de texto no final do diálogo **Ferramentas náuticas**, o que começava com "Arraste a linha, a circunferência ou a cruz para mover..." e terminava com "...Nos números, ponto e vírgula valem os dois, digitados ou colados." O diálogo fica no tamanho do que sobrou, sem faixa vazia no rodapé. Isto substitui a frase da [1.0.5](#v105-arraste) que pedia esse texto. O arraste em si continua o da 1.0.5.
- Fechar o diálogo (o X) ou desmarcar o botão do plugin na barra do OpenCPN esconde a linha da régua e o círculo do compasso. O botão da barra fica marcado com a janela aberta e desmarcado com a janela fechada. Enquanto a janela está fechada, o plugin não consome clique nem arraste na carta. O botão direito continua abrindo o menu e gravando a coordenada, como na [1.0.4](#v104-menu).
- Abrir o diálogo pelo botão da barra mostra a linha e o círculo, os dois ligados, no centro do viewport atual. A marcação, o raio, o acoplamento, o snap e o ajuste não mudam. Com a janela já aberta, **Régua paralela**, **Compasso náutico** e **Centralizar** continuam como antes. Os nomes visíveis da régua e do compasso passaram a levar **(EBL)** e **(VRM)** na [1.0.11](#v111-siglas); a ação de cada controle continua esta. Se o OpenCPN reabre com a janela que tinha ficado aberta, as âncoras gravadas voltam; esse restauro não é uma abertura nova pelo botão.

<a id="v107-erbl"></a>

### 1.0.7 — ícone ERBL na barra

**Estado:** em vigor quanto ao símbolo **ERBL**. O fundo transparente e as cores `#E0E0E0` / `#FFFFFF` / `#F4F4F4` foram **substituídos** pela [1.0.10](#v110-erbl).

**Pedido:** trocar o ícone da barra (fundo branco, azul e laranja) pelo símbolo **ERBL** da IMO MSC.1/Circ.1609: as letras ERBL em sans-serif negrito, centralizadas e legíveis no tamanho do botão. Fundo transparente, cor cinza-claro monocromática, no jeito dos ícones da barra do OpenCPN sobre `#2B2B2B` e `#333333`. Há três arquivos, um para cada estado que o OpenCPN pede: normal `#E0E0E0`, rollover `#FFFFFF` e toggled `#F4F4F4`.

<a id="v107-checkbox"></a>

### 1.0.7 — checkbox de ownship (substituído)

**Estado:** substituído pelos botões [CENT / OFF CENT](#v107-cent) no mesmo pedido da 1.0.7, antes de ser publicado.

**Pedido que deixou de valer:** uma checkbox "Fixar no próprio navio (ownship)" que nascia desmarcada a cada abertura. O Linus trocou esse controle pelos dois ícones oficiais da circular. Não implementar a checkbox.

<a id="v107-cent"></a>

### 1.0.7 — CENT e OFF CENT

**Estado:** em vigor. Substitui a [checkbox](#v107-checkbox). A versão continua `1.0.7`.

**1.0.19:** os dois botões e o destaque em negrito são **substituídos** por um botão que alterna, com os ícones `cent_on` / `cent_off` e a legenda **CENT** / **OFF CENT**. O que cada modo faz, a abertura em **OFF CENT** e a saída para **OFF CENT** no arraste continuam. Ver [1.0.19, botões de modo](#v1019-modos).

**Pedido:** no diálogo **Ferramentas náuticas**, dois botões de modo com os ícones da IMO MSC.1/Circ.1609 (Anexo, pág. 16), não uma checkbox.

- **Centred (`CENT`).** Contorno de casco com a proa para nordeste (cima-direita), no centro de uma mira de quatro traços (em cima, embaixo, esquerda e direita). Fixa a âncora da régua e o centro do compasso no próprio navio (`SetPositionFix` / `SetPositionFixEx`) e acompanha o movimento enquanto o botão está selecionado. Com fix válido, os dois passam a aparecer nesse ponto. Sem fix, o modo fica armado e o primeiro fix válido leva os dois até o navio.
- **Off centred (`OFF CENT`).** A mira de quatro traços fica deslocada para cima-esquerda e o casco para baixo-direita. A linha e o círculo ficam livres na carta.
- O botão ativo fica destacado (toggle pressionado e rótulo em negrito) e cada um tem tooltip com o nome oficial e o que faz.
- Abrir o diálogo começa sempre em **OFF CENT**. O modo não é gravado no `wxFileConfig` e não volta marcado numa abertura seguinte nem na sessão seguinte.
- Em **CENT**, arrastar para mover a linha, a circunferência ou o centro passa sozinho para **OFF CENT**, e esse arraste move as ferramentas como de costume. Ajustar o raio ou a marcação (Alt ou o checkbox de ajuste) não solta o navio. **Centralizar**, com **CENT** ainda ativo e com fix válido, não tira as âncoras do navio. A frase em que **Center chart dividers here** também não tirava as âncoras foi **substituída** pela [1.0.11](#v111-menu): esse item passa a **OFF CENT**.

<a id="v108-icones"></a>

### 1.0.8 — ícone da barra em todos os estados e botões CENT / OFF CENT

**Estado:** em vigor, salvo a chapa e as cores do ícone da barra, **substituídas** pela [1.0.10](#v110-erbl). A versão passa de `1.0.7` para `1.0.8`. Não substitui o símbolo [ERBL](#v107-erbl) nem os modos [CENT / OFF CENT](#v107-cent): faz esses dois pedidos aparecerem como foram descritos. O nome do SVG com a versão, os três estados no tarball, o ícone transparente do Plugin Manager e o desenho de CENT / OFF CENT continuam valendo.

**1.0.19:** o desenho em código dos botões **CENT** / **OFF CENT** é **substituído** pelo botão de modo com os SVG `cent_on` / `cent_off`, dentro de uma moldura arredondada; o ícone da barra desta seção continua. Ver [1.0.19, botões de modo](#v1019-modos).

**Pedido:** no Windows (OpenCPN Win32, wxWidgets 3.2.8), a `1.0.7` ainda mostrava o ícone antigo quando o botão da barra não estava selecionado, e os símbolos `CENT` e `OFF CENT` saíam da borda superior do botão com um retângulo branco.

- O símbolo **ERBL** aparece em todos os estados da barra: normal (não selecionado), rollover e toggled. Fundo transparente, cinza-claro monocromático, no jeito dos outros ícones da barra. O estado normal não reutiliza o arquivo `navtools_pi_toolbar.svg`, porque o OpenCPN guarda o PNG renderizado pelo caminho do arquivo e esse nome ainda tinha o quadrado branco com círculo azul e linha laranja. O nome do SVG leva a versão do plugin. O ícone do gerenciador (`GetPlugInBitmap`) e o fallback de `InsertPlugInTool` são o mesmo ERBL, sem o XPM antigo. O tarball leva os três SVG (normal, rollover e toggled), todos ERBL.
- Nos botões **CENT** e **OFF CENT**, o traço não tem retângulo opaco: o fundo do botão, azul quando selecionado, aparece em volta do símbolo. O ícone e o texto ficam centralizados dentro do botão, com margem nas quatro bordas, no Windows.

<a id="v109-i18n"></a>

### 1.0.9 — idiomas da interface

**Estado:** em vigor. A versão passa de `1.0.8` para `1.0.9`.

**1.0.19:** entram as legendas dos botões de modo, traduzidas no `po/pt_BR.po`; **CENT** e **OFF CENT** continuam sem tradução. Ver [1.0.19, botões de modo](#v1019-modos).

**Pedido:** internacionalização completa da interface do `navtools_pi`. Todo o texto visível ao usuário segue o idioma configurado no OpenCPN. Em português (`pt_BR` ou `pt`) a interface aparece em português. Em inglês, e em qualquer idioma sem tradução, aparece em inglês. Não muda comportamento, layout, ícones, atalhos nem persistência: só os textos.

O mecanismo é o padrão dos plugins OpenCPN:

- As strings-fonte no C++ ficam em inglês e passam por `_()`.
- `Init()` (e o construtor, porque o OpenCPN pede `GetCommonName` antes de `Init`) chama `AddLocaleCatalog` com o catálogo `opencpn-navtools_pi`.
- A tradução vive em `po/pt_BR.po`, compilada para `.mo`. O mesmo catálogo é instalado em `pt_BR` e em `pt`, para o OpenCPN achar a tradução nos dois códigos.
- No tarball do Windows, os arquivos ficam em `share/locale/<idioma>/LC_MESSAGES/opencpn-navtools_pi.mo`, que o Plugin Manager leva para `%LOCALAPPDATA%\opencpn\share\locale`. No Linux, o pacote usa `share/locale/<idioma>/LC_MESSAGES/` ao lado de `lib/opencpn/libnavtools_pi.so`.
- A compilação do `.mo` usa `msgfmt` quando ele está no PATH. Sem `msgfmt`, o CMake usa `cmake/compile_po.py`. O job de Linux instala o gettext. O runner Windows não precisa dele.

Entram na tradução o título do diálogo, os rótulos dos botões e dos checkboxes, as tooltips, as descrições (`GetShortDescription` e `GetLongDescription`), o item de menu de contexto e o rótulo da barra. Os rótulos em português que as seções anteriores citam (**Ferramentas náuticas**, **Régua paralela**, **Compasso náutico**, **Centralizar**, **Manter régua e compasso juntos**, **Grudar na tangente/centro (ou Shift)**, **Ajustar raio/ângulo ao arrastar (ou Alt)**, **Travar na carta (ou Ctrl)**, **Marcação verdadeira (°)** e **Raio (NM)**) são o texto de `pt_BR`. Em inglês valem as strings-fonte.

Ficam iguais nos dois idiomas:

- **ERBL**, no ícone da barra. **EBL** e **VRM** entraram nessa lista na [1.0.11](#v111-siglas) e também não se traduzem.
- **CENT** e **OFF CENT**, nos botões. As tooltips são traduzidas e conservam o nome oficial (`Centred (CENT)`, `Off centred (OFF CENT)`).
- **NM** e **°**.
- **NavTools**, o `GetCommonName`. O Plugin Manager casa esse nome com `<name>NavTools</name>` do `metadata.xml`. Traduzir o nome quebraria a instalação e a atualização pedidas na [1.0.1](#v101-win32). As descrições curta e longa, que o usuário lê na lista, mudam de idioma.

O item **Center chart dividers here**, e a tradução **Centralizar o compasso aqui**, foram **substituídos** pelo texto da [1.0.11](#v111-menu). Os rótulos em português citados acima (**Régua paralela**, **Compasso náutico**, **Manter régua e compasso juntos** e as frases que nomeiam a régua ou o compasso) passaram a levar **(EBL)** e **(VRM)** na [1.0.11](#v111-siglas).

O `metadata.xml` empacotado não entra nesse mecanismo. O resumo em português na lista do Plugin Manager continua em Windows-1252, como na [1.0.1](#v101-win32).

<a id="v109-numeros"></a>

### 1.0.9 — ponto decimal na exibição

**Estado:** em vigor, na mesma versão `1.0.9`.

**Pedido:** a formatação visível dos números fica sempre no padrão inglês, com ponto decimal, qualquer que seja o idioma do OpenCPN ou o locale do sistema. Vale para os graus na carta (`045.0° / 225.0°`), para as milhas náuticas (`2.5 NM`), para o valor formatado dos campos e para o que é gravado no `wxFileConfig`.

A regra da [1.0.5](#v105-decimais) e da [1.0.6](#v106-virgula) permanece: nos campos, digitar e colar `.` ou `,` é o mesmo separador, sem selecionar o texto e sem depender do locale. `233,5` e `233.5` continuam a mesma marcação. `0,23` e `0.23` continuam o mesmo raio. Quando o campo formata o número de novo (Enter, saída do campo, setas ou atualização pelo arraste), a exibição volta ao ponto.

<a id="v110-erbl"></a>

### 1.0.10 — ícone ERBL na barra escura

**Estado:** em vigor. A versão passa de `1.0.9` para `1.0.10`. Substitui, no botão da barra, o fundo transparente e as cores da [1.0.7](#v107-erbl) e da [1.0.8](#v108-icones). O símbolo continua **ERBL**. O ícone do Plugin Manager (`GetPlugInBitmap`) e o fallback de `InsertPlugInTool` continuam o ERBL de fundo transparente, sem o XPM antigo.

**Pedido:** no OpenCPN no Windows, a barra lateral é escura (`#282828`) e os ícones nativos são traço cinza-claro, sem quadrado. O ERBL da `1.0.9` aparecia como um quadrado cinza-claro sólido, com o texto quase branco por cima, praticamente ilegível. As cores e o fundo do ERBL têm de se misturar com essa barra, como os ícones nativos, nos estados normal, rollover e toggled, e continuar legíveis em Dia, Crepúsculo e Noite. O ícone do Plugin Manager não vira esse quadrado.

O que passa a valer:

- A barra pinta `GREY3` do esquema interno do OpenCPN (estilo MUI_flat). No dia isso é `40,40,40` (`#282828`). Não é o modo escuro do Windows.
- O OpenCPN compõe o SVG do plugin, em `BuildPluginIcon`, por cima do fundo do estilo. No MUI_flat esse fundo é o ladrilho claro de `toolicons_traditional.png` (`background-location` `340,100`: RGB `230,230,230`, alfa `239`). Um SVG com fundo transparente mostra esse ladrilho. Os ícones nativos não passam por `BuildPluginIcon`: `GetToolIcon` devolve o `LoadSVG` direto. O `wmm_pi.svg` oficial evita o ladrilho com uma chapa opaca `#282828` e o traço `#B4B4B4`.
- Estado normal: chapa opaca na cor da barra e letras `#B4B4B4`, o traço dos ícones MUI (`MUI_menu.svg`, `MUI_settings.svg`).
- Rollover: a mesma chapa e letras `#FFFFFF`.
- Toggled: chapa `#898989`, a dos ícones MUI selecionados (`MUI_route_toggled.svg`), e letras `#FFFFFF`, para o texto não sumir na chapa.
- Crepúsculo e noite: `GREY3` é `#141414` e `#0A0A0A`. `SetBitmapBrightness` escurece o bitmap do plugin (valor HSV × `0,8` e × `0,5`) e não muda a cor da barra. A chapa normal e a de rollover entram pré-compensadas (`#191919` e `#141414`) para, depois desse escurecimento, coincidirem com a barra. A chapa toggled fica `#898989`, como no SVG nativo, e o OpenCPN escurece os dois do mesmo jeito.
- O nome do arquivo no dia continua `navtools_<versão>_<estado>.svg` (`navtools_1.0.10_normal.svg`, `rollover`, `toggled`). Fora do dia o esquema entra no nome (`navtools_1.0.10_dusk_normal.svg`, `night_`), porque a cache do `LoadSVG` usa só o caminho. `SetColorScheme` regrava os três SVG e chama `SetToolbarToolBitmapsSVG`. A versão `1.0.10` impede a cache de reutilizar os SVG da `1.0.9`.
- O tarball continua levando os três SVG de `data/` (normal, rollover e toggled), no aspecto do dia.

<a id="v111-siglas"></a>

### 1.0.11 — siglas (EBL) e (VRM)

**Estado:** em vigor. A versão passa de `1.0.10` para `1.0.11`. Não muda o desenho, o arraste, o snap, a trava, os números, o nome **NavTools** nem o ícone ERBL da [1.0.10](#v110-erbl). O comportamento que as seções anteriores descrevem continua; o que muda nelas é o texto visível, como indicado em cada uma.

**1.0.19:** o texto das antigas checkboxes, com **(EBL)** e **(VRM)**, passa à dica e ao nome dos botões de modo. Ver [1.0.19, botões de modo](#v1019-modos).

**Pedido:** em todo texto de interface em que apareça `Parallel ruler` ou `ruler`, incluir `(EBL)`. Em todo texto em que apareça `Nautical dividers` ou `dividers`, incluir `(VRM)`. Vale para rótulos, descrições e tooltips. Exemplos: `Parallel ruler (EBL)`, `Nautical dividers (VRM)`, `Keep ruler (EBL) and dividers (VRM) together`. A tradução em `po/pt_BR.po` acompanha: `Régua paralela (EBL)`, `Compasso náutico (VRM)`, `Manter régua (EBL) e compasso (VRM) juntos`. As siglas **EBL**, **VRM** e **ERBL** não são traduzidas. `GetCommonName` continua **NavTools**.

O nome do SVG da barra segue a versão, como na [1.0.10](#v110-erbl): `navtools_1.0.11_normal.svg`, `rollover`, `toggled`, e `navtools_1.0.11_dusk_` / `night_` fora do dia. O desenho não muda. A versão no nome impede a cache de reutilizar o PNG da `1.0.10`. O tarball continua com os três SVG de `data/`.

<a id="v111-menu"></a>

### 1.0.11 — Center ERBL here

**Estado:** em vigor. Substitui o texto e o efeito do item da [1.0.4](#v104-menu), a frase da [1.0.7, CENT](#v107-cent) em que **Center chart dividers here** não soltava o navio, e a frase da [1.0.9](#v109-i18n) que traduzia esse item como **Centralizar o compasso aqui**. A captura do clique (`RightDown`, trava, `Ctrl`, fallback de cursor) continua a da 1.0.4. Abrir pelo botão da barra continua centralizando no viewport, como na [1.0.7, diálogo](#v107-dialogo).

**Pedido:** o item do menu de contexto passa a ser `Center ERBL here`. Em português, `Centralizar ERBL aqui`.

- O clique em `(lat, lon)` centraliza a linha (régua/EBL) e o círculo (compasso/VRM) nesse ponto, mesmo com **Keep ruler (EBL) and dividers (VRM) together** desmarcado. A marcação e o raio não mudam. Os dois ficam visíveis.
- Se o modo é **CENT**, passa para **OFF CENT**, porque o usuário escolheu uma posição fixa na carta.
- O diálogo do NavTools abre. Se estava fechado, o botão da barra fica ativo e a linha e o círculo aparecem na carta.
- Abrir por esse item não troca o `(lat, lon)` clicado pelo centro do viewport. Abrir pelo botão da barra continua pondo os dois no centro da carta visível.

<a id="lapis"></a>

### Marcações gravadas do ERBL (traço a lápis)

**Estado:** substituído pela [seleção de área](#lapis-area). O botão deixou de gravar na hora com o corte automático (segmentos de `1,05`× ou `1,25`× o raio, arcos de `15°`, loxodromia infinita e circunferência inteira). Os rótulos fixos na carta também deixaram de valer. O gerenciador, a cor, a persistência e o sumiço com o diálogo continuam, como a seção nova descreve. Registros antigos, sem área, ainda são desenhados com a geometria desta seção, para não sumirem.

Não mudou a versão do plugin, que continua `1.0.11`: este pedido não pediu bump, e o nome do SVG da barra continua o da [1.0.11](#v111-siglas). Não muda o desenho, o arraste, o snap, a trava, o CENT, o menu **Center ERBL here** nem os números da ferramenta viva.

**Pedido:** gravar na carta a marcação atual do ERBL (ou da EBL, ou do VRM), no jeito de um traço a lápis, e gerir essas marcações numa seção que se abre para o lado no próprio painel **Ferramentas náuticas**.

- O botão **Save marking** (**Gravar marcação**) copia a marcação viva. A régua (EBL) e o compasso (VRM) vivos continuam onde estão e podem fazer outra marcação em seguida. Sem nenhum dos dois ligado e colocado, o botão não grava nada.
- A marcação gravada fica nas coordenadas geográficas do momento da gravação. Não acompanha o pan nem o zoom, não segue o navio no **CENT** e não é arrastável: o hit-test continua só na ferramenta viva.
- A cor é cinza claro, legível em Dia, Crepúsculo e Noite. O traço e o tracejado saem iguais no DC e no OpenGL: o tracejado já chega partido em pedaços, e os dois renderizadores desenham esses pedaços.
- Os rótulos de graus (`°`) e de distância (`NM`) usam ponto decimal. Vale o mesmo padrão da [1.0.9, números](#v109-numeros).

Geometria, medida em loxodromia para a EBL e em círculo geodésico para o VRM:

- **EBL e VRM juntas** (acopladas, ou com os centros a no máximo `0,005` NM): em vez da reta infinita, um segmento contínuo sai do centro na marcação verdadeira e mede `1,05` × o raio, e um segmento tracejado sai do centro na recíproca com o mesmo comprimento. Do círculo ficam dois arcos de `15°`, um centrado na marcação verdadeira e outro na recíproca.
- **EBL e VRM separadas:** a origem dos segmentos é o pé da perpendicular do centro do círculo à reta da EBL, no plano da Mercator, o mesmo pé que o snap usa. Desse pé, o segmento contínuo mede `1,25` × o raio na marcação verdadeira, e o tracejado mede `1,25` × o raio na recíproca. Do círculo ficam arcos de `15°` só nos cruzamentos da reta da EBL com o círculo: dois se a reta corta, um se é tangente (folga de `0,01` NM, ou `0,01%` do raio, o que for maior), nenhum se a reta não encontra o círculo.
- **Só VRM:** a circunferência inteira, com o rótulo de NM. Sem segmento de EBL.
- **Só EBL:** não há raio, então não há círculo nem arco. A marcação gravada é a loxodromia infinita pela âncora. Na tela, o lado da marcação verdadeira é contínuo e o recíproco é tracejado, os dois recortados no retângulo da carta. O rótulo é só a marcação em graus.

Visibilidade e sessão:

- Fechar o diálogo, ou soltar o botão ERBL da barra, esconde as marcações gravadas junto com a linha e o círculo vivos, como na [1.0.7, diálogo](#v107-dialogo). Reabrir mostra de novo só as que estão individualmente visíveis. A visibilidade de cada uma não se perde ao fechar.
- A lista fica em `/PlugIns/navtools_pi`, na chave `PencilMarks`, com geometria, latitude, longitude, marcação, raio, modo, visibilidade, nome ou observação e o instante da gravação. Uma configuração antiga, sem essa chave, abre sem marcações gravadas.

Gerenciador, no próprio `NavToolsPanel`, aberto para o lado por **Show markings** / **Hide markings** (**Mostrar marcações** / **Ocultar marcações**):

- A lista mostra nome ou observação, marcação, raio e horário em UTC (`YYYY-MM-DD HH:MM UTC`), com ponto decimal.
- Cada marcação pode ser mostrada ou ocultada sozinha, ter o nome editado, e ser apagada. **Delete all** (**Apagar todas**) esvazia a lista. O contador dos nomes `ERBL N` não recomeça do 1.
- **Center chart** (**Centralizar carta**) leva a carta à marcação, pela `CanvasJumpToPosition` (ou `JumpToPosition`), mantendo a escala atual. O ponto é o centro do VRM, a âncora quando só há EBL, ou o meio entre o centro e o pé quando os dois estão separados.

<a id="lapis-area"></a>

### Seleção de área para gravar a marcação

**Estado:** em vigor. Substitui o corte automático e os rótulos fixos das [marcações gravadas](#lapis). Não muda a versão do plugin, que continua `1.0.11`, nem o desenho da ferramenta viva, o arraste, o snap, a trava, o CENT, o menu **Center ERBL here** nem os números. O gerenciador lateral, a cor de lápis, a chave `PencilMarks` e o sumiço ao fechar o diálogo continuam o que a seção anterior descrevia, com o que esta seção muda.

**Pedido:** em vez de gravar na hora com o recorte automático, o botão **Save marking** (**Gravar marcação**) arma um modo de seleção na carta. O usuário escolhe a área, e a marcação guardada é só o trecho da EBL e/ou do VRM vivos que cai dentro dela.

Modo de seleção:

- O botão fica armado (rótulo **Cancel selection** / **Cancelar seleção**, fundo destacado). O cursor sobre a carta passa a ser uma mira. Clicar de novo no botão, ou pressionar `Esc`, cancela e não grava.
- Com o modo armado, o arraste na carta desenha o retângulo de seleção, em DC, OpenGL de mesa e OpenGL ES 2, em vez de mover a carta ou a EBL/VRM viva.
- Ao soltar, se o ponteiro passou de um limiar pequeno (8 pixels), a área é o retângulo. Os quatro cantos são guardados em latitude e longitude.
- Se o usuário só clica (mouse) ou só toca (tela), sem passar do limiar, a área é um círculo centrado nesse ponto. O raio é cerca de 2 cm na tela: os pixels saem do PPI real do display (`wxDisplay::GetPPI` ou `wxGetDisplayPPI`, com a escala do conteúdo). Se o PPI não serve, o fallback é 96 DPI vezes a escala. Esse raio vira milhas náuticas na escala da carta no instante do clique, e o centro fica em latitude e longitude.
- A marcação guarda a área e os dados da EBL/VRM. No pan e no zoom o recorte continua o mesmo trecho geográfico.
- Se a área não corta a EBL nem o VRM, ou se não há ferramenta ligada e colocada, não entra marcação vazia. O modo termina do mesmo jeito, e dá para armar de novo.
- Depois de gravar, o modo acaba. A EBL e o VRM vivos ficam onde estão, para a marcação seguinte.

Visual, no estilo lápis:

- A cor continua o cinza claro de Dia, Crepúsculo e Noite. A marcação não é arrastável, não segue o **CENT** e fica nas coordenadas da gravação.
- O recorte é o que estava dentro da área: o lado da marcação verdadeira contínuo e o recíproco tracejado, se a EBL cruzar a área, e o arco ou os arcos do círculo VRM que caíram dentro. Juntas, separadas, só EBL ou só VRM, conforme o que a área realmente cortou.
- Não há rótulo fixo na marcação. Ao passar o ponteiro sobre o traço cinza (linha ou círculo), aparece o range (por exemplo `2.5 NM`) e/ou a marcação (por exemplo `045.0° / 225.0°`), com ponto decimal, do que aquela marcação guardou.

Gerenciador e persistência, como na seção anterior:

- A lista lateral continua: mostrar e ocultar uma, centralizar a carta, editar o nome, apagar uma, **Delete all** (**Apagar todas**). Fechar o diálogo, ou soltar o botão ERBL da barra, esconde as marcações gravadas junto com a ferramenta viva. A visibilidade de cada uma não se perde.
- A chave continua `PencilMarks`. O formato novo é `v2` e leva a área (quadrilátero ou círculo). Um registro `v1`, ou uma linha sem área, abre como marcação antiga e é desenhado com a geometria de quando foi gravado. Linha incompleta ou desconhecida não derruba a lista.

<a id="erbl-rapida"></a>

### Entrada rápida de Range e Bearing

**Estado:** em vigor. Não muda a versão do plugin, que continua `1.0.11`. Não muda o rótulo **Radius (NM)** / **Raio (NM)** nem **True bearing (°)** / **Marcação verdadeira (°)**, nem a regra de ponto e vírgula da [1.0.5](#v105-decimais) e da [1.0.6](#v106-virgula).

**Pedido:** um fluxo curto para digitar o range e em seguida a marcação verdadeira da ERBL.

- O botão **New ERBL** (**Nova ERBL**) fica no painel. Ao clicar, a EBL e o VRM ficam ligados, se ainda não estavam, e o foco vai para o campo **Radius (NM)**, com o conteúdo inteiro selecionado, pronto para digitar por cima do valor anterior.
- `Enter` ou `Tab` nesse campo aplica o número (`.` e `,` continuam o mesmo separador) e passa o foco para **True bearing (°)**, também com o conteúdo selecionado.
- `Enter` na marcação verdadeira aplica o valor e a carta atualiza na hora.
- `Enter` e `Tab` são tratados no `wxEVT_CHAR_HOOK` do campo, para o diálogo não engolir a tecla no Windows (MSW), no Linux (GTK) nem no Android (`wxQt`).

<a id="linux-fase1"></a>

### Linux, fase 1 — tarball do Plugin Manager

**Estado:** em vigor. Não muda a versão do plugin, que continua `1.0.11`, nem o desenho, o arraste, o snap, a trava, o CENT, o menu, os números, o ícone ERBL nem as marcações gravadas. O `metadata.xml` do Windows continua em Windows-1252, como na [1.0.1](#v101-win32). O catálogo `share/locale/<idioma>/LC_MESSAGES/` ao lado de `lib/opencpn/libnavtools_pi.so` continua o da [1.0.9](#v109-i18n).

**1.0.19:** o tarball leva também os 10 ícones de modo em `share/opencpn/plugins/navtools_pi/data/icons/`, e `cmake/check_linux_tarball.py` exige os 10, cada um um SVG. Ver [1.0.19, botões de modo](#v1019-modos).

**Pedido:** deixar os tarballs Linux prontos para instalação direta em **Opções → Plugins → Importar plugin**, no Ubuntu nativo e no Flatpak.

- `NAVTOOLS_TARGET`, `NAVTOOLS_TARGET_VERSION` e `NAVTOOLS_TARGET_ARCH` são variáveis CMake. O padrão do Ubuntu nativo é `ubuntu-x86_64` / `24.04` / `x86_64`. O OpenCPN 5.12.4 grava `PKG_TARGET` como `ubuntu-` mais a arquitetura; o infixo `-wx32` só é acrescentado no Ubuntu 22.04, e um metadata `ubuntu-wx32-x86_64` seria recusado na importação do 24.04. O build Flatpak sobrescreve o trio.
- O `metadata.xml` do tarball Linux sai em UTF-8, a partir de `cmake/metadata.xml.in`, com `target`, `target-version`, `target-arch` e a `tarball-url` do arquivo real na release `latest`.
- O tarball leva `lib/opencpn/libnavtools_pi.so`, os três SVG da barra em `share/opencpn/plugins/navtools_pi/data/` e os `.mo` de `pt_BR` e `pt`.
- O nome é `navtools_pi-<versão>_<alvo>-<versão-do-alvo>-<arquitetura>.tar.gz`.
- `cmake/check_linux_tarball.py` confere o metadata UTF-8, o `.so` com `create_pi` e `destroy_pi`, os três SVG e os dois catálogos.
- O job **Testes e plugin .so** compila, testa, empacota e valida o tarball Ubuntu e o sobe como artefato. O job **DLL Win32 e testes** não muda de nome nem de binário.
- O Flatpak é compilado dentro do `org.opencpn.OpenCPN` do Flathub, na runtime `org.freedesktop.Platform` **25.08** (o app publicado é o OpenCPN 5.14.2). O alvo é `flatpak-x86_64` / `25.08` / `x86_64`. A runtime 24.08 era a do OpenCPN 5.12; o Plugin Manager compara a versão major e recusa um tarball 24.08 nesse app. O `.so` liga em `libwx_gtk3u_core-3.2.so.0` e `libwx_baseu-3.2.so.0`, as bibliotecas desse OpenCPN. O job valida o tarball e o sobe como artefato.
- A release `latest` e as tags `v*` publicam os dois tarballs Linux junto com `navtools_pi.dll` e o tarball Windows. Em pull request a release não muda. A limpeza da `latest` continua a do [PR #5](#pr5-latest), agora com os arquivos Linux no conjunto que permanece. O [suporte Android](#android-fase2) acrescenta o tarball `android-arm64` a esse mesmo conjunto.

<a id="android-fase2"></a>

### Android, fase 2 — tablet e celular

**Estado:** em vigor. Não muda a versão do plugin, que continua `1.0.11`. Não muda o desenho desktop (OpenGL de compatibilidade e DC), o arraste, o snap, a trava, o CENT, o menu de contexto, os números, o ícone ERBL, as marcações gravadas no desktop, nem os tarballs Windows, Ubuntu e Flatpak. O gerenciador das marcações continua abrindo para o lado no desktop, como nas [marcações gravadas](#lapis).

**1.0.19:** o tarball `android-arm64` leva os 10 ícones de modo, como os tarballs Linux. Ver [1.0.19, botões de modo](#v1019-modos).

**Pedido:** suporte ao Android (tablet e celular) para o plugin, com overlay em OpenGL ES 2, painel utilizável no toque e em tela estreita, e tarball oficial `android-arm64`.

- O OpenCPN no Android desenha com OpenGL ES 2 (`ocpnUSE_GLES`, `USE_ANDROID_GLES2`, `__OCPN__ANDROID__`). Nesse alvo não há `glBegin`/`glEnd`, `GL_QUADS`, pilha de atributos ou de matrizes, `glOrtho` nem `GL_CLAMP`. `DrawOverlayGL` e `DrawPencilGL` passam a shaders e `glDrawArrays`: linha sólida, recíproca tracejada (os pedaços já vêm partidos), halo, arcos de 15°, círculo geodésico e a textura dos rótulos com `GL_CLAMP_TO_EDGE`. A orientação dos rótulos continua a da [1.0.2](#v102-rotulos). O desktop permanece no OpenGL de compatibilidade e no DC.
- Em `__OCPN__ANDROID__` e `__WXQT__`, o `NavToolsPanel` não usa `wxFRAME_TOOL_WINDOW`. A janela respeita a área útil do display e rola se o conteúdo for mais alto que a tela. No desktop a tool window e o tamanho gravado continuam os de antes.
- A seção de marcações salvas, nesse mesmo alvo, abre ao lado quando a largura da tela comporta a coluna dos controles e a seção. Se não couber, empilha abaixo. No desktop continua só ao lado.
- **Centralizar ERBL aqui** no Android não depende do botão direito. O painel tem esse botão: armado, o próximo toque na carta põe a régua (EBL) e o compasso (VRM) nesse ponto, passa de **CENT** para **OFF CENT** e abre o diálogo nesse ponto, o mesmo efeito do menu da [1.0.11](#v111-menu). O menu de contexto do desktop permanece. O botão não aparece no desktop.
- O build é cross-compilado para `arm64-v8a`, API 21, com o NDK e as bibliotecas oficiais do OpenCPN Android (`wxQt` estático e `libgorp.so` da API 1.18, de `bdbcat/OCPNAndroidCommon`), ligando `GLESv2` e `EGL`.
- O tarball do Plugin Manager é `navtools_pi-<versão>_android-arm64-16-arm64.tar.gz`. O `metadata.xml` sai em UTF-8, com `target=android-arm64`, `target-version=16` e `target-arch=arm64`. Dentro: `lib/opencpn/libnavtools_pi.so` (ELF aarch64, exporta `create_pi` e `destroy_pi`), os três SVG em `share/opencpn/plugins/navtools_pi/data/` e os `.mo` de `pt_BR` e `pt`.
- A validação de tarball confere também o ELF aarch64. O job **Tarball Android arm64** compila, valida e sobe o artefato. Os jobs **DLL Win32 e testes**, **Testes e plugin .so** e **Tarball Flatpak** continuam. A release `latest` e as tags `v*` publicam o tarball Android junto com Windows e Linux. Em pull request a release não muda.
- A instalação no Android é **Opções → Plugins → Importar plugin**. No OpenCPN 5.14 Android, se os botões de importação não aparecerem, `CatalogExpert=1` em `opencpn.conf` os mostra.
- **Correção de defeito, não modificação** (relatada pelo Linus em 2026-12-07): ativar o plugin no OpenCPN 5.14.2 Android fechava o OpenCPN. O item **Center ERBL here** era criado em `Init()` com pai nulo, e o `wxMenuItem` do `wxQt` 3.1.0 cria o `QAction` com `parent->GetHandle()`. O item passa a ter um `wxMenu` como pai, que vive enquanto o processo viver. Texto e efeito do menu não mudam. A versão sobe para `1.0.12`, para o Plugin Manager tratar o pacote corrigido como atualização. `tests/test_menu_parent.py` falha se algum `wxMenuItem` voltar a ter pai nulo, e roda no CI antes do build Android.

<a id="android-apresentacao"></a>

### Android, apresentação — celular e tablet

**Estado:** em vigor. Versão `1.0.13`; toque corrigido na `1.0.14`, na `1.0.15`, na `1.0.16`, na `1.0.17` e na `1.0.18`. Não muda o desktop (Windows, Ubuntu, Flatpak): lá a escala é 1 e os caminhos de desenho, de toque e do painel são os de antes. Não muda o que as ferramentas fazem. Amplia a [Android, fase 2](#android-fase2) quanto ao lugar e ao tamanho do painel.

**1.0.19:** o filtro de toque (rajada, clique sem toque, redesenho forçado, log `navtools touch`) vale para os botões de modo, que ocupam o lugar das caixas de marcar desses modos; o botão tem pelo menos a altura de um botão de dedo. Ver [1.0.19, botões de modo](#v1019-modos).

**Pedido** (Linus, 2026-12-07, com captura do SM-S938B): "We need to improve the presentation on android", com painel embaixo na largura toda, celular em retrato e paisagem e também tablet (sem teste em tablet por enquanto).

- Escala da tela: no Android, os tamanhos em pixel pensados para o desktop a 96 dpi são multiplicados pela densidade da tela, calculada pela largura em pixels e pela largura física que o OpenCPN mede (`PlugInGetDisplaySizeMM`). No SM-S938B fica perto de 4,7. Se a densidade não for plausível na largura atual, usa o lado menor da tela.
- Painel: largura toda da carta, preso embaixo, com no máximo metade da altura e pelo menos uma altura mínima. O conteúdo rola. Os rótulos das caixas de marcar quebram linha, e tocar no texto também marca a caixa. O botão **Close** (**Fechar**) no topo fecha o painel, porque a janela do Android não tem barra de título.
- Rótulos da carta: a caixinha mede a tinta que o texto realmente ocupa, para o texto não sair cortado; folga, deslocamentos e a separação entre o rótulo da régua (EBL) e o do compasso (VRM) seguem a escala, para não se sobreporem.
- Traços, cruz do centro, marcações a lápis e retângulo de seleção seguem a escala. As tolerâncias do dedo (pegar a linha, o círculo e o centro, o snap, o arraste da seleção e o hover das marcações) também. O clique de seleção mede 2 cm de raio na tela do aparelho.
- **Toque, 1.0.14** (teste do Linus no SM-S938B, 2026-12-07: "impossible to scroll", linha e círculo difíceis de pegar, botões, caixas e campos sem resposta): no Android o plugin não captura mais o mouse (`CaptureMouse`), nem na carta nem nos botões CENT/OFF CENT, porque uma captura presa do `wxQt` 3.1.0 tira os toques do painel. O painel rola com o dedo (`QScroller`) e se redesenha ao rolar. Caixas de marcar com 5 mm, botões com 9 mm de altura e barra de rolagem com 4 mm. Nos campos de marcação e raio, botões **−** e **+** no lugar das setas, campo de 18 mm e teclado numérico ao tocar; **New ERBL** abre o teclado no raio. A linha e o círculo pegam a até 4,5 mm do dedo e a cruz a até 6 mm; o snap usa 5 mm e o arraste de seleção 3 mm. As primeiras entradas de toque, o tamanho da tela e o lugar do painel vão para o `opencpn.log` (linhas `navtools touch` e `navtools panel`), para diagnóstico.
- **Toque, 1.0.15** (log do Linus no SM-S938B, 2026-12-07: os toques já chegavam e os botões disparavam, mas o painel não rolava com o dedo e tocar no texto das caixas não marcava): o painel acompanha o dedo pelo próprio plugin (o `QScroller` não pegava o gesto no `wxQt` 3.1.0 e saiu). Um toque curto continua sendo toque; um botão ou caixa solto ao fim de um arrasto não dispara. O toque na linha de uma caixa de marcar, fora da caixa, a marca ou desmarca (o texto do `wxQt` não recebe o toque). As leituras abaixo dos campos (`000.0° / 180.0°`, `2 NM`) aparecem inteiras: no `wxQt` elas ficavam com a largura do texto vazio e mostravam só o primeiro caractere. O log nomeia o botão tocado e o estado da caixa.
- **Toque, 1.0.16** (log do Linus no SM-S938B, 2026-12-07): no painel o toque chega como rajada de cliques (a mesma caixa mudou quatro vezes em 0,54 s) e sem o movimento do dedo. Só o primeiro clique de cada botão ou caixa numa rajada vale (janela de 0,45 s; a caixa repetida volta ao valor anterior). Uma barra fixa no alto do painel traz **▲** e **▼**, que rolam quase uma tela por toque, e **Close** (**Fechar**), sempre à vista. A barra de rolagem tem 8 mm e o passo volta ao normal. Tocar no texto de uma caixa a marca pelo próprio texto tocado, não pela posição na tela. Sai o arrasto da 1.0.15, que nunca recebia o movimento. O log conta se algum movimento do dedo chega ao painel.
- **Arrastar na carta, 1.0.16** (relato do Linus, 2026-12-07: "dragging the line and circle works for a moment, then everything including the chart moves together"): no Android o OpenCPN arrasta e dá zoom na carta por eventos de gesto do seu `wxQt` (`wxEVT_QT_PANGESTURE` e `wxEVT_QT_PINCHGESTURE`), que não passam pelo `MouseEventHook`. Enquanto o plugin arrasta a régua, o compasso, a cruz ou a seleção, esses eventos são descartados; fora disso a carta arrasta e dá zoom como antes. O log registra cada bloqueio (`navtools gesture`).
- **Toque, 1.0.17** (teste e log do Linus no SM-S938B, 2026-12-07: "At first the checkbox worked. But then I had to click the ERBL icon to disable and enable it again and it would be altered. The same with the scrolling."): no Android o painel não se redesenhava depois de uma mudança até ser escondido e mostrado de novo. Depois de cada clique que vale e de cada rolagem, o painel se redesenha pelo wx e pelo Qt e anda 1 pixel e volta, o que faz o Android recompor a janela. Um toque ao lado do quadrado da caixa de marcar, ou que escorrega antes de soltar, chegava à caixa sem marcá-la: se o press e o release foram na mesma caixa e o clique não veio, o painel marca a caixa. A janela das repetições cai de 0,45 s para 0,35 s, porque dois toques de propósito no mesmo botão a 0,42 s um do outro contavam como um. O log registra cada redesenho e cada caixa marcada pelo painel.
- **Toque, 1.0.18** (gravação da tela e relato do Linus no SM-S938B, 2026-12-07: depois de **Center ERBL here** ou **Save marking** e de tocar na carta, o botão continuava em "Tap the chart" ou "Cancel selection" e precisava de dois toques; **Show markings** muito apertado; o ✓ do teclado em True bearing não fechava o teclado): o painel também se redesenha quando a mudança vem da carta (botões que voltam ao normal, marcação e raio depois de um arrasto, caixas marcadas pelo plugin, lista de marcações depois de salvar, renomear ou apagar, teclado que abre ou fecha); mudanças seguidas, como num arrasto, redesenham no máximo a cada 0,15 s. No Android as marcações salvas ficam na mesma rolagem do painel, abaixo dos controles, com o texto na largura do painel e os botões **Center chart**, **Edit** e **Delete** em tamanho de dedo; ao mostrar, o painel rola até elas. Os botões cujo rótulo muda têm a largura do rótulo mais longo ("Cancel selection" não sai mais cortado). O ✓ em True bearing aplica o valor e fecha o teclado; em Radius continua passando para True bearing. Um clique só vale se o toque chegou ao próprio controle antes (a rajada traz cliques sem toque). O `opencpn.log` nomeia cada controle, registra rolagem, marcação e raio a cada redesenho, teclado, abrir e fechar do painel e marcações, e o começo e o fim de cada arrasto na carta com o total de gestos de pan bloqueados, até 2000 linhas.

<a id="v1019-modos"></a>

### 1.0.19 — botões de modo com ícone no painel (PR #32)

**Estado:** em vigor. A versão passa de `1.0.18` para `1.0.19`. Muda o controle de [acoplar](#v103-acoplar), [snap](#v103-snap), [trava](#v103-trava), [arraste](#v105-arraste) e [CENT](#v107-cent), não o que cada modo faz, a gravação nem as teclas. Substitui o desenho em código da [1.0.8](#v108-icones).

**Pedido** (Linus, 2026-12-08): "the Ferramentas náuticas panel shows the mode icons from repo/data/icons/ (snap, lock, together, adjust, cent; _on/_off each). Each icon shows the stored mode, and one tap switches it." E: "Buttons should have rounded corners. buttons should have a subtitle describing with max 10 characters in which mode it is in". Autorização das mudanças nos itens em vigor, 2026-12-08: "approve the plan and authorize the 11 core function changes".

- Cinco botões numa grade de 3 colunas (3 + 2): **Snap**, **Lock**, **Together**, **Adjust** e **CENT**, todos do mesmo tamanho. Em cada um, o ícone `<modo>_on` ou `<modo>_off` de `data/icons/` enche a moldura de cantos arredondados desenhada pelo plugin, até a borda, com os cantos do ícone cortados na mesma curva (`RoundedSquareAlpha`, alfa transparente fora), e a legenda fica embaixo da moldura, no mesmo controle. A moldura tem 48 DIP no desktop e o lado do botão de toque (9 mm) no Android. Pedido no teste (2026-12-08): "on desktop the buttons are different sizes. standardize them so the icons are larger", "On the phone the icons are small also", "the icon should occupy the whole button frame, and the text should go under it", "I don't want the square corners inside the rounded ones - I want them clipped round.".
- Legendas, no máximo 10 caracteres nos dois idiomas (`tests/test_i18n.py` confere): Snap / Free (Grudado / Solto), Locked / Unlocked (Travado / Destravado), Together / Separate (Juntos / Separados), Adjust / Move (Ajustar / Mover), CENT / OFF CENT (sem tradução).
- Um toque ou clique (ou Espaço / Enter com o foco no botão) troca o modo. Together, Snap e Adjust continuam gravados; Lock não; o diálogo abre em **OFF CENT**.
- As checkboxes desses quatro modos e os dois botões **CENT** / **OFF CENT** saem. O texto antigo de cada checkbox fica na dica e no nome do controle.
- Com `Shift`, `Ctrl` ou `Alt` presos (só desktop), o botão **Snap**, **Lock** ou **Adjust** mostra o modo em vigor (`snap_on`, `lock_on`, `adjust_on`) até soltar; o valor gravado não muda. As teclas vêm do `KeyboardEventHook`, que continua devolvendo a tecla à carta, e do `MouseEventHook`; um soltar perdido se corrige no próximo movimento do mouse na carta ou nos botões.
- Ao fim dos 10 minutos da trava, o botão vira `lock_off` / **Unlocked** sem tocar no painel; no Android, com o redesenho forçado.
- Os 10 SVG vão nos tarballs Win32 (`plugins/navtools_pi/data/icons/`), Ubuntu, Flatpak e Android (`share/opencpn/plugins/navtools_pi/data/icons/`); `_template.svg` e o README ficam fora. `cmake/check_win_tarball.py` e `cmake/check_linux_tarball.py` exigem os 10. O plugin acha a pasta por `GetPluginDataDir` e desenha cada SVG com `GetBitmapFromSVGFile`; sem o arquivo, a moldura fica vazia, a legenda continua e o plugin registra a falta no `opencpn.log`.

<a id="catalogo"></a>

### Catálogo de plugins próprio (PR #24)

**Estado:** em vigor em parte. O catálogo neste repositório (release `catalog`, `ci/make_catalog.py`, job `catalog`) foi substituído pelo [catálogo compartilhado](#catalogo-compartilhado). Continuam em vigor: nomes de tarball únicos, versão e pré-release `pr-<N>` dos builds de PR, PR de fork sem publicação e só a `main` e as tags `v*` publicando na `latest`. Não muda a versão do plugin, que continua `1.0.12`, nem o código C++. Altera, com autorização expressa do Linus no planejamento (2026-12-07, "Approve all"), a [1.0.0, release](#v100-release) e a [1.0.1](#v101-win32), como indicado nelas. A limpeza da `latest` do [PR #5](#pr5-latest) não muda.

**Pedido:** "Can I make my own catalog and point to my GitHub plugin repo?", e depois "I want to test PRs also" e "the catalog should be the same catalog, so I dont have to connect my phone through USB to update files". No Android o **Importar plugin** só enxerga a pasta do próprio app, então o tarball em Downloads não serve.

- Um único catálogo `ocpn-plugins.xml`, UTF-8, na release `catalog`: `https://github.com/linuzz/rullercompass_pi/releases/download/catalog/ocpn-plugins.xml`. No OpenCPN: **Opções → Plugins → Configurações…** → **custom**, colar a URL, **Concluído**, **Atualizar catálogo de plugins: custom**, **Instalar**. Desktop e Android; no Windows, **Configurações…** pede `CatalogExpert=1` em `[PlugIns]` do `opencpn.ini`.
- Uma entrada `<plugin version="1">` por alvo (Win32, Ubuntu, Flatpak, Android arm64), copiada do `metadata.xml` do próprio tarball, com `<target-checksum>sha256:…</target-checksum>`. O metadata Win32 em Windows-1252 é convertido para UTF-8 no catálogo.
- O catálogo lista o build da `main` e os builds de cada PR aberto deste repositório. Um build de PR tem a versão `<X.Y.Z>+pr<N>.<run>` e os tarballs na pré-release `pr-<N>`. Fechar ou fazer merge do PR apaga `pr-<N>` e tira as entradas do catálogo. PR de fork não publica.
- Cada build tem nome de tarball único, porque o OpenCPN guarda tarballs em cache pelo nome: `navtools_pi-<X.Y.Z>.b<run>_…` na `main`, `navtools_pi-<X.Y.Z>.pr<N>.<run>_…` num PR. Tags `v*` mantêm o nome sem sufixo. Não há `+` em nome de arquivo.
- O catálogo é refeito do zero a cada execução (`ci/make_catalog.py`), com os tarballs da `latest` e das `pr-<N>` de PRs abertos. Um escritor por vez (grupo de concorrência `catalog`); se o GitHub cancelar uma execução pendente, a seguinte inclui tudo. Se um build falha, o catálogo anterior fica.
- Só a `main` (e as tags `v*`) publicam na `latest`. Um disparo manual em outro branch compila mas não troca a `latest`.
- Enquanto o catálogo personalizado está ativo, os plugins oficiais somem da lista até voltar ao catálogo **master**. Escolher entre a `main` e um PR é pelo seletor de versão do Plugin Manager; um PR com a mesma versão da `main` aparece como **Reinstalar**.

<a id="catalogo-compartilhado"></a>

### Catálogo de plugins compartilhado (opencpn-plugin-catalog, ciclo 001)

**Estado:** em vigor. Não muda a versão do plugin nem o código C++. Substitui o catálogo próprio do [PR #24](#catalogo); os jobs `release` e `pr-release` não mudam.

**Pedido** (Linus, ciclo 003 do rullercompass_pi): "maybe we can create an independent repo to manage it across different repos plugins." Autorização para retirar o catálogo próprio (2026-12-10): "you can proceed up until task 11" e "you have my approval to push and to merg these PRs".

- Um só catálogo para os plugins do linuzz, no repositório `linuzz/opencpn-plugin-catalog`: `https://github.com/linuzz/opencpn-plugin-catalog/releases/download/catalog/ocpn-plugins.xml`. A configuração no OpenCPN é a mesma do catálogo próprio, com a URL nova.
- Depois de `release` e `pr-release`, o job `notify-catalog` envia `repository_dispatch` (`plugin-released`) ao catálogo com o segredo `CATALOG_DISPATCH_TOKEN`. Sem o segredo, ou com falha no envio, o job só avisa e o build continua verde; a execução diária do catálogo pega o build.
- O job `pr-cleanup` apaga as pré-releases `pr-<N>` de PRs que não estão abertos (o token do catálogo não escreve aqui). O catálogo já ignora esses builds.
- Saem deste repositório: o job `catalog`, `ci/make_catalog.py`, `tests/test_make_catalog.py`, as chamadas dele no CI e no `CMakeLists.txt`, e a release `catalog`.

<a id="este-log"></a>

### Manutenção deste log

**Estado:** em vigor. Pedido expresso do Linus, registrado neste arquivo. Não altera o código C++ nem a versão do plugin.

**Pedido:**

- Este log fica na raiz do repositório (`FEATURES_LOG.md`) e registra, de forma permanente, as funcionalidades que o Linus pediu expressamente.
- Nenhuma funcionalidade listada pode ser modificada ou removida sem pedido expresso dele para modificá-la ou retirá-la.
- Toda funcionalidade nova, alteração ou remoção pedida expressamente por ele entra neste log no mesmo pull request.
- Quem for alterar o repositório lê este arquivo antes da alteração. As instruções dessa obrigação estão em `AGENTS.md` e em `.cursor/rules/features-log.mdc`. Essas instruções fazem parte deste pedido e não podem ser afrouxadas sem pedido expresso do Linus.

<a id="este-log-mapa"></a>

### Leitura pelo mapa

**Estado:** em vigor. Pedido expresso do Linus em 2026-12-08, que autorizou mudar a entrada [Manutenção deste log](#este-log), `AGENTS.md` e `.cursor/rules/features-log.mdc` para a leitura pelo mapa: "Yes, authorize all 3". Substitui só a frase de [Manutenção deste log](#este-log) que manda ler este arquivo antes da alteração; o resto daquela entrada continua em vigor. Não altera o código C++ nem a versão do plugin.

**Pedido:**

- `FEATURES_MAP.md`, na raiz do repositório, é o mapa deste log: uma linha por item em vigor, com link para a seção correspondente aqui.
- Quem for alterar o repositório lê por inteiro o mapa e a [Regra](#regra) deste log, e lê aqui a seção completa de cada item que a alteração toca.
- Quando um item entra, muda ou sai, o mapa, o índice "O que continua em vigor" e a seção deste log são atualizados no mesmo pull request.
- As instruções dessa obrigação estão em `AGENTS.md` e em `.cursor/rules/features-log.mdc`. Essas instruções, e o mapa, fazem parte deste pedido e não podem ser afrouxadas sem pedido expresso do Linus.
