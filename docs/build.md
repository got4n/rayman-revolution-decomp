# Build

Put your own copies of the retail files in `iso/`:

| File | SHA-1 |
|------|-------|
| `iso/SLUS_201.38` | `33618569b7a1aa23300e9d1139510220189b3abe` |
| `iso/UBISOUND.IRX` (disc `MODS/`) | `2de98daa619434abe80d95a4fe8fefd1a49a8b09` |
| `iso/SLES_500.44` (PAL, optional) | `425c777247a56b4d6d7120088c70d970c45cc41b` |
| `iso/SLPM_675.19` (Korea, optional) | `e31d25ed16863a6f0d213a0677b6299242373b3d` |
| `iso/SLPS_250.29` (Japan, optional) | `876cd05c18b3daf52581c372ee53ae31eb128235` |

The compilers are Linux i386 programs: use WSL on Windows and Docker on macOS.

```bash
sudo apt install python3 python3-pip ninja-build binutils-mips-linux-gnu gcc-mipsel-linux-gnu cpp
sudo dpkg --add-architecture i386 && sudo apt install libc6:i386 libstdc++6:i386
python3 -m pip install -r requirements.txt
python3 tools/setup_external_tools.py --download
python3 configure.py
ninja
```

`setup_external_tools.py --download` fetches the pinned EE GCC 2.9, Slinky and objdiff from their releases and checks them against `config/external_tools.json`.

On Windows, install the apt packages inside WSL and run the Python and ninja commands from PowerShell or cmd. On macOS, build the image once instead of the apt step:

```bash
python3 tools/setup_i386_runtime.py
docker build --platform linux/amd64 -t revo-ee:bookworm -f tools/docker/Dockerfile tools/docker
```

`python3 configure.py --check` lists anything missing. The build should end with `build/SLUS_201.38.rom.ok: OK`.

## Other versions

All four retail executables build from the same `src/`:

| Version | `--version` | File | ROM marker |
|---------|-------------|------|------------|
| NTSC-U | `usa` (default) | `iso/SLUS_201.38` | `build/SLUS_201.38.rom.ok` |
| PAL | `pal` | `iso/SLES_500.44` | `build/SLES_500.44.rom.ok` |
| NTSC-J | `jpn` | `iso/SLPS_250.29` | `build/SLPS_250.29.rom.ok` |
| NTSC-K | `kor` | `iso/SLPM_675.19` | `build/SLPM_675.19.rom.ok` |

```bash
python3 configure.py --version pal
ninja
```

The choice is kept in `build/version.txt` until the next `--version`. Code that differs goes under `#ifdef VERSION_PAL` (`VERSION_USA`, `VERSION_JPN` and `VERSION_KOR` exist too); per-version constants live in `include/version.h`. The Korean executable is the USA one with another product code in the save directory names, so it only differs there.

The Japanese executable links the objects in another order, has newer sound and RenderWare code and some code the others lack, such as the boot logo movie player (`tempgrp/PS2/VID_Logo_inv`, about 12 KB after `MECTools_part2`).

`config/jpn/revo.port.json` drives the port: with `auto_asm`, a C unit whose code changed is built from the retail assembly until it is listed in `c_units` (its `VERSION_JPN` C written); `asm_units` forces more; `symbols` names data and functions only that version has; `extra_splits` adds units only that version has.

A few functions only match with empty `__asm__` statements that emit no code: `TFMT_pszReadNextChar2` and `inv_VID_fn_vDrawVideoFrame` in the Japanese build, `inv_fn_vLoadLevelDataFiles` in the PAL one.

The files in `config/pal/`, `config/jpn/` and `config/kor/` are generated from `config/usa/` by `python3 tools/port_version.py <version>`, which needs a matching USA build (`build/SLUS_201.38.elf`, so build `usa` first). It matches every USA function to the target by its instructions (following the target's link order), derives the data addresses from the code that uses them, rewrites every address in `config/usa`, and writes `revo.port_report.txt` with the functions whose code differs and the symbols it could not place for certain. Hand-written ranges go in `config/<version>/revo.c_rodata.local.json`, which the tool merges back in: `replaces` drops the range ported for that unit and section first, `remove` only drops it.

For `UBISOUND.IRX`, run `python3 ubisound/build.py`. It downloads the pinned `iop-gcc2.8.1` and prints `UBISOUND.IRX: OK` when the module matches.

For objdiff, run `ninja objdiff` and `python3 ubisound/tools/objdiff_units.py`, then open `objdiff.json` or `ubisound/objdiff.json`.
