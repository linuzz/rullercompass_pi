#!/usr/bin/env python3
"""Ícones de modo em data/icons/ seguem as regras do README dessa pasta.

32x32, chapa opaca como o ERBL da barra, só formas cheias (o que o nanosvg
do wxWidgets 3.2 e o Android desenham), só a paleta da marca, e cada modo
com o par _on / _off de formas diferentes.
"""

from __future__ import annotations

import pathlib
import sys
import xml.etree.ElementTree as ET

ROOT = pathlib.Path(__file__).resolve().parents[1]
ICONS = ROOT / "data" / "icons"
SVG_NS = "{http://www.w3.org/2000/svg}"

REQUIRED = [
    "_template", "snap_on", "snap_off", "lock_on", "lock_off", "together_on", "together_off",
    "adjust_on", "adjust_off", "cent_on", "cent_off",
]
PALETTE = {"#282828", "#B4B4B4", "#898989", "#FFFFFF"}
PLATE = {"x": "-1", "y": "-1", "width": "34", "height": "34", "fill": "#282828"}
ALLOWED_TAGS = {"svg", "rect", "path", "circle"}
SHAPES = {"rect", "path", "circle"}
FORBIDDEN_ATTRS = {"style", "class", "href", "opacity", "fill-opacity"}


def local(name: str) -> str:
    """Nome sem namespace, de tag ou atributo."""
    return name.rsplit("}", 1)[-1]


def problems(name: str, text: str) -> list[str]:
    """Regras de um SVG; devolve a lista do que está errado."""
    try:
        root = ET.fromstring(text)
    except ET.ParseError as exc:
        return [f"{name}: XML inválido ({exc})"]
    bad = []
    if root.tag != SVG_NS + "svg":
        bad.append(f"{name}: raiz não é <svg> com o namespace SVG")
    if root.get("viewBox") != "0 0 32 32":
        bad.append(f"{name}: viewBox deve ser '0 0 32 32'")
    if root.get("width") != "32" or root.get("height") != "32":
        bad.append(f"{name}: width e height devem ser 32")
    children = list(root)
    if not children or local(children[0].tag) != "rect" or any(
        children[0].get(k) != v for k, v in PLATE.items()
    ):
        bad.append(f"{name}: o primeiro elemento deve ser a chapa {PLATE}")
    if len(children) < 2:
        bad.append(f"{name}: sem desenho além da chapa")
    for el in root.iter():
        tag = local(el.tag)
        if tag not in ALLOWED_TAGS:
            bad.append(f"{name}: elemento <{tag}> não permitido")
        if (el.text or "").strip():
            bad.append(f"{name}: texto dentro de <{tag}>")
        for attr, value in el.attrib.items():
            key = local(attr)
            if key.startswith("stroke") or key in FORBIDDEN_ATTRS:
                bad.append(f"{name}: atributo {key} não permitido em <{tag}>")
            if "url(" in value or "://" in value:
                bad.append(f"{name}: referência externa em {key}")
        if tag in SHAPES:
            fill = (el.get("fill") or "").upper()
            if fill not in PALETTE:
                bad.append(f"{name}: fill {fill or '(ausente)'} fora da paleta em <{tag}>")
    return bad


def drawing(text: str) -> list[str]:
    """Os elementos depois da chapa, para comparar on e off."""
    root = ET.fromstring(text)
    return [ET.tostring(el, encoding="unicode") for el in list(root)[1:]]


def main() -> int:
    bad = []
    texts = {}
    for name in REQUIRED:
        path = ICONS / f"{name}.svg"
        if not path.is_file() or not path.read_text(encoding="utf-8").strip():
            bad.append(f"data/icons/{name}.svg ausente ou vazio")
    for path in sorted(ICONS.glob("*.svg")):
        text = path.read_text(encoding="utf-8")
        if text.strip():
            texts[path.stem] = text
            bad += problems(path.name, text)
    for stem in sorted(texts):
        if stem.endswith("_on"):
            off = stem[:-3] + "_off"
            if off not in texts:
                bad.append(f"{stem}.svg sem {off}.svg")
            elif not problems(stem, texts[stem]) and not problems(off, texts[off]):
                if drawing(texts[stem]) == drawing(texts[off]):
                    bad.append(f"{stem} e {off} têm o mesmo desenho")
        elif stem.endswith("_off") and stem[:-4] + "_on" not in texts:
            bad.append(f"{stem}.svg sem {stem[:-4]}_on.svg")
    if bad:
        print("ícones de modo fora das regras de data/icons/README.md:", file=sys.stderr)
        print("\n".join(bad), file=sys.stderr)
        return 1

    # As regras precisam pegar os defeitos que existem para evitar.
    sample = (
        '<svg xmlns="http://www.w3.org/2000/svg" width="32" height="32" viewBox="0 0 32 32">'
        '<rect x="-1" y="-1" width="34" height="34" fill="#282828"/>'
        '<path d="M0 0H8V8Z" stroke="#B4B4B4" fill="#FF0000"/><text fill="#B4B4B4">X</text>'
        '<style>path{fill:red}</style></svg>'
    )
    found = "\n".join(problems("amostra", sample))
    for needle in ("stroke", "#FF0000", "<text>", "<style>"):
        if needle not in found:
            print(f"a conferência não pega {needle}", file=sys.stderr)
            return 1
    print(f"ícones de modo ok: {len(texts)} SVG em data/icons/")
    return 0


if __name__ == "__main__":
    sys.exit(main())
