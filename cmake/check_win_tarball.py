#!/usr/bin/env python3
"""Check the Plugin Manager tarball layout and Windows-1252 metadata."""

from __future__ import annotations

import sys
import tarfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from write_win_metadata import to_windows_1252  # noqa: E402


def main(argv: list[str]) -> int:
    if len(argv) != 2:
        print("uso: check_win_tarball.py navtools_pi-*.tar.gz", file=sys.stderr)
        return 2
    archive_path = Path(argv[1])
    with tarfile.open(archive_path, "r:gz") as archive:
        names = [name.replace("\\", "/") for name in archive.getnames()]
        metadata_names = [name for name in names if name.endswith("/metadata.xml")]
        if len(metadata_names) != 1:
            raise SystemExit(f"metadata.xml inesperado: {metadata_names}")
        metadata_name = metadata_names[0]
        top = metadata_name.split("/")[0]
        expected = {
            f"{top}/metadata.xml",
            f"{top}/plugins/navtools_pi.dll",
            f"{top}/plugins/navtools_pi/data/toolbar.svg",
            f"{top}/plugins/navtools_pi/data/toolbar_rollover.svg",
            f"{top}/plugins/navtools_pi/data/toolbar_toggled.svg",
        }
        missing = sorted(expected - set(names))
        if missing:
            raise SystemExit("tarball sem: " + ", ".join(missing) + "\nconteúdo:\n" + "\n".join(names))

        def is_directory(name: str) -> bool:
            return name.endswith("/") or any(other.startswith(name.rstrip("/") + "/") for other in names)

        stray = [name for name in names if name not in expected and not is_directory(name)]
        if stray:
            raise SystemExit("entradas fora do layout do Plugin Manager: " + ", ".join(stray))
        extracted = archive.extractfile(metadata_name)
        if extracted is None:
            raise SystemExit("não foi possível ler metadata.xml")
        payload = extracted.read()
    # The packaged file is Windows-1252. Re-encoding the same text must match.
    text = payload.decode("cp1252")
    if to_windows_1252(text.replace('encoding="windows-1252"', 'encoding="UTF-8"', 1)) != payload:
        raise SystemExit("metadata.xml do tarball não é Windows-1252 estável")
    if archive_path.name.encode("ascii") not in payload:
        raise SystemExit("tarball-url não aponta para o nome deste arquivo")
    print("tarball ok:", archive_path.name)
    for name in sorted(expected):
        print(" ", name)
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
