# NavTools (`navtools_pi`)

Plugin do [OpenCPN](https://opencpn.org) com duas ferramentas clássicas desenhadas
sobre a carta, em modo simples: uma régua paralela e um compasso náutico ativos
por vez.

O alvo de uso a bordo é o **Windows x64**, com OpenCPN 5.8, 5.10 ou 5.12
(API de plugin 1.18 ou mais nova). O mesmo código também compila no Linux.

## Download

O download mais fácil do Windows x64 está na aba
[Releases](https://github.com/linuzz/rullercompass_pi/releases).

Cada release anexa `navtools_pi.dll` e o pacote `navtools_pi-*.tar.gz`
que o Plugin Manager do OpenCPN importa.

- **Latest Windows x64 build** (tag `latest`): a DLL e o `.tar.gz` mais
  recentes da `main`. Cada push na `main`, e cada disparo manual do
  workflow, substitui esses arquivos pela compilação nova.
- Tags `v*` (por exemplo `v1.0.0`): a release com o nome da tag, com os
  binários daquela versão.

Nos pull requests o workflow só guarda o artefato do Actions. A release
não muda.

## O que aparece na carta

**Régua paralela.** Uma reta na marcação verdadeira escolhida, de `0,0°` a
`359,9°`. `000°` é o norte e o sentido é horário, como na rosa dos ventos.
O rótulo mostra a marcação e a recíproca, por exemplo `045.0° / 225.0°`.
A linha é uma loxodromia: na carta de Mercator ela continua reta e com a
mesma marcação. A âncora fica em latitude e longitude, então a régua
acompanha o pan e o zoom.

**Compasso náutico.** Um círculo cujo raio é uma distância geodésica em
milhas náuticas (`0,01` a `9999`, por exemplo `0,5`, `2,5` ou `10`). O
círculo é calculado na esfera em que 1 minuto de latitude vale 1 NM e só
depois projetado para a tela com `GetCanvasPixLL`, ponto a ponto. Por isso
o raio permanece o mesmo em qualquer latitude e em qualquer zoom. No centro
há uma cruz para arrastar; um raio aponta o norte verdadeiro e o rótulo
mostra o valor, por exemplo `2.5 NM`.

As duas podem ficar ligadas ao mesmo tempo. Continua havendo só uma de cada.

## Como usar

1. Instale e ative o plugin (veja abaixo) e reinicie o OpenCPN se o botão
   não aparecer.
2. Na barra de ferramentas, abra **Ferramentas náuticas**.
3. Marque **Régua paralela**, escolha a marcação e, se quiser, **Centralizar**
   para pôr a linha no meio da carta visível.
4. Marque **Compasso náutico**, escolha o raio em NM e centralize da mesma forma.
5. Para mover: clique perto da linha (cerca de 8 pixels), na cruz do centro
   ou na circunferência, e arraste. A marcação e o raio não mudam.
6. Um clique fora da ferramenta, o botão do meio e a roda do mouse continuam
   com o pan e o zoom normais da carta.

O painel, a marcação, o raio, as âncoras e a posição da janela são gravados
no `wxFileConfig` do OpenCPN, em `/PlugIns/navtools_pi`.

Há desenho para os dois modos gráficos do OpenCPN no Windows: OpenGL
(`RenderGLOverlay` / `RenderGLOverlayMultiCanvas`) e DC
(`RenderOverlay` / `RenderOverlayMultiCanvas`). Desligar o OpenGL nas
opções de exibição não esconde as ferramentas. As cores acompanham o
esquema dia, crepúsculo e noite.

A marcação é **verdadeira**. O plugin não aplica declinação magnética.

## Estrutura

```
src/core/            geometria sem wxWidgets nem OpenCPN
tests/test_geometry.cpp
src/navtools_pi.*    plugin, painel, mouse e configuração
src/overlay_draw.*   desenho DC e OpenGL
libs/opencpn-api/    ocpn_plugin.h oficial da API 1.18 e opencpn.lib x64
data/toolbar.svg
cmake/metadata.xml.in
.github/workflows/build-windows.yml
```

A geometria testável cobre normalização de marcações, loxodromia, círculo
geodésico em NM, recorte da reta na tela, quebra na antimeridiana, hit-test
do arraste e a projeção de Mercator usada para conferir o ângulo da régua.
No OpenCPN, quem projeta de verdade é `GetCanvasPixLL` / `GetCanvasLLPix`.

## Compilar e testar no Linux

```bash
sudo apt install build-essential cmake pkg-config \
  libwxgtk3.2-dev libgl1-mesa-dev libglu1-mesa-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

O teste é `build/navtools_tests`. O plugin sai em `build/libnavtools_pi.so`.
Os símbolos da API (`GetCanvasPixLL`, construtores de `opencpn_plugin_118`,
…) ficam indefinidos de propósito e são resolvidos quando o OpenCPN carrega
o `.so`. Para só a geometria, use `-DNAVTOOLS_BUILD_PLUGIN=OFF`.

## Compilar a DLL no Windows x64

Pré-requisitos:

- Visual Studio 2022, gerador **x64** (toolset MSVC v143, runtime `/MD`).
- CMake 3.16 ou mais novo.
- Windows SDK, pelo OpenGL.
- **wxWidgets 3.2.x compartilhado, Unicode, `vc14x_x64_dll`**. A série 3.2 é
  compatível entre si. O workflow usa os binários oficiais 3.2.6
  (`wxMSW-3.2.6_vc14x_x64_Dev.7z` e `wxWidgets-3.2.6-headers.7z`).
- Não use wx estático nem `/MT`. A DLL tem de conversar com as
  `wxmsw32u_*.dll` que acompanham o OpenCPN.

A importação dos símbolos do OpenCPN já está em
`libs/opencpn-api/msvc-wx33-x64/opencpn.lib` (API 1.18 oficial; o nome da
pasta é o do [opencpn-libs](https://github.com/OpenCPN/opencpn-libs) para
o build x64). Ela liga contra `opencpn.exe`. O código do plugin é compilado
com os headers do wxWidgets 3.2, não com wx 3.3.

No prompt x64 do Visual Studio, com `WXWIN` apontando para a árvore extraída
(onde existem `include\wx\wx.h` e `lib\vc14x_x64_dll\mswu\wx\setup.h`):

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 ^
  -DwxWidgets_ROOT_DIR=%WXWIN% ^
  -DwxWidgets_LIB_DIR=%WXWIN%\lib\vc14x_x64_dll ^
  -DwxWidgets_CONFIGURATION=mswu
cmake --build build --config Release --target navtools_tests
build\Release\navtools_tests.exe
cmake --build build --config Release --target package_plugin
```

Saídas:

- `build\Release\navtools_pi.dll`
- `build\navtools_pi-1.0.0_msvc-wx32-10-x86_64.tar.gz`
- `build\metadata.xml`

O GitHub Actions (`.github/workflows/build-windows.yml`) faz esse build no
`windows-2022`, com o Visual Studio 2022, roda os testes e publica a DLL e o
tarball como artefato do Actions. Em push na `main`, em tags `v*` e no
disparo manual, os mesmos arquivos vão para a aba
[Releases](https://github.com/linuzz/rullercompass_pi/releases): a tag `v*`
vira uma release com esse nome, e a `main` (ou o disparo manual) atualiza a
release contínua **Latest Windows x64 build** (tag `latest`), sobrescrevendo
os assets. Em pull request a release não é alterada.
O mesmo workflow também compila o `.so` e os testes no Ubuntu 24.04.

Um OpenCPN **32 bits** não carrega esta DLL. O instalador atual do OpenCPN
5.10 e 5.12 para Windows é 64 bits. O 5.8 oficial em muitos barcos ainda é
32 bits: nesse caso é preciso o OpenCPN x64.

## Instalar no OpenCPN (Windows)

Baixe o `.tar.gz` na aba
[Releases](https://github.com/linuzz/rullercompass_pi/releases).
Pelo Plugin Manager, que é o caminho previsto para o tarball:

1. Abra **Opções → Plugins → Importar plugin**.
2. Escolha `navtools_pi-1.0.0_msvc-wx32-10-x86_64.tar.gz`.
3. Ative **NavTools** na lista e reinicie o OpenCPN.
4. Use o botão da barra para abrir o painel.

O metadata dentro do tarball declara API `1.18`, alvo `msvc-wx32`,
versão de alvo `10` e arquitetura `x86_64`. Se o gerenciador recusar o
pacote como incompatível, o OpenCPN instalado não é essa combinação
(em geral por ser 32 bits ou anterior à API 1.18).

Instalação manual, se preferir: copie `navtools_pi.dll` para a pasta
`plugins` do OpenCPN (a do usuário, em
`%LOCALAPPDATA%\opencpn\plugins\`, ou a pasta `plugins` da instalação)
e reinicie. O botão da barra usa um SVG gravado na pasta temporária na
inicialização; o ícone da lista de plugins está embutido na DLL.

No Linux, para uma prova de carga local, copie `libnavtools_pi.so` para
`~/.local/lib/opencpn/`. Isso só funciona se esse OpenCPN tiver sido
compilado contra o mesmo wxWidgets 3.2 do sistema.

## Limitações

- Terra esférica, com 1' de latitude = 1 NM. A diferença para o elipsoide
  WGS84 fica na casa dos metros por milha, irrelevante para um compasso de
  carta. Não é um cálculo de Vincenty.
- Perto dos polos e ao cruzar a antimeridiana o círculo é partido, para a
  projeção não riscar a carta de um lado ao outro.
- Em tela dividida, o arraste usa a carta que está com o foco.
- O desenho OpenGL usa o perfil de compatibilidade (funções `glBegin`),
  que é o contexto com que o OpenCPN 5.8–5.12 chama o overlay.

## Licença

GPL-2.0-or-later, a mesma do OpenCPN. Veja `LICENSE`. O header
`libs/opencpn-api/ocpn_plugin.h` e o `opencpn.lib` vêm do projeto OpenCPN.
