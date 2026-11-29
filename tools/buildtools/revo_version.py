"""Which retail build of Rayman Revolution the tree is configured for.

`configure.py --version <name>` records the choice in build/version.txt so every
tool started by ninja agrees with it. REVO_VERSION overrides that file.
"""
from __future__ import annotations

import os
import re
import struct
from dataclasses import dataclass
from functools import lru_cache
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
VERSION_FILE = ROOT / "build" / "version.txt"
DEFAULT = "usa"


@dataclass(frozen=True)
class Version:
    name: str
    basename: str
    region: str
    macro: str

    @property
    def config_dir(self) -> str:
        return f"config/{self.name}"

    def config(self, suffix: str) -> str:
        return f"{self.config_dir}/revo.{suffix}"

    @property
    def yaml(self) -> str:
        return self.config("yaml")

    @property
    def iso(self) -> str:
        return f"iso/{self.basename}"

    @property
    def gp(self) -> int:
        text = (ROOT / self.yaml).read_text(encoding="utf-8")
        match = re.search(r"^\s*gp_value:\s*(0x[0-9A-Fa-f]+)", text, re.M)
        if not match:
            raise SystemExit(f"{self.yaml}: no gp_value")
        return int(match[1], 16)

    def sections(self) -> dict[str, tuple[int, int]]:
        """Retail section name -> (vram, size), read from the retail ELF."""
        return _sections(str(ROOT / self.iso))


VERSIONS = {
    "usa": Version("usa", "SLUS_201.38", "NTSC-U", "VERSION_USA"),
    "pal": Version("pal", "SLES_500.44", "PAL", "VERSION_PAL"),
    "jpn": Version("jpn", "SLPS_250.29", "NTSC-J", "VERSION_JPN"),
    "kor": Version("kor", "SLPM_675.19", "NTSC-K", "VERSION_KOR"),
}


@lru_cache(maxsize=None)
def _sections(path: str) -> dict[str, tuple[int, int]]:
    data = Path(path).read_bytes()
    shoff = struct.unpack_from("<I", data, 32)[0]
    shnum, shstrndx = struct.unpack_from("<HH", data, 48)
    headers = [struct.unpack_from("<10I", data, shoff + 40 * i) for i in range(shnum)]
    names = headers[shstrndx][4]
    found = {}
    for header in headers:
        name = data[names + header[0]:data.index(b"\0", names + header[0])].decode("latin1")
        if name and not name.startswith(".DVP.overlay"):
            found[name] = (header[3], header[5])
    return found


def active() -> Version:
    name = os.environ.get("REVO_VERSION", "").strip()
    if not name and VERSION_FILE.is_file():
        name = VERSION_FILE.read_text(encoding="utf-8").strip()
    name = name or DEFAULT
    if name not in VERSIONS:
        raise SystemExit(f"unknown version {name!r} (known: {', '.join(VERSIONS)})")
    return VERSIONS[name]
