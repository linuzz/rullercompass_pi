#!/usr/bin/env python3
"""The packaged metadata must survive OpenCPN 5.12's Latin-1 display path."""

from __future__ import annotations

import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "cmake"))
from write_win_metadata import to_windows_1252  # noqa: E402


def check_dialog_and_toolbar() -> None:
    panel = (ROOT / "src" / "navtools_panel.cpp").read_text(encoding="utf-8")
    if "Arraste a linha, a circunferência ou a cruz para mover." in panel:
        raise SystemExit("o rodapé explicativo ainda está no diálogo")
    if "Fixar no próprio navio" in panel:
        raise SystemExit("a fixação no navio voltou a ser checkbox")
    if "OFF CENT" not in panel or '"CENT"' not in panel and "U8(\"CENT\")" not in panel:
        raise SystemExit("faltam os botões CENT e OFF CENT")
    if "SetSizer(root)" not in panel or "\n    Fit();" not in panel:
        raise SystemExit("o diálogo deixou de ajustar o tamanho ao conteúdo")
    if "wxBitmap(kSize, kSize, 24)" in panel or "SetBitmap(" in panel:
        raise SystemExit("CENT/OFF CENT ainda desenham um bitmap opaco")
    if "LayoutModeButton" not in panel or "RoundedSquareAlpha" not in panel:
        raise SystemExit("os botões de modo perderam a moldura arredondada do ícone")
    pi = (ROOT / "src" / "navtools_pi.cpp").read_text(encoding="utf-8")
    if '"navtools_pi_toolbar.svg"' in pi or "navtools_icon.xpm" in pi:
        raise SystemExit("o estado normal da barra ainda aponta para o ícone antigo")
    if 'ToolbarSvgFile(normal_state.c_str())' not in pi or "NAVTOOLS_VERSION" not in pi:
        raise SystemExit("o nome do SVG normal não muda com a versão")
    if 'std::string(palette.infix) + "normal"' not in pi:
        raise SystemExit("o estado normal saiu do nome versionado do SVG")
    if (ROOT / "src" / "navtools_icon.xpm").exists():
        raise SystemExit("o XPM antigo ainda está no repositório")
    rc = (ROOT / "src" / "navtools_pi.rc").read_text(encoding="utf-8")
    if 'VALUE "FileVersion", "1.0.19"' not in rc or "return 19;" not in pi:
        raise SystemExit("a versão do plugin não está na 1.0.19")
    normal = (ROOT / "data" / "toolbar.svg").read_text(encoding="utf-8")
    rollover = (ROOT / "data" / "toolbar_rollover.svg").read_text(encoding="utf-8")
    toggled = (ROOT / "data" / "toolbar_toggled.svg").read_text(encoding="utf-8")
    if "#f4f1ea" in normal or "#0e60b0" in normal or 'fill="#E0E0E0"' in normal:
        raise SystemExit("o ícone da barra ainda tem o fundo ou as cores antigas")
    if 'fill="#282828"' not in normal or 'fill="#B4B4B4"' not in normal:
        raise SystemExit("o ícone normal não usa a chapa da barra e o traço dos ícones nativos")
    if 'fill="#282828"' not in rollover or 'fill="#FFFFFF"' not in rollover:
        raise SystemExit("o rollover não destaca o ERBL sobre a chapa da barra")
    if 'fill="#898989"' not in toggled or 'fill="#FFFFFF"' not in toggled:
        raise SystemExit("o toggled não usa a chapa de seleção do OpenCPN")
    if "<rect" not in normal or "<rect" not in rollover or "<rect" not in toggled:
        raise SystemExit("faltou a chapa opaca que tampa o fundo do BuildPluginIcon")
    if 'PaletteFor' not in pi or '"#191919"' not in pi or '"#141414"' not in pi:
        raise SystemExit("a chapa não acompanha crepúsculo e noite")
    if "SetToolbarToolBitmapsSVG" not in pi or '"dusk_"' not in pi or '"night_"' not in pi:
        raise SystemExit("trocar o esquema reutilizaria o PNG cacheado pelo caminho")
    path = normal.split('d="', 1)[1].split('"', 1)[0]
    embedded = (ROOT / "src" / "erbl_path.inc").read_text(encoding="utf-8")
    if path not in embedded:
        raise SystemExit("o traço ERBL embutido divergiu do SVG")
    cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    if "project(navtools_pi VERSION 1.0.19 " not in cmake:
        raise SystemExit("CMakeLists não está na 1.0.19")
    if "toolbar_rollover.svg" not in cmake or "toolbar_toggled.svg" not in cmake:
        raise SystemExit("o tarball não empacota os três estados do ícone")


def main() -> int:
    template = (ROOT / "cmake" / "metadata.xml.in").read_text(encoding="utf-8")
    rendered = (
        template.replace("@NAVTOOLS_PKG_VERSION@", "1.0.18")
        .replace("@NAVTOOLS_TARGET@", "msvc-wx32")
        .replace("@NAVTOOLS_TARGET_VERSION@", "10")
        .replace("@NAVTOOLS_TARGET_ARCH@", "x86")
        .replace(
            "@NAVTOOLS_TARBALL_URL@",
            "https://github.com/linuzz/rullercompass_pi/releases/download/latest/"
            "navtools_pi-1.0.18_msvc-wx32-10-x86.tar.gz",
        )
    )
    if "Régua" not in rendered:
        raise SystemExit("o template deixou de estar em UTF-8")
    packaged = to_windows_1252(rendered)
    # What the user saw: UTF-8 bytes interpreted as Windows-1252.
    mojibake = "Régua paralela e compasso náutico sobre a carta".encode("utf-8").decode("cp1252")
    shown = packaged.decode("cp1252")
    if mojibake in shown:
        raise SystemExit("o metadata empacotado ainda produz mojibake")
    if "Régua paralela e compasso náutico sobre a carta" not in shown:
        raise SystemExit("o resumo em Windows-1252 não volta ao português")
    if "encoding=\"windows-1252\"" not in shown:
        raise SystemExit("falta a declaração windows-1252")
    if b"\xc3\xa9" in packaged:
        raise SystemExit("é ainda está em UTF-8 no arquivo empacotado")
    check_dialog_and_toolbar()
    print("metadata windows-1252 ok")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
