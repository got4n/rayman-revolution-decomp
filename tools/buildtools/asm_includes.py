from __future__ import annotations

import re
from pathlib import Path


INCLUDE = re.compile(
    r'\bINCLUDE_ASM\(\s*"([^"]+)"\s*,\s*([A-Za-z_]\w*)\s*\)'
)
DIRECTIVE = re.compile(r"^\s*#\s*(ifdef|ifndef|if|elif|else|endif)\b(.*)$")


def _version_macro() -> str:
    import revo_version

    return revo_version.active().macro


def _evaluate(expression: str, defined: set[str]) -> bool | None:
    """True/False for the conditions the sources use on version macros,
    None for anything else (then both branches count as active)."""
    expression = re.sub(r"/\*.*?\*/|//.*$", "", expression).strip()
    if re.fullmatch(r"\d+", expression):
        return int(expression) != 0
    tokens = re.sub(r"!?\s*defined\s*\(?\s*(\w+)\s*\)?",
                    lambda m: ("not " if m[0].lstrip().startswith("!") else "") + str(m[1] in defined),
                    expression)
    tokens = tokens.replace("&&", " and ").replace("||", " or ")
    if not re.fullmatch(r"[\s()]*((not\s+)?(True|False)[\s()]*((and|or)[\s()]*)?)+", tokens):
        return None
    if not re.fullmatch(r"[\sA-Za-z()]*", tokens):
        return None
    return bool(eval(tokens, {"__builtins__": {}}))


def _active_text(text: str, defined: set[str]) -> str:
    """The source with lines in inactive version branches blanked out."""
    out = []
    # each entry: (this branch active, some branch already taken, parent active)
    stack: list[tuple[bool, bool, bool]] = []
    active = True
    for line in text.split("\n"):
        match = DIRECTIVE.match(line)
        if match:
            kind, rest = match[1], match[2].strip()
            if kind in ("ifdef", "ifndef", "if"):
                if kind == "ifdef":
                    value = rest.split()[0] in defined if rest.startswith("VERSION_") else None
                elif kind == "ifndef":
                    value = rest.split()[0] not in defined if rest.startswith("VERSION_") else None
                else:
                    value = _evaluate(rest, defined)
                stack.append((active, value is True, value is None))
                active = active and value is not False
            elif kind == "elif" and stack:
                parent, taken, unknown = stack[-1]
                value = _evaluate(rest, defined)
                active = parent and not taken and value is not False
                stack[-1] = (parent, taken or value is True, unknown or value is None)
            elif kind == "else" and stack:
                parent, taken, unknown = stack[-1]
                active = parent and (not taken or unknown)
            elif kind == "endif" and stack:
                active = stack.pop()[0]
            out.append("")
            continue
        out.append(line if active else "")
    return "\n".join(out)


def included_asm_files(root: Path, source: Path) -> list[str]:
    text = _active_text(source.read_text(encoding="utf-8"), {_version_macro()})
    found: set[str] = set()
    for folder, symbol in INCLUDE.findall(text):
        if not re.fullmatch(r"[A-Za-z0-9_./-]+", folder):
            raise ValueError(f"invalid INCLUDE_ASM path in {source}: {folder}")
        rel = Path(folder) / f"{symbol}.s"
        if (
            rel.is_absolute()
            or ".." in rel.parts
            or rel.parts[:2] != ("asm", "nonmatchings")
        ):
            raise ValueError(f"invalid INCLUDE_ASM path in {source}: {rel}")
        if not (root / rel).is_file():
            raise FileNotFoundError(f"missing INCLUDE_ASM fragment: {rel}")
        found.add(rel.as_posix())
    return sorted(found)
