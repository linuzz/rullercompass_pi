# API de plugin do OpenCPN 1.18

`ocpn_plugin.h` é o header oficial da API 1.18, copiado de
[OpenCPN/opencpn-libs](https://github.com/OpenCPN/opencpn-libs) (`api-18`).
Não edite esse arquivo: a ordem dos métodos virtuais precisa coincidir com a
do OpenCPN, senão o plugin quebra ao ser carregado.

`msvc-wx33-x64/opencpn.lib` é a biblioteca de importação x64 que o mesmo
pacote usa para todo build de 64 bits da API 1.18. Ela aponta os símbolos
(`GetCanvasPixLL`, construtores de `opencpn_plugin_118`, etc.) para
`opencpn.exe`. O nome da pasta é o do opencpn-libs; o plugin em si é
compilado contra o wxWidgets 3.2 compartilhado, que é o ABI do OpenCPN
5.8 / 5.10 / 5.12 no Windows.

Os dois arquivos estão sob a GPL-2.0-or-later, como o OpenCPN.
