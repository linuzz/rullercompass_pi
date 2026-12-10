# NavTools (`navtools_pi`)

Plugin do [OpenCPN](https://opencpn.org) com duas ferramentas clássicas desenhadas
sobre a carta, em modo simples: uma régua paralela e um compasso náutico ativos
por vez.

O alvo de uso a bordo no Windows é o **Win32** do instalador oficial do
OpenCPN 5.12.4 (`C:\Program Files (x86)\OpenCPN\`, wxWidgets 3.2.8,
`wxmsw32u_core_vc14x.dll`). A API de plugin é a 1.18. No Linux o mesmo
código gera os tarballs que o Plugin Manager importa: Ubuntu 24.04 nativo,
o Flatpak oficial e o Android arm64 (tablet e celular).

## Download

O download está na aba
[Releases](https://github.com/linuzz/rullercompass_pi/releases).

Cada release anexa a DLL Windows e os pacotes `.tar.gz` que o Plugin
Manager importa:

- `navtools_pi.dll` e `navtools_pi-*_msvc-wx32-10-x86.tar.gz` — Windows Win32
- `navtools_pi-*_ubuntu-x86_64-24.04-x86_64.tar.gz` — Ubuntu 24.04
- `navtools_pi-*_flatpak-x86_64-25.08-x86_64.tar.gz` — Flatpak
- `navtools_pi-*_android-arm64-16-arm64.tar.gz` — Android arm64

- **Latest Windows Win32 build** (tag `latest`): os binários mais recentes
  da `main`, Windows, Linux e Android. Cada push na `main`, e cada disparo manual do
  workflow na `main`, substitui esses arquivos pela compilação nova. O nome
  do tarball leva o número do build (`navtools_pi-1.0.12.b41_…`).
- Tags `v*` (por exemplo `v1.0.11`): a release com o nome da tag, com os
  binários daquela versão.
- `pr-<N>` (pré-release): os tarballs do pull request `N` deste repositório,
  para teste. Some quando o PR fecha. A `latest` não muda em pull request.

O catálogo de plugins fica num repositório próprio. Ver
[Instalar pelo catálogo de plugins](#instalar-pelo-catálogo-de-plugins).

## O que aparece na carta

**Régua paralela (EBL).** Uma reta na marcação verdadeira escolhida, de `0,0°` a
`359,9°`. No campo do painel, `233.5` e `233,5` são a mesma marcação:
ponto e vírgula são intercambiáveis, sem depender do idioma do Windows.
A vírgula entra mesmo com o número já formatado, sem selecionar o texto,
e colar `233,5` ou `0.23` substitui o campo.
`000°` é o norte e o sentido é horário, como na rosa dos ventos.
O rótulo mostra a marcação e a recíproca, por exemplo `045.0° / 225.0°`.
A linha é uma loxodromia: na carta de Mercator ela continua reta e com a
mesma marcação. A direção na tela sai dessa marcação, já com a rotação da
carta, e não de uma corda entre dois pixels. Por isso o ângulo não muda ao
dar zoom, mesmo longe da âncora. A âncora fica em latitude e longitude e é
projetada com `GetDoubleCanvasPixLL`, então a régua acompanha o pan e o zoom.

**Compasso náutico (VRM).** Um círculo cujo raio é uma distância geodésica em
milhas náuticas (`0,01` a `9999`, por exemplo `0,5`, `2.5` ou `10`).
`0,23` e `0.23` entram do mesmo jeito. O
círculo é calculado na esfera em que 1 minuto de latitude vale 1 NM e só
depois projetado para a tela com `GetDoubleCanvasPixLL`, ponto a ponto. Por isso
o raio permanece o mesmo em qualquer latitude e em qualquer zoom. No centro
há uma cruz para arrastar; um raio aponta o norte verdadeiro e o rótulo
mostra o valor, por exemplo `2.5 NM`.

As duas podem ficar ligadas ao mesmo tempo. Continua havendo só uma de cada.

**Juntas.** O painel tem a opção **Manter régua (EBL) e compasso (VRM) juntos**.
Marcada, a régua passa pelo centro do compasso: arrastar a linha, a
circunferência ou a cruz move os dois, e eles ficam no mesmo ponto
geográfico. A marcação verdadeira e o raio não mudam nesse arraste.
**Centralizar**, em qualquer um dos botões, põe os dois no centro da carta.
Desmarcada, cada um volta a se mover sozinho.

**Ajustar.** Por padrão, arrastar move. **Ajustar raio/ângulo ao arrastar
(ou Alt)** — ou segurar Alt — faz a circunferência mudar o raio e a linha
girar a marcação verdadeira em torno da âncora (o centro do compasso, quando
estão juntos). A cruz continua só movendo o centro. A opção fica gravada.

**Grudar.** Com os dois soltos, **Grudar na tangente/centro (ou Shift)** faz
a linha da régua grudar no centro ou numa tangente do compasso, e o compasso
(cruz ou circunferência) grudar na linha, sempre no encaixe mais próximo
(cerca de 16 pixels). O snap usa a mesma direção da reta desenhada.
Segurar Shift gruda só naquele arraste. A opção fica gravada.

**Travar na carta.** **Travar na carta (ou Ctrl)** deixa a régua e o compasso
desenhados, mas o clique atravessa os dois e chega no waypoint ou na rota que
estiver por baixo. Segurar Ctrl faz o mesmo enquanto a tecla está presa.
Marcado, solta sozinho depois de 10 minutos e não fica gravado entre sessões.

O texto da janela, dos botões, das dicas, do menu de contexto, da barra e das
descrições do plugin segue o idioma do OpenCPN. Em português (`pt_BR` ou
`pt`) a interface fica em português. Em inglês, e em qualquer idioma sem
tradução, fica em inglês. **EBL**, **VRM**, **ERBL**, **CENT**, **OFF CENT**,
**NM** e **°** não mudam, e o nome do plugin na lista continua **NavTools**.
Os números na
carta e nos campos formatados usam ponto decimal (`045.0°`, `2.5 NM`);
digitar ou colar vírgula continua valendo.

## Como usar

Os nomes abaixo são os do OpenCPN em português. Em inglês, a mesma janela
usa o texto de origem em inglês.

1. Instale e ative o plugin (veja abaixo) e reinicie o OpenCPN se o botão
   não aparecer.
2. Na barra de ferramentas, abra **Ferramentas náuticas**. O botão é o
   símbolo **ERBL**, no mesmo cinza dos ícones da barra. Selecionado, ele
   usa o fundo de destaque da barra. A linha e o círculo aparecem
   no centro da carta visível. Fechar a janela pelo X, ou soltar o botão da
   barra, esconde os dois e devolve o clique à carta. O botão acompanha a
   janela.
3. **CENT** fixa a linha e o círculo no próprio navio e acompanha o
   movimento. **OFF CENT** deixa os dois livres. A janela abre sempre em
   **OFF CENT**. Arrastar para mover, estando em **CENT**, passa sozinho
   para **OFF CENT**.
4. Com a janela aberta, **Régua paralela (EBL)** e **Compasso náutico (VRM)** ligam cada
   ferramenta. A marcação e o raio ficam nos campos. **Centralizar** põe a
   ferramenta pedida no meio da carta visível. Com os dois juntos, qualquer
   um dos botões centraliza os dois.
5. Para mover, arraste a linha da régua, a circunferência do compasso ou a
   cruz do centro (cerca de 8 pixels na linha e no anel). O ângulo e o raio
   ficam fixos. Na circunferência, o círculo acompanha o mouse sem saltar
   para baixo do ponteiro.
6. Para mudar a marcação, segure Alt e arraste a linha: ela gira em torno da
   âncora e o campo do painel acompanha. Para mudar o raio, segure Alt e
   arraste a circunferência. **Ajustar raio/ângulo ao arrastar (ou Alt)** faz
   o mesmo sem a tecla. A cruz continua só movendo o centro.
7. Marque **Manter régua (EBL) e compasso (VRM) juntos** para os dois dividirem o mesmo
   ponto. Arrastar um leva o outro. **Centralizar** em qualquer botão
   centraliza os dois. Desmarque para soltar.
8. Clique com o botão direito na carta e escolha **Centralizar ERBL aqui**
   (em inglês, **Center ERBL here**) para pôr a régua e o compasso naquele
   ponto, mesmo com os dois soltos. Se a janela estiver fechada, ela abre e
   o botão da barra fica ativo. Em **CENT**, o modo passa para **OFF CENT**.
   O ponto continua o do clique: abrir por esse item não troca a posição
   pelo centro da carta. Abrir pelo botão da barra, isso sim, centra os dois
   na carta visível. O centro é o do clique na carta, mesmo que o mouse se
   mova até o item do menu. Vale também com **Travar na carta** ou com Ctrl:
   o botão direito continua abrindo o menu da carta.
9. **Grudar na tangente/centro (ou Shift)** cola a linha no centro ou na
   tangente do compasso, e o compasso na linha, quando o arraste está movendo.
   Shift faz o mesmo sem gravar.
10. **Travar na carta (ou Ctrl)** deixa o clique passar para os objetos da
    carta. Ctrl trava só enquanto está preso. O checkbox solta sozinho em
    10 minutos e não é gravado.
11. Um clique fora da ferramenta, o botão do meio e a roda do mouse continuam
    com o pan e o zoom normais da carta.

O painel, a marcação, o raio, as âncoras, manter os dois juntos, grudar,
ajustar raio/ângulo ao arrastar e a posição da janela são gravados no
`wxFileConfig` do OpenCPN, em `/PlugIns/navtools_pi`. Travar na carta não é
gravado.

Há desenho para os dois modos gráficos do OpenCPN no Windows: OpenGL
(`RenderGLOverlay` / `RenderGLOverlayMultiCanvas`) e DC
(`RenderOverlay` / `RenderOverlayMultiCanvas`). Desligar o OpenGL nas
opções de exibição não esconde as ferramentas. As cores acompanham o
esquema dia, crepúsculo e noite.

A marcação é **verdadeira**. O plugin não aplica declinação magnética.

## Estrutura

```
src/core/            geometria e acoplamento, sem wxWidgets nem OpenCPN
tests/test_geometry.cpp
src/navtools_pi.*    plugin, painel, mouse e configuração
src/overlay_draw.*   desenho DC, OpenGL e OpenGL ES 2
libs/opencpn-api/    ocpn_plugin.h oficial da API 1.18 e opencpn.lib Win32
data/toolbar.svg
data/toolbar_rollover.svg
data/toolbar_toggled.svg
cmake/metadata.xml.in
.github/workflows/build-windows.yml
```

A geometria testável cobre normalização de marcações, loxodromia, círculo
geodésico em NM, recorte da reta na tela, quebra na antimeridiana, hit-test
do arraste, o acoplamento dos dois instrumentos e a projeção de Mercator
usada para conferir o ângulo da régua em vários zooms mesmo com pixels
inteiros, o arraste que move ou ajusta raio e marcação, e a ação **Center
ERBL here** (régua e compasso no clique, juntos ou soltos, diálogo aberto
nesse ponto e não no centro da vista, e a coordenada do botão direito
preservada se o cursor anda até o item do menu). No OpenCPN, quem projeta de
verdade é `GetDoubleCanvasPixLL` / `GetCanvasLLPix`.

## Compilar e testar no Linux

```bash
sudo apt install build-essential cmake pkg-config \
  libwxgtk3.2-dev libgtk-3-dev libgl1-mesa-dev libglu1-mesa-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

O teste é `build/navtools_tests`. O plugin sai em `build/libnavtools_pi.so`.
Os símbolos da API (`GetDoubleCanvasPixLL`, `GetCanvasPixLL`, construtores de `opencpn_plugin_118`,
…) ficam indefinidos de propósito e são resolvidos quando o OpenCPN carrega
o `.so`. Para só a geometria, use `-DNAVTOOLS_BUILD_PLUGIN=OFF`.

O tarball do Plugin Manager sai com `cmake --build build --target package_plugin`.
No Ubuntu 24.04 o nome é
`navtools_pi-1.0.19_ubuntu-x86_64-24.04-x86_64.tar.gz`. O `metadata.xml`
dentro dele fica em UTF-8, com `<target>ubuntu-x86_64</target>`,
`<target-version>24.04</target-version>` e `<target-arch>x86_64</target-arch>`.
O OpenCPN 5.12 grava esse alvo como `ubuntu-` mais a arquitetura; o infixo
`-wx32` só aparece no Ubuntu 22.04. Para outro alvo, por exemplo o Flatpak:

```bash
cmake -S . -B build-flatpak -DCMAKE_BUILD_TYPE=Release \
  -DNAVTOOLS_TARGET=flatpak-x86_64 \
  -DNAVTOOLS_TARGET_VERSION=25.08 \
  -DNAVTOOLS_TARGET_ARCH=x86_64
cmake --build build-flatpak --target package_plugin
```

Esse segundo comando só troca o rótulo do pacote. O `.so` que o Flatpak
carrega é o compilado dentro da runtime do app, como faz o workflow.

## Compilar a DLL no Windows Win32

O OpenCPN 5.12.4-0 oficial no Windows é um processo de **32 bits**. O log
mostra `C:\Program Files (x86)\OpenCPN\` e
`wxmsw32u_core_vc14x.dll` (sem sufixo `_x64`). Uma DLL x64 falha com
`error 193: is not a valid Win32 application`.

Pré-requisitos:

- Visual Studio 2022, gerador **Win32** (toolset MSVC v143, runtime `/MD`).
- CMake 3.16 ou mais novo.
- Windows SDK, pelo OpenGL.
- Python 3, para gravar o `metadata.xml` em Windows-1252.
- **wxWidgets 3.2.8 compartilhado, Unicode, `vc14x_dll` (Win32)**. É a série
  e o nome de DLL do OpenCPN 5.12.4 (`wxmsw32u_core_vc14x.dll` e
  `wxbase32u_vc14x.dll`). O workflow usa
  `wxMSW-3.2.8_vc14x_Dev.7z` e `wxWidgets-3.2.8-headers.7z`.
- Não use wx estático, `/MT`, nem o diretório `vc14x_x64_dll`.

A importação dos símbolos do OpenCPN está em
`libs/opencpn-api/msvc-wx32/opencpn.lib` (API 1.18 oficial,
[opencpn-libs](https://github.com/OpenCPN/opencpn-libs) `api-18/msvc-wx32`).
Ela liga contra `opencpn.exe`.

No prompt **x86** do Visual Studio, com `WXWIN` apontando para a árvore
extraída (onde existem `include\wx\wx.h` e `lib\vc14x_dll\mswu\wx\setup.h`):

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A Win32 ^
  -DwxWidgets_ROOT_DIR=%WXWIN% ^
  -DwxWidgets_LIB_DIR=%WXWIN%\lib\vc14x_dll ^
  -DwxWidgets_CONFIGURATION=mswu
cmake --build build --config Release --target navtools_tests
build\Release\navtools_tests.exe
cmake --build build --config Release --target package_plugin
dumpbin /headers build\Release\navtools_pi.dll
dumpbin /dependents build\Release\navtools_pi.dll
```

`dumpbin /headers` tem de mostrar `machine (x86)`. `dumpbin /dependents`
tem de listar `wxmsw32u_core_vc14x.dll`, `wxbase32u_vc14x.dll` e
`opencpn.exe`, e nenhuma DLL com sufixo `_x64`.

Saídas:

- `build\Release\navtools_pi.dll`
- `build\navtools_pi-1.0.19_msvc-wx32-10-x86.tar.gz`
- `build\metadata.xml`

O GitHub Actions (`.github/workflows/build-windows.yml`) faz esse build no
`windows-2022`, com o Visual Studio 2022 em Win32, roda os testes, confere a
DLL e o tarball, e publica os dois como artefato do Actions. Em push na
`main`, em tags `v*` e no disparo manual, os mesmos arquivos vão para a aba
[Releases](https://github.com/linuzz/rullercompass_pi/releases), junto com
os tarballs Ubuntu, Flatpak e Android: a tag `v*` vira uma release com esse nome, e
a `main` (ou o disparo manual) atualiza a release contínua **Latest Windows
Win32 build** (tag `latest`), sobrescrevendo os assets. Um disparo manual
fora da `main` não publica. Em pull request a `latest` não é alterada: os
tarballs do PR vão para a pré-release `pr-<N>`. Depois, o job **Avisar o
catálogo compartilhado** pede ao
[opencpn-plugin-catalog](https://github.com/linuzz/opencpn-plugin-catalog)
que refaça o `ocpn-plugins.xml` com a `main` e os PRs abertos, e o job
**Apagar pré-releases de PRs fechados** limpa as `pr-<N>` de PRs fechados.
O mesmo workflow compila o `.so`, os testes e o
tarball Ubuntu no 24.04, o tarball Flatpak dentro do OpenCPN do Flathub, e
o tarball Android arm64 com o NDK.

Um OpenCPN **64 bits** não carrega esta DLL. O instalador oficial 5.12.4
para Windows é 32 bits, mesmo quando o Windows é 64 bits. O campo
`x86_64` no `OCPN_OSDetail` é a CPU da máquina; o alvo do plugin é
`msvc-wx32` / `10` / `x86`, como no ShipDriver, no Watchdog e no OCPN Draw.

## Instalar no OpenCPN (Windows)

Baixe o `.tar.gz` na aba
[Releases](https://github.com/linuzz/rullercompass_pi/releases).
Pelo Plugin Manager, que é o caminho previsto para o tarball:

Se já houve uma tentativa com a DLL x64 antiga, feche o OpenCPN e apague
`navtools_pi.dll` de `C:\Program Files (x86)\OpenCPN\plugins\` e de
`%LOCALAPPDATA%\opencpn\plugins\`. Uma falha de carga marca o nome do
arquivo como não carregável até o OpenCPN ser fechado; a DLL x64 que
ficar no disco volta a falhar e bloqueia também a DLL nova na mesma
sessão. A versão deste pacote é `1.0.19`, para o gerenciador tratar a
troca como atualização em relação à `1.0.12`.

1. Abra **Opções → Plugins → Importar plugin**.
2. Escolha `navtools_pi-1.0.19_msvc-wx32-10-x86.tar.gz`.
3. Ative **NavTools** na lista e reinicie o OpenCPN se o botão não aparecer.
4. Use o botão da barra para abrir o painel.

O metadata dentro do tarball declara API `1.18`, alvo `msvc-wx32`,
versão de alvo `10`, arquitetura `x86` e a `tarball-url` da release
`latest`. Sem essa URL o OpenCPN tenta instalar a partir de
`plugins\cache\tarballs\` com o nome do arquivo vazio. O resumo em
português vai no tarball em Windows-1252: o OpenCPN 5.12 mostra o texto
do metadata com a página ANSI do Windows, e um arquivo UTF-8 aparece
como `RÃ©gua`. Os textos da janela do plugin continuam UTF-8, lidos com
`wxString::FromUTF8`, e o MSVC compila as fontes com `/utf-8`.

Instalação manual, se preferir: copie `navtools_pi.dll` para a pasta
`plugins` do OpenCPN (a do usuário, em
`%LOCALAPPDATA%\opencpn\plugins\`, ou a pasta `plugins` da instalação)
e reinicie. O botão da barra usa um SVG gravado na pasta temporária na
inicialização; o ícone da lista de plugins está embutido na DLL.

## Instalar no OpenCPN (Linux)

Baixe o `.tar.gz` do seu OpenCPN na aba
[Releases](https://github.com/linuzz/rullercompass_pi/releases) e importe
em **Opções → Plugins → Importar plugin**. Ative **NavTools** e reinicie
se o botão não aparecer.

**Ubuntu 24.04**, OpenCPN nativo com wxWidgets 3.2. O pacote é
`navtools_pi-1.0.19_ubuntu-x86_64-24.04-x86_64.tar.gz`. O metadata declara
alvo `ubuntu-x86_64`, versão `24.04` e arquitetura `x86_64`, em UTF-8.

**Flatpak.** O pacote é
`navtools_pi-1.0.19_flatpak-x86_64-25.08-x86_64.tar.gz`, para o
`org.opencpn.OpenCPN` do Flathub na runtime
`org.freedesktop.Platform` 25.08. Guarde o arquivo numa pasta da sua
conta (a pasta pessoal serve). O sandbox do Flatpak não enxerga `/tmp`.
O metadata declara alvo `flatpak-x86_64`, versão `25.08` e arquitetura
`x86_64`.

Os dois tarballs levam `lib/opencpn/libnavtools_pi.so`, os três SVG da
barra em `share/opencpn/plugins/navtools_pi/data/` e os catálogos
`pt_BR` e `pt`.

## Instalar no OpenCPN (Android)

Tablet e celular arm64, OpenCPN 5.14. Baixe na aba
[Releases](https://github.com/linuzz/rullercompass_pi/releases) o pacote
`navtools_pi-1.0.19_android-arm64-16-arm64.tar.gz` e copie para o aparelho.

1. Abra **Opções → Plugins → Importar plugin**.
2. Escolha o tarball, ative **NavTools** e reinicie o OpenCPN se o botão
   não aparecer.

No OpenCPN 5.14 para Android, se os botões de importação não aparecerem,
feche o OpenCPN e acrescente `CatalogExpert=1` em `opencpn.conf` (na seção
`[Settings]`, ou na raiz do arquivo se essa seção não existir). Abra de
novo e use **Opções → Plugins → Importar plugin**.

O metadata declara alvo `android-arm64`, versão `16` e arquitetura
`arm64`, em UTF-8. O pacote leva `lib/opencpn/libnavtools_pi.so`, os três
SVG da barra e os catálogos `pt_BR` e `pt`.

No painel, **Centralizar ERBL aqui** arma o próximo toque na carta: a
régua (EBL) e o compasso (VRM) vão para esse ponto, como o menu de
contexto no desktop. Em tela estreita, **Mostrar marcações** empilha a
lista abaixo quando ela não cabe ao lado.

## Instalar pelo catálogo de plugins

O catálogo compartilhado
[opencpn-plugin-catalog](https://github.com/linuzz/opencpn-plugin-catalog)
lista o build da `main` e os builds dos pull requests abertos, nos quatro
alvos (Windows Win32, Ubuntu, Flatpak, Android arm64), deste plugin e dos
outros plugins do linuzz. O Plugin Manager instala e atualiza por ele, sem
baixar nem importar arquivo. No Android é o caminho mais simples: o
**Importar plugin** não enxerga a pasta Downloads.

A URL é fixa:

```
https://github.com/linuzz/opencpn-plugin-catalog/releases/download/catalog/ocpn-plugins.xml
```

A URL antiga (`.../rullercompass_pi/releases/download/catalog/...`) não
existe mais: troque-a pela nova em cada aparelho.

Uma vez em cada aparelho:

1. **Opções → Plugins → Configurações…** (**Settings…**), na caixa
   **Catálogo de plugins**.
2. Em **Selecionar catálogo de plugins**, escolha **custom**, cole a URL no
   campo ao lado e toque em **Concluído** (**Done**).
3. Toque em **Atualizar catálogo de plugins: custom**. A caixa passa a
   mostrar **Último catálogo: custom**.
4. Escolha **NavTools** e **Instalar** (ou **Atualizar**, se já estiver
   instalado).

No Windows, **Configurações…** só abre com o modo especialista. Feche o
OpenCPN, abra `C:\ProgramData\opencpn\opencpn.ini` como administrador e
acrescente, logo abaixo da linha `[PlugIns]`:

```
CatalogExpert=1
```

Depois, **Atualizar catálogo de plugins** traz o que for novo.

- **Build de um PR:** a versão é `<X.Y.Z>+pr<N>.<run>`, por exemplo
  `1.0.13+pr22.5`. Em **NavTools**, o botão de ação abre o seletor de
  versão; escolha a do PR.
- **Qual botão aparece:** depende de como o NavTools foi instalado.
  - Instalado pelo **Importar plugin**: só **Atualizar**, e só quando o
    catálogo tem a mesma versão ou uma maior. Nunca **Reinstalar** nem
    **Rebaixar**. Sem versão assim no catálogo, só aparece **Desinstalar**.
  - Instalado ou atualizado pelo catálogo: **Atualizar**, **Reinstalar** ou
    **Rebaixar** (**Update**, **Reinstall**, **Downgrade**), conforme a versão
    instalada, sempre com o seletor de versão. Uma atualização pelo catálogo
    basta para o NavTools importado passar a ser gerenciado pelo catálogo.
- **Voltar para a `main`:** o mesmo seletor, escolhendo a versão sem `+pr`.
- **Android, sem seta de atualização depois de uma importação:** uma
  importação que falhou pode deixar vazio o arquivo
  `Android/data/org.opencpn.opencpn/files/plugins/install_data/imports/navtools.xml`.
  Sem o nome do plugin nesse arquivo, o OpenCPN não liga o NavTools às
  entradas do catálogo, e o log mostra
  `Trying to parse plugin without root node`. Pelo cabo USB não dá para
  renomear, apagar nem substituir esse arquivo. Importe uma vez o tarball
  Android que o catálogo lista (aba Releases): o OpenCPN reescreve o arquivo.
  Depois use **Atualizar** pelo catálogo.
- No Android, **Desinstalar** fechou o OpenCPN no teste com a 1.0.17 e o
  plugin continuou instalado.
- Quando o PR fecha, com ou sem merge, as entradas dele saem do catálogo na
  próxima execução dele (logo após o build, ou na execução diária).
- PR de fork não entra no catálogo (o GitHub não dá permissão de escrita a
  ele).
- Enquanto o catálogo personalizado está ativo, os plugins oficiais somem
  da lista. Para voltar a eles: em **Configurações…** escolha **master** e
  toque em **Atualizar catálogo de plugins**.
- Sem internet, a atualização do catálogo falha com erro de download e a
  lista anterior continua. O plugin já instalado não muda.
- Quem instalou da `latest` antes do catálogo não precisa reinstalar.

## Limitações

- Terra esférica, com 1' de latitude = 1 NM. A diferença para o elipsoide
  WGS84 fica na casa dos metros por milha, irrelevante para um compasso de
  carta. Não é um cálculo de Vincenty.
- Perto dos polos e ao cruzar a antimeridiana o círculo é partido, para a
  projeção não riscar a carta de um lado ao outro.
- Em tela dividida, o arraste usa a carta que está com o foco.
- No Windows e no Linux o desenho OpenGL usa o perfil de compatibilidade
  (funções `glBegin`), o contexto com que o OpenCPN 5.8–5.12 chama o
  overlay. No Android o mesmo overlay usa OpenGL ES 2 (shaders e
  `glDrawArrays`).

## Licença

GPL-2.0-or-later, a mesma do OpenCPN. Veja `LICENSE`. O header
`libs/opencpn-api/ocpn_plugin.h` e o `opencpn.lib` vêm do projeto OpenCPN.
