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
    if "SetSizerAndFit" not in panel:
        raise SystemExit("o diálogo deixou de ajustar o tamanho ao conteúdo")
    normal = (ROOT / "data" / "toolbar.svg").read_text(encoding="utf-8")
    rollover = (ROOT / "data" / "toolbar_rollover.svg").read_text(encoding="utf-8")
    toggled = (ROOT / "data" / "toolbar_toggled.svg").read_text(encoding="utf-8")
    if "<rect" in normal or "#f4f1ea" in normal or "#0e60b0" in normal:
        raise SystemExit("o ícone da barra ainda tem o fundo ou as cores antigas")
    if 'fill="#E0E0E0"' not in normal:
        raise SystemExit("o ícone normal não está em cinza-claro")
    if 'fill="#FFFFFF"' not in rollover or 'fill="#F4F4F4"' not in toggled:
        raise SystemExit("faltam os estados rollover e toggled do ícone")
    path = normal.split('d="', 1)[1].split('"', 1)[0]
    embedded = (ROOT / "src" / "erbl_path.inc").read_text(encoding="utf-8")
    if path not in embedded:
        raise SystemExit("o traço ERBL embutido divergiu do SVG")
    cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    if "project(navtools_pi VERSION 1.0.7 " not in cmake:
        raise SystemExit("CMakeLists não está na 1.0.7")


def main() -> int:
    template = (ROOT / "cmake" / "metadata.xml.in").read_text(encoding="utf-8")
    rendered = (
        template.replace("@PROJECT_VERSION@", "1.0.7")
        .replace("@NAVTOOLS_TARGET@", "msvc-wx32")
        .replace("@NAVTOOLS_TARGET_VERSION@", "10")
        .replace("@NAVTOOLS_TARGET_ARCH@", "x86")
        .replace(
            "@NAVTOOLS_TARBALL_URL@",
            "https://github.com/linuzz/rullercompass_pi/releases/download/latest/"
            "navtools_pi-1.0.7_msvc-wx32-10-x86.tar.gz",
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
