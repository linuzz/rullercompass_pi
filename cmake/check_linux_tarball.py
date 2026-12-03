#!/usr/bin/env python3
"""Check the Linux package layout OpenCPN uses for plugin catalogs."""

from __future__ import annotations

import sys
import tarfile
from pathlib import Path


def main(argv: list[str]) -> int:
    if len(argv) != 2:
        print("uso: check_linux_tarball.py navtools_pi-*_linux.tar.gz", file=sys.stderr)
        return 2
    archive_path = Path(argv[1])
    with tarfile.open(archive_path, "r:gz") as archive:
        names = [name.replace("\\", "/") for name in archive.getnames()]
        libraries = [name for name in names if name.endswith("/lib/opencpn/libnavtools_pi.so")]
        if len(libraries) != 1:
            raise SystemExit(f"libnavtools_pi.so inesperado: {libraries}")
        top = libraries[0].split("/")[0]
        expected = {
            libraries[0],
            f"{top}/share/locale/pt_BR/LC_MESSAGES/opencpn-navtools_pi.mo",
            f"{top}/share/locale/pt/LC_MESSAGES/opencpn-navtools_pi.mo",
        }
        missing = sorted(expected - set(names))
        if missing:
            raise SystemExit("tarball sem: " + ", ".join(missing) + "\nconteúdo:\n" + "\n".join(names))

        def is_directory(name: str) -> bool:
            return name.endswith("/") or any(other.startswith(name.rstrip("/") + "/") for other in names)

        stray = [name for name in names if name not in expected and not is_directory(name)]
        if stray:
            raise SystemExit("entradas fora do layout Linux: " + ", ".join(stray))
        for language in ("pt_BR", "pt"):
            member_name = f"{top}/share/locale/{language}/LC_MESSAGES/opencpn-navtools_pi.mo"
            extracted = archive.extractfile(member_name)
            if extracted is None:
                raise SystemExit(f"não foi possível ler {member_name}")
            catalog = extracted.read()
            if catalog[:4] not in (b"\xde\x12\x04\x95", b"\x95\x12\x04\xde"):
                raise SystemExit(f"catálogo {language} não é um .mo gettext")
            if "Ferramentas náuticas".encode("utf-8") not in catalog:
                raise SystemExit(f"catálogo {language} sem a tradução do diálogo")
            if "Centralizar ERBL aqui".encode("utf-8") not in catalog:
                raise SystemExit(f"catálogo {language} sem o menu de contexto")
            if "Régua paralela (EBL)".encode("utf-8") not in catalog:
                raise SystemExit(f"catálogo {language} sem a régua (EBL)")
            if "Compasso náutico (VRM)".encode("utf-8") not in catalog:
                raise SystemExit(f"catálogo {language} sem o compasso (VRM)")
    print("tarball linux ok:", archive_path.name)
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
