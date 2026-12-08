#!/usr/bin/env python3
"""Catalog, compiled .mo, and the English-decimal display rule."""

from __future__ import annotations

import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "cmake"))
from compile_po import compile_catalog, parse_po, read_mo  # noqa: E402

CATALOG = "opencpn-navtools_pi"
SOURCES = [
    ROOT / "src" / "navtools_pi.cpp",
    ROOT / "src" / "navtools_panel.cpp",
]


def unescape_c(text: str) -> str:
    out: list[str] = []
    index = 0
    while index < len(text):
        if text[index] == "\\" and index + 1 < len(text):
            code = text[index + 1]
            out.append({"n": "\n", "t": "\t", "r": "\r", '"': '"', "\\": "\\"}.get(code, code))
            index += 2
            continue
        out.append(text[index])
        index += 1
    return "".join(out)


def extract_msgids(source: str) -> list[str]:
    found: list[str] = []
    index = 0
    while True:
        start = source.find('_(', index)
        if start < 0:
            break
        if start > 0 and (source[start - 1].isalnum() or source[start - 1] == "_"):
            index = start + 2
            continue
        cursor = start + 2
        parts: list[str] = []
        while True:
            while cursor < len(source) and source[cursor] in " \t\r\n":
                cursor += 1
            if cursor >= len(source) or source[cursor] != '"':
                break
            cursor += 1
            chunk: list[str] = []
            while cursor < len(source):
                if source[cursor] == "\\":
                    chunk.append(source[cursor : cursor + 2])
                    cursor += 2
                    continue
                if source[cursor] == '"':
                    cursor += 1
                    break
                chunk.append(source[cursor])
                cursor += 1
            parts.append(unescape_c("".join(chunk)))
        while cursor < len(source) and source[cursor] in " \t\r\n":
            cursor += 1
        if parts and cursor < len(source) and source[cursor] == ")":
            found.append("".join(parts))
            index = cursor + 1
        else:
            index = start + 2
    return found


def require(condition: bool, message: str) -> None:
    if not condition:
        raise SystemExit(message)


def main() -> int:
    msgids: list[str] = []
    for path in SOURCES:
        msgids.extend(extract_msgids(path.read_text(encoding="utf-8")))
    require(msgids, "nenhuma string _() encontrada")
    unique = set(msgids)
    po_path = ROOT / "po" / "pt_BR.po"
    entries = parse_po(po_path.read_text(encoding="utf-8"))
    catalog = {msgid: msgstr for msgid, msgstr in entries if msgid}
    require(set(catalog) == unique, "o .po e as strings _() divergiram:\n"
            + "\n".join(sorted(set(catalog) ^ unique)))
    for msgid, msgstr in catalog.items():
        require(msgstr.strip() != "", f"tradução vazia: {msgid}")

    def translated(msgid: str) -> str:
        require(msgid in catalog, f"faltou a chave {msgid!r}")
        return catalog[msgid]

    def one(prefix: str) -> str:
        matches = [msgstr for msgid, msgstr in catalog.items() if msgid.startswith(prefix)]
        require(len(matches) == 1, f"chave ambígua ou ausente: {prefix!r}")
        return matches[0]

    require(translated("NavTools") == "NavTools", "GetCommonName deixou de ser NavTools")
    require(translated("CENT") == "CENT", "CENT foi traduzido")
    require(translated("OFF CENT") == "OFF CENT", "OFF CENT foi traduzido")
    require("NM" in translated("Radius (NM)"), "NM sumiu do rótulo do raio")
    require("°" in translated("True bearing (°)"), "° sumiu da marcação")
    require(translated("Nautical tools") == "Ferramentas náuticas", "título do diálogo")
    require(translated("Center ERBL here") == "Centralizar ERBL aqui", "menu de contexto")
    require(translated("Parallel ruler (EBL)") == "Régua paralela (EBL)", "régua")
    require(translated("Nautical dividers (VRM)") == "Compasso náutico (VRM)", "compasso")
    require(
        translated("Keep ruler (EBL) and dividers (VRM) together") == "Manter régua (EBL) e compasso (VRM) juntos",
        "acoplar",
    )
    require(translated("Center") == "Centralizar", "botão centralizar")
    require("CENT" in one("Centred (CENT)."), "tooltip CENT")
    require("OFF CENT" in one("Off centred (OFF CENT)."), "tooltip OFF CENT")
    bearing_pt = one("From 0.0°")
    require("0.0°" in bearing_pt and "vírgula" in bearing_pt, "dica da marcação em português")
    require("0,0" not in bearing_pt, "a dica voltou a exibir vírgula como formato")
    radius_pt = one("Nautical miles.")
    require("0.50" in radius_pt and "vírgula" in radius_pt, "dica do raio em português")
    require("%s" in translated(
        "Version %s. OpenCPN API 1.18. On Windows, the DLL is Win32 for official OpenCPN 5.12."
    ), "a versão traduzida perdeu %s")
    long_pt = one("Draws on the chart")
    require("CENT" in long_pt and "OFF CENT" in long_pt, "descrição longa sem as siglas")
    require("Centralizar ERBL aqui" in long_pt, "descrição longa sem o item de menu em português")
    require("(EBL)" in long_pt and "(VRM)" in long_pt, "descrição longa sem as siglas da régua e do compasso")
    # Legendas dos botões de modo (1.0.19): no máximo 10 caracteres nos dois idiomas.
    subtitles = {
        "Snap": "Grudado", "Free": "Solto", "Locked": "Travado", "Unlocked": "Destravado",
        "Together": "Juntos", "Separate": "Separados", "Adjust": "Ajustar", "Move": "Mover",
        "CENT": "CENT", "OFF CENT": "OFF CENT",
    }
    for msgid, expected in subtitles.items():
        require(msgid in unique, f"legenda {msgid!r} fora do código")
        require(len(msgid) <= 10, f"legenda {msgid!r} passa de 10 caracteres")
        require(len(translated(msgid)) <= 10, f"legenda pt_BR {translated(msgid)!r} passa de 10 caracteres")
        require(translated(msgid) == expected, f"legenda pt_BR de {msgid!r}: {translated(msgid)!r}")

    for token in ("(EBL)", "(VRM)", "ERBL"):
        for msgid, msgstr in catalog.items():
            require(msgid.count(token) == msgstr.count(token), f"a sigla {token} foi traduzida em {msgid[:80]!r}")

    for msgid in unique:
        rulers = len(re.findall(r"\bruler\b", msgid, flags=re.IGNORECASE))
        dividers = len(re.findall(r"\bdividers\b", msgid, flags=re.IGNORECASE))
        require(msgid.count("(EBL)") >= rulers, f"régua sem (EBL): {msgid[:80]!r}")
        require(msgid.count("(VRM)") >= dividers, f"compasso sem (VRM): {msgid[:80]!r}")

    pi = (ROOT / "src" / "navtools_pi.cpp").read_text(encoding="utf-8")
    panel = (ROOT / "src" / "navtools_panel.cpp").read_text(encoding="utf-8")
    session = (ROOT / "src" / "core" / "nav_session.h").read_text(encoding="utf-8")
    require('kCenterErblLabel[] = "Center ERBL here"' in session, "rótulo inglês do menu")
    require('_("Center ERBL here")' in pi, "o menu não passa pela tradução")
    erbl_menu = pi.split("void navtools_pi::CenterErblAt", 1)[1].split("\nconst ", 1)[0]
    require("CenterErblHere" in erbl_menu and "ShowPanel(true, false)" in erbl_menu, "o menu não abre no clique")
    require("ShowToolsCentered" not in erbl_menu and "ReassertOwnshipAnchors" not in erbl_menu,
            "o menu recolocaria o clique no viewport ou no navio")
    require("ShowPanel(show, show)" in pi, "o botão da barra deixou de centralizar no viewport")
    require("AddLocaleCatalog" in pi and CATALOG in (ROOT / "src" / "navtools_i18n.h").read_text(encoding="utf-8"),
            "catálogo opencpn-navtools_pi")
    require("kDisplayedDecimalSeparator" in panel, "o campo numérico não usa o ponto de exibição")
    require("wxLOCALE_DECIMAL_POINT" not in panel and "LocaleSeparator" not in panel,
            "o campo voltou a seguir o separador do locale")
    require('GetPlugInVersionPatch() { return 18; }' in pi, "patch da versão")
    cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    require("project(navtools_pi VERSION 1.0.18 " in cmake, "CMake não está na 1.0.18")
    require("share/locale/pt_BR/LC_MESSAGES" in cmake and "share/locale/pt/LC_MESSAGES" in cmake,
            "o pacote não instala o locale")

    with tempfile.TemporaryDirectory() as tmp:
        root = pathlib.Path(tmp)
        compile_catalog(po_path, root, CATALOG, force_python=True)
        for language in ("pt_BR", "pt"):
            mo = root / language / "LC_MESSAGES" / f"{CATALOG}.mo"
            loaded = read_mo(mo.read_bytes())
            require(loaded.get("Nautical tools") == "Ferramentas náuticas", f".mo {language}")
            require(loaded.get("Center ERBL here") == "Centralizar ERBL aqui", f"menu {language}")
        msgfmt = shutil.which("msgfmt")
        if msgfmt:
            msgfmt_root = root / "msgfmt"
            subprocess.run(
                [msgfmt, "-c", "-o", str(msgfmt_root.with_suffix(".mo")), str(po_path)],
                check=True,
            )
            compiled = read_mo(msgfmt_root.with_suffix(".mo").read_bytes())
            require(compiled.get("Nautical tools") == "Ferramentas náuticas", "msgfmt")
            require(compiled.get("") and "charset=UTF-8" in compiled[""], "msgfmt sem charset UTF-8")

    print(f"i18n ok: {len(unique)} strings, catálogo {CATALOG}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
