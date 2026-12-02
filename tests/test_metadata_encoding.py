#!/usr/bin/env python3
"""The packaged metadata must survive OpenCPN 5.12's Latin-1 display path."""

from __future__ import annotations

import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "cmake"))
from write_win_metadata import to_windows_1252  # noqa: E402


def main() -> int:
    template = (ROOT / "cmake" / "metadata.xml.in").read_text(encoding="utf-8")
    rendered = (
        template.replace("@PROJECT_VERSION@", "1.0.2")
        .replace("@NAVTOOLS_TARGET@", "msvc-wx32")
        .replace("@NAVTOOLS_TARGET_VERSION@", "10")
        .replace("@NAVTOOLS_TARGET_ARCH@", "x86")
        .replace(
            "@NAVTOOLS_TARBALL_URL@",
            "https://github.com/linuzz/rullercompass_pi/releases/download/latest/"
            "navtools_pi-1.0.2_msvc-wx32-10-x86.tar.gz",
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
    print("metadata windows-1252 ok")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
