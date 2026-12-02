# API de plugin do OpenCPN 1.18

`ocpn_plugin.h` é o header oficial da API 1.18, copiado de
[OpenCPN/opencpn-libs](https://github.com/OpenCPN/opencpn-libs) (`api-18`).
Não edite esse arquivo: a ordem dos métodos virtuais precisa coincidir com a
do OpenCPN, senão o plugin quebra ao ser carregado.

`msvc-wx32/opencpn.lib` é a biblioteca de importação **Win32** desse mesmo
pacote (`api-18/msvc-wx32`). Ela aponta os símbolos (`GetCanvasPixLL`,
construtores de `opencpn_plugin_118`, etc.) para `opencpn.exe`. O OpenCPN
5.12.4 oficial no Windows é esse ABI: processo de 32 bits em
`C:\Program Files (x86)\OpenCPN\`, com `wxmsw32u_core_vc14x.dll`.

O código do plugin é compilado contra o wxWidgets 3.2 compartilhado
(`vc14x_dll`, sem sufixo `_x64`), que é o ABI do instalador Windows.

Os dois arquivos estão sob a GPL-2.0-or-later, como o OpenCPN.
