#!/usr/bin/env python3
"""DeInit() exclui o painel antes de retornar.

wxWindow::Destroy() adia a exclusão para o tempo ocioso. Numa atualização o
OpenCPN descarrega a biblioteca antes disso, e a exclusão adiada roda código
que não está mais na memória.
"""

from __future__ import annotations

import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
COMMENT = re.compile(r"//[^\n]*|/\*.*?\*/", re.DOTALL)
DESTROY = re.compile(r"\bm_panel\s*->\s*Destroy\s*\(")
DELETE = re.compile(r"\bdelete\s+m_panel\s*;")
CLEAR_HOST = re.compile(r"\bm_host\s*=\s*nullptr\s*;")
DESTROY_CHILDREN = re.compile(r"\bDestroyChildren\s*\(\s*\)\s*;")

OLD_DEINIT = """
bool navtools_pi::DeInit() {
    if (m_panel) {
        m_panel->AllowDestroy();
        m_panel->Destroy();  // delete m_panel;
        m_panel = nullptr;
    }
    return true;
}
"""


def body(source: str, signature: str) -> str | None:
    """Corpo da função, sem comentários; None se ela não existe."""
    code = COMMENT.sub("", source)
    start = re.search(signature + r"\s*\(\s*\)\s*(?:override\s*)?\{", code)
    if not start:
        return None
    depth = 1
    for pos in range(start.end(), len(code)):
        depth += {"{": 1, "}": -1}.get(code[pos], 0)
        if depth == 0:
            return code[start.end():pos]
    return None


def deinit_errors(source: str) -> list[str]:
    code = body(source, r"\bnavtools_pi::DeInit")
    if code is None:
        return ["navtools_pi::DeInit() não encontrado"]
    errors = []
    if DESTROY.search(code):
        errors.append("DeInit() chama Destroy() no painel")
    if not DELETE.search(code):
        errors.append("DeInit() não faz delete m_panel")
    return errors


def panel_errors(source: str) -> list[str]:
    errors = []
    panel = body(source, r"\bNavToolsPanel::~NavToolsPanel")
    if panel is None:
        errors.append("~NavToolsPanel() não encontrado")
    else:
        host = CLEAR_HOST.search(panel)
        children = DESTROY_CHILDREN.search(panel)
        if not host or not children or host.start() > children.start():
            errors.append("~NavToolsPanel() não zera m_host antes de DestroyChildren()")
    spin = body(source, r"~DecimalSpin")
    if spin is None or not DESTROY_CHILDREN.search(spin):
        errors.append("~DecimalSpin() não chama DestroyChildren()")
    return errors


def main() -> int:
    # A verificação precisa recusar o defeito original.
    if len(deinit_errors(OLD_DEINIT)) != 2:
        print("a verificação não reconhece o defeito original", file=sys.stderr)
        return 1
    plugin = (ROOT / "src" / "navtools_pi.cpp").read_text(encoding="utf-8")
    panel = (ROOT / "src" / "navtools_panel.cpp").read_text(encoding="utf-8")
    errors = deinit_errors(plugin) + panel_errors(panel)
    if errors:
        print("\n".join(errors), file=sys.stderr)
        return 1
    print("ok: DeInit() exclui o painel antes de retornar")
    return 0


if __name__ == "__main__":
    sys.exit(main())
