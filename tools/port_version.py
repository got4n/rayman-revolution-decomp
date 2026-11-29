#!/usr/bin/env python3
"""Port the USA configuration (config/usa) to another retail executable.

The USA build matches, so its linked ELF knows where every function starts and
ends. Each USA function is looked up in the target executable by its
instructions with the address immediates masked out; the matched pairs then
give the target address of every data symbol the code references (hi/lo pairs
and $gp offsets). Everything in config/usa that holds an address is rewritten
with those two maps into config/<version>.

    python3 tools/port_version.py pal --usa-elf build/SLUS_201.38.elf

Symbols the maps cannot place with certainty are still written (at the most
likely address) and listed in config/<version>/revo.port_report.txt, together
with the functions whose code differs from the USA build.
"""
from __future__ import annotations

import argparse
import bisect
import collections
import hashlib
import json
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools" / "buildtools"))
import revo_version  # noqa: E402

FILE_DELTA = 0xFF000
ANCHOR_WORDS = 16
DATA_SECTIONS = (".vutext", ".data", ".vudata", ".rodata", ".gcc_except_table",
                 ".lit4", ".sdata", ".sbss", ".bss")
BSS_SECTIONS = (".sbss", ".bss")
LOAD_STORE = set(range(0x20, 0x40)) | {0x09, 0x0D}
BRANCHES = {0x01, 0x04, 0x05, 0x06, 0x07, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17}


class Elf:
    def __init__(self, path: Path):
        self.path = path
        self.data = path.read_bytes()
        d = self.data
        shoff = struct.unpack_from("<I", d, 32)[0]
        shnum, shstrndx = struct.unpack_from("<HH", d, 48)
        headers = [struct.unpack_from("<10I", d, shoff + 40 * i) for i in range(shnum)]
        names = headers[shstrndx][4]
        self.sections = {}
        self.symbols = []
        for h in headers:
            name = self._str(names + h[0])
            if name and not name.startswith(".DVP.overlay"):
                self.sections[name] = h
        for h in headers:
            if h[1] != 2:
                continue
            strings = headers[h[6]][4]
            for i in range(h[5] // 16):
                n, value, size, info, _, _ = struct.unpack_from("<IIIBBH", d, h[4] + 16 * i)
                self.symbols.append((self._str(strings + n), value, size, info & 15))

    def _str(self, offset: int) -> str:
        return self.data[offset:self.data.index(b"\0", offset)].decode("latin1")

    def vram(self, name: str) -> int:
        return self.sections[name][3]

    def size(self, name: str) -> int:
        return self.sections[name][5]

    def file_offset(self, name: str) -> int:
        return self.sections[name][4]

    def section_of(self, address: int) -> str | None:
        for name in (".text",) + DATA_SECTIONS:
            if name in self.sections and self.vram(name) <= address < self.vram(name) + self.size(name):
                return name
        return None

    def read(self, address: int, size: int) -> bytes | None:
        name = self.section_of(address)
        if name is None or name in BSS_SECTIONS:
            return None
        offset = self.file_offset(name) + address - self.vram(name)
        end = min(offset + size, self.file_offset(name) + self.size(name))
        return self.data[offset:end]

    def words(self, address: int, count: int) -> tuple[int, ...]:
        return struct.unpack(f"<{count}I", self.read(address, 4 * count))

    def gp(self) -> int:
        # crt0: lui $a0, %hi(_gp) at 0x100034, addiu $a0, %lo(_gp) at 0x100048
        hi = self.words(0x100034, 1)[0]
        lo = self.words(0x100048, 1)[0]
        if hi >> 16 != 0x3C04 or lo >> 16 != 0x2484:
            raise SystemExit(f"{self.path}: crt0 does not set $gp the expected way")
        return ((hi & 0xFFFF) << 16) + struct.unpack("<h", struct.pack("<H", lo & 0xFFFF))[0]


def masked(word: int) -> int:
    op = word >> 26
    if op == 0 or op in BRANCHES:
        return word
    if op in (2, 3):
        return op << 26
    return word & 0xFFFF0000


def _align(a: list[int], b: list[int], points: list[int]) -> list[int | None]:
    """Map indices of `a` to indices of `b` where the two sequences agree."""
    import difflib
    blocks = difflib.SequenceMatcher(None, a, b, autojunk=False).get_matching_blocks()
    result = []
    for point in points:
        found = None
        for i, j, size in blocks:
            if i <= point < i + size:
                found = j + point - i
                break
        result.append(found)
    return result


def signed16(value: int) -> int:
    value &= 0xFFFF
    return value - 0x10000 if value & 0x8000 else value


class TextMap:
    """USA function -> target function, by masked instruction match."""

    def __init__(self, usa: Elf, usa_built: Elf, target: Elf):
        text_lo, text_hi = usa.vram(".text"), usa.vram(".text") + usa.size(".text")
        functions = {}
        for name, value, size, kind in usa_built.symbols:
            if kind == 2 and size and text_lo <= value < text_hi:
                functions.setdefault(value, (name, size))
        self.functions = sorted((a, n, s) for a, (n, s) in functions.items())
        self.starts = [a for a, _, _ in self.functions]

        base = target.vram(".text")
        target_words = target.words(base, target.size(".text") // 4)
        target_masked = [masked(w) for w in target_words]
        usa_words = usa.words(text_lo, usa.size(".text") // 4)
        usa_masked = [masked(w) for w in usa_words]
        index = collections.defaultdict(list)
        for i in range(len(target_masked) - 6):
            index[tuple(target_masked[i:i + 6])].append(i)

        # Pass 1: long functions are unambiguous, they anchor the two images.
        anchors = [(0, 0, 0)]
        delta = 0
        for address, name, size in self.functions:
            i, count = (address - text_lo) // 4, size // 4
            if count < ANCHOR_WORDS:
                continue
            wanted = usa_masked[i:i + count]
            j = i + delta
            if target_masked[j:j + count] != wanted:
                candidates = [k for k in index.get(tuple(wanted[:6]), [])
                              if target_masked[k:k + count] == wanted]
                if not candidates:
                    continue
                j = min(candidates, key=lambda k: abs(k - (i + delta)))
            if j < anchors[-1][1] + anchors[-1][2]:
                continue  # out of order: a duplicate elsewhere in the image
            delta = j - i
            anchors.append((i, j, count))
        anchors.append((len(usa_masked), len(target_masked), 0))
        anchored = {text_lo + 4 * i: base + 4 * j for i, j, c in anchors if c}

        def calls_agree(i: int, j: int, count: int) -> bool:
            """j/jal targets must be the same functions on both sides, when known."""
            for x, y in zip(usa_words[i:i + count], target_words[j:j + count]):
                if x >> 26 in (2, 3):
                    there = anchored.get((x & 0x3FFFFFF) << 2)
                    if there is not None and there != (y & 0x3FFFFFF) << 2:
                        return False
            return True

        # Pass 2: between two anchors, align what is left word by word.
        self.matched: dict[int, int] = {}
        self.placed: dict[int, int] = {}
        self.target_sizes: dict[int, int] = {}
        self.changed: list[tuple[int, str, int]] = []
        self.absent: set[int] = set()
        by_index = {(a - text_lo) // 4: (a, n, s) for a, n, s in self.functions}
        anchor_starts = {i: j for i, j, _ in anchors}
        for (i0, j0, c0), (i1, j1, _) in zip(anchors, anchors[1:]):
            if i0 in by_index:
                self.matched[by_index[i0][0]] = base + 4 * j0
            lo_i, lo_j = i0 + c0, j0 + c0
            inside = [f for f in self.functions if lo_i <= (f[0] - text_lo) // 4 < i1]
            if not inside:
                continue
            a, b = usa_masked[lo_i:i1], target_masked[lo_j:j1]
            points = [(f[0] - text_lo) // 4 - lo_i for f in inside]
            mapped = points if a == b else _align(a, b, points)
            claimed = 0  # target functions come in the USA order: no going back
            for k, (f, point, m) in enumerate(zip(inside, points, mapped)):
                address, name, size = f
                count = size // 4
                if m is not None and m < claimed:
                    m = None
                if (m is not None and b[m:m + count] == a[point:point + count]
                        and calls_agree(lo_i + point, lo_j + m, count)):
                    self.matched[address] = base + 4 * (lo_j + m)
                    claimed = m + count
                    continue
                # Same distance from the matched function before it? (Short
                # functions repeat, which can mislead the alignment.)
                if k and inside[k - 1][0] in self.matched:
                    previous = inside[k - 1]
                    guess = (self.matched[previous[0]] - base) // 4 - lo_j + point - points[k - 1]
                    if (claimed <= guess and b[guess:guess + count] == a[point:point + count]
                            and calls_agree(lo_i + point, lo_j + guess, count)):
                        self.matched[address] = base + 4 * (lo_j + guess)
                        claimed = guess + count
                        continue
                self.changed.append(f)
                if m is None:
                    # Start right after whatever precedes it in the target,
                    # at the alignment functions get (8 bytes).
                    if k == 0:
                        previous_end = 0
                    else:
                        previous = inside[k - 1]
                        known = self.matched.get(previous[0])
                        previous_end = None if known is None else (known - base) // 4 - lo_j + previous[2] // 4
                    if previous_end is not None:
                        m = previous_end + ((lo_j + previous_end) & 1)
                if m is not None:
                    self.placed[address] = base + 4 * (lo_j + m)
            # sizes of changed functions: up to whatever follows them
            for k, f in enumerate(inside):
                if f[0] in self.placed:
                    following = inside[k + 1][0] if k + 1 < len(inside) else None
                    nxt = (self.matched.get(following) or self.placed.get(following)) if following else base + 4 * j1
                    if nxt is not None:
                        self.target_sizes[f[0]] = nxt - self.placed[f[0]]
                        if nxt <= self.placed[f[0]]:
                            self.absent.add(f[0])

        # Functions the target links elsewhere (another object order): find
        # them anywhere, preferring the spot right after the function that
        # precedes them in the USA build.
        claimed_starts = set(self.matched.values())
        moved = True
        while moved:
            moved = False
            still = []
            for k, f in enumerate(self.functions):
                address, name, size = f
                if address in self.matched:
                    continue
                count = size // 4
                i = (address - text_lo) // 4
                wanted = usa_masked[i:i + count]
                hits = []
                if k:
                    prev, _, psize = self.functions[k - 1]
                    if prev in self.matched and prev + psize <= address <= prev + psize + 12:
                        after = (self.matched[prev] - base) // 4 + psize // 4
                        gap = (address - prev - psize) // 4
                        pads = [gap] + ([p for p in range(4) if p != gap] if count >= 6 else [])
                        for pad in pads:
                            j = after + pad
                            if target_masked[j:j + count] == wanted and calls_agree(i, j, count):
                                hits = [j]
                                break
                if not hits and count >= 6:
                    found = [j for j in index.get(tuple(wanted[:6]), [])
                             if target_masked[j:j + count] == wanted and base + 4 * j not in claimed_starts]
                    if len(found) == 1 and calls_agree(i, found[0], count):
                        hits = found
                if hits:
                    self.matched[address] = base + 4 * hits[0]
                    claimed_starts.add(base + 4 * hits[0])
                    self.placed.pop(address, None)
                    self.target_sizes.pop(address, None)
                    moved = True
        self.changed = [f for f in self.changed if f[0] not in self.matched]
        self.absent -= set(self.matched)

        # Short functions can be byte-identical once masked (two one-line
        # wrappers around different callees). Settle them by what they call.
        everything = {**self.placed, **self.matched}

        def agree(usa_start: int, target_start: int, count: int) -> bool:
            i, j = (usa_start - text_lo) // 4, (target_start - base) // 4
            for x, y in zip(usa_words[i:i + count], target_words[j:j + count]):
                if x >> 26 in (2, 3):
                    callee = (x & 0x3FFFFFF) << 2
                    if callee in self.absent_hint or (callee in everything and everything[callee] != (y & 0x3FFFFFF) << 2):
                        return False
            return True

        self.absent_hint = {a for a, _, _ in self.changed if a not in self.placed}
        changed_set = {a for a, _, _ in self.changed}
        sizes = {a: sz for a, _, sz in self.functions}
        for address, name, size in self.functions:
            if address not in self.matched or size // 4 >= ANCHOR_WORDS:
                continue
            target = self.matched[address]
            if agree(address, target, size // 4):
                continue
            body = usa_masked[(address - text_lo) // 4:(address - text_lo + size) // 4]
            for other in changed_set:
                o = (other - text_lo) // 4
                if sizes[other] == size and usa_masked[o:o + size // 4] == body and agree(other, target, size // 4):
                    del self.matched[address]
                    self.matched[other] = target
                    self.placed.pop(other, None)
                    self.changed = [f for f in self.changed if f[0] != other] + [(address, name, size)]
                    changed_set = {a for a, _, _ in self.changed}
                    self.absent.discard(other)
                    self.absent.add(address)
                    break

        self.splitting = False
        self.identical = {
            a for a, n, s in self.functions if a in self.matched
            and usa_words[(a - text_lo) // 4:(a - text_lo + s) // 4]
            == target_words[(self.matched[a] - base) // 4:(self.matched[a] - base + s) // 4]
        }

    def refine_by_units(self, units: list[tuple[int, int]], usa: Elf, target: Elf) -> None:
        """Each object file moves as a block: re-place its functions with it.

        `units` are the USA text splits (start, end). A unit's offset in the
        target is the one most of its matched code agrees on; functions that
        matched somewhere else (tiny look-alikes) or not at all are re-placed
        from the unit's own order.
        """
        text_lo = usa.vram(".text")
        base = target.vram(".text")
        usa_masked = [masked(w) for w in usa.words(text_lo, usa.size(".text") // 4)]
        target_masked = [masked(w) for w in target.words(base, target.size(".text") // 4)]
        self.unit_delta: dict[int, int] = {}
        for start, end in units:
            inside = [f for f in self.functions if start <= f[0] < end]
            votes = collections.Counter()
            for address, _, size in inside:
                if address in self.matched:
                    votes[self.matched[address] - address] += size
            if not votes and inside:
                # Nothing matched alone (stubs): look for the unit as a whole
                # shortly after where the previous unit ended in the target.
                previous = [f for f in self.functions if f[0] < start and f[0] in self.matched]
                if previous:
                    p_addr, _, p_size = previous[-1]
                    lo = (self.matched[p_addr] + p_size - base) // 4
                    block = usa_masked[(start - text_lo) // 4:(inside[-1][0] + inside[-1][2] - text_lo) // 4]
                    for j in range(lo, min(lo + 0x800, len(target_masked) - len(block))):
                        if target_masked[j:j + len(block)] == block:
                            votes[base + 4 * j - start] += 1
                            break
            if not votes:
                continue
            delta = votes.most_common(1)[0][0]
            self.unit_delta[start] = delta
            cursor = None  # target address just after the previous function
            previous_end = None  # USA address just after the previous function
            last = None    # last target start placed in this unit
            span = end - start + 0x1000
            for address, name, size in inside:
                count = size // 4
                i = (address - text_lo) // 4
                guesses = []
                gap_usa = address - previous_end if previous_end is not None else 0
                previous_end = address + size
                current = self.matched.get(address)
                if (current is not None and (last is None or current > last)
                        and abs(current - (address + delta)) <= span):
                    guesses.append(current)  # in order and near the unit: keep it
                guesses.append(address + delta)
                if cursor is not None:
                    guesses.append(cursor + gap_usa)
                    if count >= 6:
                        guesses += [cursor + pad for pad in (0, 4, 8, 12) if pad != gap_usa]
                hit = None
                taken = {t for a, t in self.matched.items() if a != address}
                for g in guesses:
                    j = (g - base) // 4
                    if g not in taken and target_masked[j:j + count] == usa_masked[i:i + count]:
                        hit = g
                        break
                if hit is not None:
                    self.matched[address] = hit
                    self.placed.pop(address, None)
                    self.absent.discard(address)
                    cursor = hit + size
                    last = hit
                    continue
                if address in self.placed and abs(self.placed[address] - (address + delta)) > span:
                    del self.placed[address]  # a guess from far away, not this unit
                    self.target_sizes.pop(address, None)
                if address in self.placed and (last is None or self.placed[address] > last):
                    if address not in {f[0] for f in self.changed}:
                        self.changed.append((address, name, size))
                    self.matched.pop(address, None)
                    last = self.placed[address]
                    cursor = None
                    continue
                self.matched.pop(address, None)
                if address not in {f[0] for f in self.changed}:
                    self.changed.append((address, name, size))
                if cursor is not None:
                    self.placed[address] = cursor + (cursor & 4)
                    cursor = None  # size unknown until something matches again
        self.changed = sorted({f for f in self.changed if f[0] not in self.matched})
        # sizes of changed functions: up to the next placed or matched start
        everything = sorted(set(self.matched.values()) | set(self.placed.values()))
        for address, _, _ in self.changed:
            if address in self.placed:
                start = self.placed[address]
                k = bisect.bisect_right(everything, start)
                if k < len(everything):
                    self.target_sizes[address] = everything[k] - start

    def place_by_calls(self, usa: Elf, target: Elf) -> None:
        """Changed functions nobody could place: ask the code that calls them."""
        starts = {a for a, _, _ in self.functions}
        sizes = {a: s for a, _, s in self.functions}
        votes: dict[int, collections.Counter] = collections.defaultdict(collections.Counter)
        for address, _, size in self.functions:
            if address not in self.matched:
                continue
            for x, y in zip(usa.words(address, size // 4), target.words(self.matched[address], size // 4)):
                if x >> 26 == 3 and y >> 26 == 3:
                    callee = (x & 0x3FFFFFF) << 2
                    if callee in starts:
                        votes[callee][(y & 0x3FFFFFF) << 2] += 1
        # a short look-alike matched in the wrong place: its callers know better
        text_lo, base = usa.vram(".text"), target.vram(".text")
        claimed = {t: a for a, t in self.matched.items()}
        for callee, counter in list(votes.items()):
            if callee not in self.matched:
                continue
            where, count = counter.most_common(1)[0]
            unanimous = count == sum(counter.values())
            if where == self.matched[callee] or count < 2 or count * 4 < sum(counter.values()) * 3:
                continue
            if sizes[callee] // 4 >= ANCHOR_WORDS and not (unanimous and count >= 3):
                continue
            n = sizes[callee] // 4
            if [masked(w) for w in usa.words(callee, n)] != [masked(w) for w in target.words(where, n)]:
                continue
            here = self.matched[callee]
            other = claimed.get(where)
            if other is not None:
                # its twin sits there: swap only if nothing says the twin belongs there
                twin = votes.get(other)
                if twin and twin.most_common(1)[0][0] == where:
                    continue
                self.matched[other] = here
                claimed[here] = other
            else:
                del claimed[here]
            self.matched[callee] = where
            claimed[where] = callee
        votes = {c: v for c, v in votes.items() if c not in self.matched}
        for callee, counter in votes.items():
            where, count = counter.most_common(1)[0]
            if count * 2 > sum(counter.values()):
                self.placed[callee] = where
                self.absent.discard(callee)
                if callee not in {f[0] for f in self.changed}:
                    self.changed.append(next(f for f in self.functions if f[0] == callee))
        everything = sorted(set(self.matched.values()) | set(self.placed.values()))
        for address, _, _ in self.changed:
            if address in self.placed:
                k = bisect.bisect_right(everything, self.placed[address])
                if k < len(everything):
                    self.target_sizes[address] = everything[k] - self.placed[address]

    def function_at(self, address: int):
        k = bisect.bisect_right(self.starts, address) - 1
        if k < 0:
            return None
        start, name, size = self.functions[k]
        return (start, name, size) if address < start + size else (start, name, None)

    def translate(self, address: int) -> tuple[int | None, str]:
        found = self.function_at(address)
        if found is None:
            return None, "before the first function"
        start, name, size = found
        if start in self.matched:
            return self.matched[start] + address - start, "" if size else "in padding after a function"
        if start in self.absent:
            if address == start and self.splitting:
                return self.placed[start], f"{name} is not in the target, split moved to what follows"
            return None, f"{name} is not in the target"
        if start in self.placed:
            note = f"changed function {name}" if address == start else f"inside changed function {name}"
            return self.placed[start] + address - start, note
        return None, f"inside changed function {name}, start unknown"


class DataMap:
    """USA data address -> target address, voted from code references."""

    def __init__(self, usa: Elf, target: Elf, text: TextMap):
        self.usa, self.target = usa, target
        votes: dict[int, collections.Counter] = collections.defaultdict(collections.Counter)
        usa_gp, target_gp = usa.gp(), target.gp()
        self.gp = (usa_gp, target_gp)
        gp_sources: set[int] = set()  # $gp offsets are always addresses

        def vote(a: tuple[int, ...], b: tuple[int, ...]) -> None:
            hi_a: dict[int, int] = {}
            hi_b: dict[int, int] = {}
            forget = 0  # a call happened: drop the his once its delay slot is done
            for x, y in zip(a, b):
                if forget == 1:
                    hi_a.clear()
                    hi_b.clear()
                forget = max(0, forget - 1)
                op, rs, rt = x >> 26, (x >> 21) & 31, (x >> 16) & 31
                if op == 0x0F:
                    hi_a[rt], hi_b[rt] = (x & 0xFFFF) << 16, (y & 0xFFFF) << 16
                    continue
                if op in LOAD_STORE:
                    low = (lambda w: w & 0xFFFF) if op == 0x0D else signed16
                    if rs == 28:
                        votes[usa_gp + signed16(x)][target_gp + signed16(y)] += 1
                        gp_sources.add(usa_gp + signed16(x))
                    elif rs in hi_a:
                        votes[(hi_a[rs] + low(x)) & 0xFFFFFFFF][(hi_b[rs] + low(y)) & 0xFFFFFFFF] += 1
                    if op not in range(0x28, 0x40) and rt != rs:
                        hi_a.pop(rt, None)
                        hi_b.pop(rt, None)
                elif op == 0:
                    hi_a.pop((x >> 11) & 31, None)
                    hi_b.pop((x >> 11) & 31, None)
                elif op in (2, 3):
                    forget = 2

        import difflib
        for address, _, size in text.functions:
            if address in text.matched:
                vote(usa.words(address, size // 4), target.words(text.matched[address], size // 4))
            elif address in text.placed and text.target_sizes.get(address, 0) > 0:
                # Changed code: pair up the instructions that still agree.
                a = usa.words(address, size // 4)
                b = target.words(text.placed[address], text.target_sizes[address] // 4)
                matcher = difflib.SequenceMatcher(None, [masked(w) for w in a], [masked(w) for w in b], autojunk=False)
                for i, j, n in matcher.get_matching_blocks():
                    if n:
                        vote(a[i:i + n], b[j:j + n])

        pairs = {}
        strength: dict[int, int] = {}
        for source, counter in votes.items():
            section = usa.section_of(source)
            if section not in DATA_SECTIONS:
                continue
            destination = counter.most_common(1)[0][0]
            moved = target.vram(section) != usa.vram(section)
            # A section's contents move by about as much as its start and its
            # end do; anything far outside that is a constant, not an address.
            ends = (target.vram(section) - usa.vram(section),
                    target.vram(section) + target.size(section) - usa.vram(section) - usa.size(section))
            plausible = min(ends) - 0x2000 <= destination - source <= max(ends) + 0x2000
            if (target.section_of(destination) == section and plausible
                    and not (moved and destination == source)):
                pairs[source] = destination
                strength[source] = counter[destination]
        # Drop outliers: a delta that neither neighbour shares is a constant
        # that only looked like an address (lui/ori pairs, stale registers).
        keys = sorted(pairs)
        delta = [pairs[k] - k for k in keys]
        self.exact = {}
        for i, key in enumerate(keys):
            near = {delta[j] for j in (i - 1, i + 1) if 0 <= j < len(keys)}
            if delta[i] in near or not near or strength[key] >= 3 or key in gp_sources:
                self.exact[key] = pairs[key]
        self.keys = sorted(self.exact)

    def translate(self, address: int, length: int = 16) -> tuple[int | None, str]:
        if address in self.exact:
            return self.exact[address], ""
        section = self.usa.section_of(address)
        if section is None:
            return None, "outside every section"
        lo, hi = self.usa.vram(section), self.usa.vram(section) + self.usa.size(section)
        k = bisect.bisect_left(self.keys, address)
        deltas = []
        for j in (k - 1, k):
            if 0 <= j < len(self.keys) and lo <= self.keys[j] < hi:
                deltas.append(self.exact[self.keys[j]] - self.keys[j])
        if not deltas:
            deltas = [self.target.vram(section) - lo]
        deltas = list(dict.fromkeys(deltas))
        if section not in BSS_SECTIONS:
            original = self.usa.read(address, length)
            agreeing = [d for d in deltas if self.same_contents(original, self.target.read(address + d, len(original)))]
            if len(agreeing) == 1:
                return address + agreeing[0], ""
            found = self.search(address, original, deltas)
            if found is not None:
                return found
            if len(deltas) == 1:
                return address + deltas[0], "" if agreeing else "contents differ"
            return address + deltas[0], "between two shifts, contents do not settle it"
        if len(deltas) == 1:
            return address + deltas[0], ""
        return address + deltas[0], "bss between two shifts"

    def search(self, address: int, original: bytes, deltas: list[int]):
        """Look for the USA bytes near where they should be; strings move."""
        original = self.usa.read(address, 256) or original
        end = original.find(b"\0")
        if end < 4 or not all(32 <= c < 127 or c in (9, 10, 13) for c in original[:end]):
            return None  # only text is distinctive enough to search for
        needle = original[:end + 1]
        lo = address + min(deltas) - 0x400
        hi = address + max(deltas) + 0x400
        window = self.target.read(lo, hi - lo) or b""
        hits = []
        start = window.find(needle)
        while start >= 0:
            if start == 0 or window[start - 1] == 0:
                hits.append(lo + start)
            start = window.find(needle, start + 1)
        if not hits:
            return None  # the text changed: fall back to the shifts
        best = min(hits, key=lambda h: abs(h - address - deltas[0]))
        return best, "" if len(hits) == 1 else "string found more than once"

    def same_contents(self, a: bytes, b: bytes | None) -> bool:
        """Equal bytes, letting aligned words that point into the image move."""
        if b is None or len(a) != len(b):
            return False
        if a == b:
            return True
        if len(a) % 4:
            return False
        for x, y in zip(struct.unpack(f"<{len(a) // 4}I", a), struct.unpack(f"<{len(b) // 4}I", b)):
            if x != y and (self.usa.section_of(x) is None or self.usa.section_of(x) != self.target.section_of(y)):
                return False
        return True


class Porter:
    def __init__(self, version: revo_version.Version, usa_built: Path):
        self.version = version
        self.usa_version = revo_version.VERSIONS["usa"]
        self.usa = Elf(ROOT / self.usa_version.iso)
        self.target = Elf(ROOT / version.iso)
        built = Elf(usa_built)
        if built.read(self.usa.vram(".text"), 0x100) != self.usa.read(self.usa.vram(".text"), 0x100):
            raise SystemExit(f"{usa_built} is not a USA build")
        self.built = built
        self.text = TextMap(self.usa, built, self.target)
        self.text.refine_by_units(self.usa_units(), self.usa, self.target)
        self.text.place_by_calls(self.usa, self.target)
        self.data = DataMap(self.usa, self.target, self.text)
        self.notes: dict[str, list[str]] = collections.defaultdict(list)
        self.fatal: list[str] = []

    def find_asm_units(self) -> set[str]:
        """C units this version takes from the retail assembly for now.

        With "auto_asm" in revo.port.json: every C unit holding a changed
        function or target code no USA function accounts for. Plus the
        units listed in "asm_units" by hand, minus those in "c_units"."""
        chosen = set(self.settings.get("asm_units", []))
        if not self.settings.get("auto_asm"):
            return chosen - set(self.settings.get("c_units", []))
        text = (ROOT / self.usa_version.yaml).read_text(encoding="utf-8")
        units = [(int(o, 16) + FILE_DELTA, kind, name) for o, kind, name in
                 re.findall(r"^\s*- \[0x([0-9A-Fa-f]+), (asm|c|cpp), ([\w./+-]+)\]", text, re.M)]
        end = self.usa.vram(".text") + self.usa.size(".text")
        changed = {a for a, _, _ in self.text.changed}
        # target code covered by some USA function
        cover = []
        for address, _, size in self.text.functions:
            if address in self.text.matched:
                cover.append((self.text.matched[address], self.text.matched[address] + size))
        cover.sort()
        for (start, kind, name), nxt in zip(units, [u[0] for u in units[1:]] + [end]):
            if kind == "asm":
                continue
            inside = [f for f in self.text.functions if start <= f[0] < nxt]
            if any(f[0] in changed for f in inside):
                chosen.add(name)
                continue
            # holes in the unit's target span
            targets = sorted((self.text.matched[f[0]], self.text.matched[f[0]] + f[2]) for f in inside
                             if f[0] in self.text.matched)
            if not targets:
                chosen.add(name)
                continue
            cursor = targets[0][0]
            for a, b in targets:
                if a > cursor + 12:
                    chosen.add(name)
                    break
                cursor = max(cursor, b)
            # code right after the unit that no USA function accounts for,
            # unless a unit only this version has starts there
            if any(cursor <= start <= cursor + 12 for start, _, _ in self.extra_splits()):
                continue
            later = [a for a, _ in cover if a >= cursor]
            if later and later[0] > cursor + 12:
                chosen.add(name)
        # units whose VERSION_<x> C has been written: back to C
        return chosen - set(self.settings.get("c_units", []))

    def usa_units(self) -> list[tuple[int, int]]:
        text = (ROOT / self.usa_version.yaml).read_text(encoding="utf-8")
        offsets = [int(m, 16) + FILE_DELTA for m in re.findall(r"^\s*- \[0x([0-9A-Fa-f]+), (?:asm|c|cpp)", text, re.M)]
        end = self.usa.vram(".text") + self.usa.size(".text")
        return list(zip(offsets, offsets[1:] + [end]))

    def address(self, address: int, what: str, length: int = 16) -> int:
        section = self.usa.section_of(address)
        if section == ".text":
            result, note = self.text.translate(address)
        elif section is not None:
            result, note = self.data.translate(address, length)
        else:
            return address  # hardware registers, scratchpad, absolute constants
        self.last_certain = not note
        if result is None:
            self.notes["unplaced"].append(f"{what} 0x{address:08X}: {note}")
            return None
        if note:
            self.notes["uncertain"].append(f"{what} 0x{address:08X} -> 0x{result:08X}: {note}")
        return result

    # -- config files ---------------------------------------------------
    def port_symbol_lines(self, text: str, pattern: re.Pattern, label: str) -> str:
        placed: dict[int, list[tuple[int, bool]]] = collections.defaultdict(list)
        for match in pattern.finditer(text):
            value = int(match["addr"], 16)
            new = self.address(value, f"{label} {match['name']}")
            if new is not None:
                placed[new].append((value, self.last_certain))
        # Two USA addresses landing on one target address: the uncertain
        # ones are the guesses, drop them.
        dropped = set()
        for new, sources in placed.items():
            values = sorted({v for v, _ in sources})
            if len(values) < 2:
                continue
            sure = sorted({v for v, certain in sources if certain})
            keep = sure[0] if sure else None  # one owner per target address
            dropped |= {v for v in values if v != keep}
        self.notes = collections.defaultdict(list, {k: v[:] for k, v in self.notes.items()})

        def replace(match: re.Match) -> str:
            name, value = match["name"], int(match["addr"], 16)
            size = re.search(r"size:(0x[0-9A-Fa-f]+)", match.string[match.end():match.string.find("\n", match.end())])
            length = int(size[1], 16) if size else 16
            new = None if value in dropped else self.address(value, f"{label} {name}", length)
            if value in dropped:
                self.notes["unplaced"].append(f"{label} {name} 0x{value:08X}: collides with a proven symbol")
            if new is None:
                return f"{match['head']}{match['addr']}  /* PORT: not in {self.version.basename} */"
            return f"{match['head']}0x{new:0{len(match['addr']) - 2}X}"
        ported = pattern.sub(replace, text)
        # Lines the maps could not place are disabled rather than left at a USA address.
        out = []
        for line in ported.splitlines(keepends=True):
            if "/* PORT: not in" in line and not line.lstrip().startswith(("/* PORT", "// PORT")):
                body = line.rstrip("\n").replace(f"  /* PORT: not in {self.version.basename} */", "")
                body = body.strip()
                if label == "undefined":  # a linker script: C comments only
                    line = f"/* PORT: not in {self.version.basename}: {body} */\n"
                else:
                    line = f"// PORT: not in {self.version.basename}: {body}\n"
            out.append(line)
        return "".join(out)

    def port_auto_aliases(self, text: str, symbols: str) -> str:
        """`x = D_00393380;` names an address only splat's USA output knew."""
        defined = set(re.findall(r"^\s*([\w.$]+)\s*=", symbols, re.M))
        defined |= set(re.findall(r"PROVIDE\(\s*([\w.$]+)\s*=", text))
        defined |= set(re.findall(r"^\s*([\w.$]+)\s*=", text, re.M))

        def replace(match: re.Match) -> str:
            name, prefix, value = match[2], match[3], int(match[4], 16)
            if name in defined:
                return match[0]
            new = self.address(value, f"alias target {name}")
            if new is None:
                return f"/* PORT: not in {self.version.basename}: {match[0].strip()} */"
            return f"{match[1]}0x{new:08X};"
        return re.sub(r"^(\s*[\w.$]+\s*=\s*)((D|jtbl|func)_([0-9A-F]{8}));", replace, text, flags=re.M)

    def add_local_symbols(self, text: str) -> str:
        """Symbols only this version has: "symbols" in revo.port.json, name -> address.

        A ported line at the same address gives way to the local name."""
        local = {name: int(value, 16) for name, value in self.settings.get("symbols", {}).items()}
        if not local:
            return text
        addresses = set(local.values())
        kept = [line for line in text.splitlines()
                if not ((m := re.match(r"^\s*([\w.$]+)\s*=\s*(0x[0-9A-Fa-f]+)", line))
                        and (int(m[2], 16) in addresses or m[1] in local))]
        kept += [f"{name} = 0x{value:08X}; // {self.version.name} only" for name, value in sorted(local.items())]
        return "\n".join(kept) + "\n"

    def shadow_auto_names(self, ported: str, others: list[str]) -> str:
        """Name target addresses that splat would otherwise call D_<addr>.

        A USA symbol such as D_00393918 keeps its name but moves. If the
        target has something else at 0x00393918, splat names that D_00393918
        too and the two clash; give it a name of its own first.
        """
        auto = re.compile(r"\b(D|jtbl)_([0-9A-F]{8})\b")
        names = set(re.findall(r"^\s*([\w.$]+)\s*=", ported, re.M))
        taken = {int(v, 16) for v in re.findall(r"^\s*[\w.$]+\s*=\s*(0x[0-9A-Fa-f]+)", ported, re.M)}
        moved = set()
        for text in [ported, *others]:
            for prefix, value in auto.findall(text):
                moved.add((prefix, int(value, 16)))
        extra = []
        # Every function of the USA build, so pointers to them in the target
        # data get the names the C code uses.
        counts = collections.Counter(n for _, n, _ in self.text.functions)
        functions = []
        for address, name, _ in self.text.functions:
            if name in names or counts[name] > 1 or address in self.text.absent:
                continue
            new, note = self.text.translate(address)
            if new is not None and (not note or note.startswith("changed function")) and new not in taken:
                functions.append(f"{name} = 0x{new:08X}; // type:func")
                taken.add(new)
        # zero-sized function labels inside other functions (splat would
        # otherwise invent func_<target address> names for them)
        for name, value, size, kind in self.built.symbols:
            if kind != 2 or size or name in names or counts.get(name, 0) or not name.startswith("func_"):
                continue
            if self.usa.section_of(value) != ".text":
                continue
            new, note = self.text.translate(value)
            if new is not None and not note and new not in taken:
                functions.append(f"{name} = 0x{new:08X}; // type:func")
                taken.add(new)
                counts[name] = 1
        if functions:
            extra += ["", "// Functions of the USA build that config/usa does not list"] + functions
            names |= {line.split(" ", 1)[0] for line in functions}
        # Names the C code uses that only splat's USA output defined.
        used = set()
        # units only one version has (this one or another) name that version's own addresses
        own = {ROOT / "src" / f"{name}.c" for _, _, name in self.extra_splits()}
        for settings in sorted(ROOT.glob("config/*/revo.port.json")):
            rows = json.loads(settings.read_text(encoding="utf-8")).get("extra_splits", [])
            own |= {ROOT / "src" / f"{row['name']}.c" for row in rows}
        for path in [*(ROOT / "src").rglob("*.c"), *(ROOT / "src").rglob("*.cpp"),
                     *(ROOT / "include").rglob("*.h")]:
            if path in own:
                continue
            used |= set(re.findall(r"\b(?:D|jtbl)_[0-9A-F]{8}\b", path.read_text(encoding="utf-8", errors="replace")))
        defined_elsewhere = set()
        for text in others[:1]:
            defined_elsewhere |= set(re.findall(r"(?:PROVIDE\(\s*|^\s*|\")([\w.$]+)\"?\s*[=:]", text, re.M))
        data = []
        for name in sorted(used - names - defined_elsewhere):
            value = int(name.split("_")[1], 16)
            new = self.address(value, f"C name {name}")
            if new is not None:
                data.append(f"{name} = 0x{new:08X};")
                taken.add(new)
                moved.add((name.split("_")[0], value))
        if data:
            extra += ["", "// Automatic USA names the C code refers to"] + data
            names |= {line.split(" ", 1)[0] for line in data}
        # func_<addr> too, where the target calls something at that address
        base = self.target.vram(".text")
        calls = {((w & 0x3FFFFFF) << 2) for w in self.target.words(base, self.target.size(".text") // 4)
                 if w >> 26 == 3}
        covered = sorted((self.text.matched[a], self.text.matched[a] + sz)
                         for a, _, sz in self.text.functions if a in self.text.matched)
        starts = [c[0] for c in covered]

        def inside_known_code(value: int) -> bool:
            k = bisect.bisect_right(starts, value) - 1
            return k >= 0 and value < covered[k][1]

        for name in re.findall(r"^\s*(func_([0-9A-F]{8}))\s*=", ported, re.M):
            value = int(name[1], 16)
            if value in taken or self.target.section_of(value) != ".text":
                continue
            if value in calls or not inside_known_code(value):
                moved.add(("func", value))
        extra.append("")
        extra.append("// Target addresses whose automatic name is a USA symbol's name")
        for prefix, value in sorted(moved, key=lambda x: x[1]):
            in_text = self.target.section_of(value) == ".text"
            if value in taken or self.target.section_of(value) is None or (in_text and prefix != "func"):
                continue
            name = f"{prefix}_{value:08X}_{self.version.name}"
            if name not in names:
                extra.append(f"{name} = 0x{value:08X};" + (" // type:func" if prefix == "func" else ""))
        return ported.rstrip("\n") + "\n" + "\n".join(extra) + "\n"

    def port_yaml(self, text: str) -> str:
        usa, target, v = self.usa, self.target, self.version
        files = {usa.file_offset(n): target.file_offset(n) for n in DATA_SECTIONS if n not in BSS_SECTIONS}
        usa_end = usa.file_offset(".sdata") + usa.size(".sdata")
        target_end = target.file_offset(".sdata") + target.size(".sdata")
        files[usa_end] = target_end
        files[len(usa.data)] = len(target.data)
        memory_end = lambda e: max(e.vram(n) + e.size(n) for n in BSS_SECTIONS)
        bss_usa = memory_end(usa) - (usa.vram(".sdata") + usa.size(".sdata"))
        bss_target = memory_end(target) - (target.vram(".sdata") + target.size(".sdata"))
        sha1 = hashlib.sha1(target.data).hexdigest()
        replacements = [
            (r"^name: .*$", f"name: Rayman Revolution ({v.region})"),
            (r"^sha1: .*$", f"sha1: {sha1}"),
            (r"SLUS_201\.38", v.basename),
            (r"config/usa/", f"{v.config_dir}/"),
            (r"(gp_value:\s*)0x[0-9A-Fa-f]+", rf"\g<1>0x{target.gp():x}"),
            (r"(bss_size:\s*)0x[0-9A-Fa-f]+", rf"\g<1>0x{bss_target:X}"),
            (r"(vram: )0x00393F00", rf"\g<1>0x{target.vram('.sbss'):08X}"),
            (r"(vram: )0x00394100", rf"\g<1>0x{target.vram('.bss'):08X}"),
        ]
        assert bss_usa == 0x7E97C, hex(bss_usa)
        for pattern, value in replacements:
            text = re.sub(pattern, value, text, flags=re.M)

        def subsegment(match: re.Match) -> str:
            offset = int(match[2], 16)
            if offset in files:
                new = files[offset]
            else:
                self.text.splitting = True
                moved = self.address(offset + FILE_DELTA, f"split{match[3] or ''}")
                self.text.splitting = False
                unit = offset + FILE_DELTA
                if unit in self.text.unit_delta and (
                        moved is None or abs(moved - unit - self.text.unit_delta[unit]) > 0x1000):
                    # the unit moves as a block, whatever its first function does
                    moved = unit + self.text.unit_delta[unit]
                if moved is None and (match[3] or "").startswith(", asm,"):
                    # splat disassembles the target anyway: drop the split,
                    # its code (if any) goes with the unit before it
                    self.notes["data"].append(f"split{match[3]} dropped: its code is not in the target where expected")
                    return "#DROP#"
                if moved is None:
                    self.fatal.append(f"split{match[3]} at 0x{offset:X} has no place in {self.version.basename}")
                    return match[0]
                new = moved - FILE_DELTA
            return f"{match[1]}0x{new:0{len(match[2])}X}{match[3] or ''}]"
        text = re.sub(r"^(\s*- \[)0x([0-9A-Fa-f]+)((?:,[^\]]*)?)\]", subsegment, text, flags=re.M)
        text = re.sub(r"^.*#DROP#.*\n", "", text, flags=re.M)
        text = self.add_extra_splits(text)
        for name in sorted(self.asm_units):
            text, count = re.subn(rf"(- \[0x[0-9A-Fa-f]+, )(?:c|cpp)(, {re.escape(name)}\])", r"\1asm\2", text)
            if not count:
                self.fatal.append(f"asm unit {name} is not a C split")
        return self.sort_text_splits(text)

    def extra_splits(self) -> list[tuple[int, str, str]]:
        """Units only this version has: "extra_splits" in revo.port.json,
        [{"address": "0x...", "type": "asm", "name": "..."}], by vram."""
        return [(int(row["address"], 16), row.get("type", "asm"), row["name"])
                for row in self.settings.get("extra_splits", [])]

    def add_extra_splits(self, text: str) -> str:
        lines = text.split("\n")
        for address, kind, name in self.extra_splits():
            anchor = next(k for k, line in enumerate(lines) if re.match(r"^\s*- \[0x[0-9A-Fa-f]+, (asm|c|cpp), ", line))
            indent = re.match(r"^(\s*)", lines[anchor])[1]
            lines.insert(anchor, f"{indent}- [0x{address - FILE_DELTA:06X}, {kind}, {name}]")
        return "\n".join(lines)

    def sort_text_splits(self, text: str) -> str:
        """The target may link the objects in another order: follow it."""
        lines = text.split("\n")
        split = re.compile(r"^\s*- \[0x([0-9A-Fa-f]+), (asm|c|cpp), ")
        rows = [k for k, line in enumerate(lines) if split.match(line)]
        if not rows:
            return text
        first, last = rows[0], rows[-1]
        block = [lines[k] for k in range(first, last + 1)]
        entries = [line for line in block if split.match(line)]
        others = [line for line in block if not split.match(line) and line.strip()]
        if others:
            return text  # comments or blank-free layout we do not know how to keep
        ordered = sorted(entries, key=lambda line: int(split.match(line)[1], 16))
        if ordered != entries:
            moves = sum(1 for a, b in zip(entries, ordered) if a != b)
            self.notes["data"].append(f"text splits reordered to the target's link order ({moves} lines move)")
        starts = [int(split.match(line)[1], 16) for line in ordered]
        for a, b in zip(starts, starts[1:]):
            if a == b:
                self.fatal.append(f"two text splits start at 0x{a:X}")
        return "\n".join(lines[:first] + ordered + lines[last + 1:])

    def port_reloc_addrs(self, text: str) -> str:
        units = [(int(o, 16) + FILE_DELTA, name) for o, name in re.findall(
            r"^\s*- \[0x([0-9A-Fa-f]+), (?:asm|c|cpp), ([\w./+-]+)\]",
            (ROOT / self.usa_version.yaml).read_text(encoding="utf-8"), re.M)]
        unit_starts = [u[0] for u in units]

        def replace(match: re.Match) -> str:
            usa_address = int(match[1], 16) + FILE_DELTA
            k = bisect.bisect_right(unit_starts, usa_address) - 1
            if k >= 0 and units[k][1] in self.asm_units:
                # that unit is disassembled from the target: splat symbolizes it
                return f"// PORT: asm in {self.version.basename}: rom:0x{match[1]}"
            new = self.address(usa_address, "reloc")
            if new is None:
                return f"// PORT: not in {self.version.basename}: rom:0x{match[1]}"
            # the forced relocation must still sit on the kind of instruction it describes
            kind = re.search(r"reloc:(\w+)", match.string[match.end():match.string.find("\n", match.end())] + " ")
            op = self.target.words(new, 1)[0] >> 26 if self.target.section_of(new) == ".text" else None
            if kind and op is not None and (
                    (kind[1] == "MIPS_HI16" and op != 0x0F) or
                    (kind[1] == "MIPS_LO16" and op not in LOAD_STORE)):
                self.notes["unplaced"].append(f"reloc rom:0x{match[1]}: target instruction is not a {kind[1]} one")
                return f"// PORT: not in {self.version.basename}: rom:0x{match[1]}"
            return f"rom:0x{new - FILE_DELTA:X}"
        return re.sub(r"rom:0x([0-9A-Fa-f]+)", replace, text)

    def port_aliases(self, text: str) -> str:
        document = json.loads(text)
        for name, row in document["aliases"].items():
            new = self.address(int(row["address"], 16), f"alias {name}")
            if new is None:
                self.fatal.append(f"alias {name} has no place in {self.version.basename}")
                continue
            row["address"] = f"0x{new:08X}"
        return json.dumps(document, indent=2) + "\n"

    def port_ranges(self, text: str, label: str) -> str:
        document = json.loads(text)
        asm_tus = {"main/" + name.rsplit("/", 1)[-1] for name in self.asm_units}
        document["ranges"] = [r for r in document["ranges"] if r["tu"] not in asm_tus]
        for row in document["ranges"]:
            old = row["start"]
            start = self.find_range(row)
            if start is None:
                start = self.address(int(row["start"], 16), f"{label} {row['tu']}", row["size"])
            if start is None:
                self.fatal.append(f"{label} {row['tu']} has no place in {self.version.basename}")
                row["drop"] = True
                continue
            row["start"] = f"0x{start:08X}"
            if label == "c_rodata" and self.is_textual(row, int(old, 16)):
                self.resize_strings(row, int(old, 16), start, label)
            data = self.target.read(start, row["size"])
            digest = hashlib.sha256(data).hexdigest()
            original = self.usa.read(int(old, 16), row["size"])
            if not self.data.same_contents(original, data):
                self.notes["data"].append(f"{label} {row['tu']} at 0x{start:08X}: retail bytes differ from USA")
            row["retail_sha256"] = digest
        for row in [r for r in document["ranges"] if r.pop("drop", False)]:
            self.notes["data"].append(f"{label} {row['tu']}: no strings left, registration dropped")
            document["ranges"].remove(row)
        return json.dumps(document, indent=2) + "\n"

    def add_local_ranges(self, text: str, path: Path) -> str:
        """Ranges only this version has (C strings the USA build lacks).

        "replaces" drops the ported range of that unit and section first;
        "remove" only drops it (the unit has no such data here)."""
        if not path.is_file():
            return text
        document = json.loads(text)
        for row in json.loads(path.read_text(encoding="utf-8"))["ranges"]:
            row = dict(row)
            if row.get("remove"):
                key = (row["tu"], row.get("section", ".rodata"))
                document["ranges"] = [r for r in document["ranges"]
                                      if (r["tu"], r.get("section", ".rodata")) != key]
                continue
            if row.pop("replaces", False):
                key = (row["tu"], row.get("section", ".rodata"))
                document["ranges"] = [r for r in document["ranges"]
                                      if (r["tu"], r.get("section", ".rodata")) != key]
            row["retail_sha256"] = hashlib.sha256(self.target.read(int(row["start"], 16), row["size"])).hexdigest()
            document["ranges"].append(row)
        document["ranges"].sort(key=lambda r: (r.get("section", ".rodata"), int(r["start"], 16)))
        return json.dumps(document, indent=2) + "\n"

    def product_codes(self) -> tuple[bytes, bytes] | None:
        """The disc product code as the save code spells it, USA and target."""
        def code(version: revo_version.Version, elf: Elf) -> bytes | None:
            serial = version.basename.replace("_", "-").replace(".", "").encode()
            match = re.search(rb"B[A-Z]" + re.escape(serial), elf.data)
            return match[0] if match else None
        usa, target = code(self.usa_version, self.usa), code(self.version, self.target)
        return (usa, target) if usa and target and len(usa) == len(target) else None

    def text_substitutions(self) -> list[tuple[bytes, bytes]]:
        """Strings that differ by build: product code, source tree root."""
        if hasattr(self, "_substitutions"):
            return self._substitutions
        found = []
        product = self.product_codes()
        if product:
            found.append(product)
        root = re.compile(rb"(/home/[!-~]*?/cpa)/tempgrp/")
        usa, target = root.search(self.usa.data), root.search(self.target.data)
        if usa and target and usa[1] != target[1]:
            found.append((usa[1], target[1]))
        self._substitutions = found
        return found

    def is_textual(self, row: dict, usa_start: int) -> bool:
        """Strings, or a "jump table" registration that holds no code pointer."""
        if row.get("kind") == "strings":
            return True
        if "compiled_size" not in row and row.get("kind") is None and self.usa.section_of(usa_start) == ".lit4":
            return False
        data = self.usa.read(usa_start, row["size"] & -4) or b""
        return not any(self.usa.section_of(w) == ".text" for w in struct.unpack(f"<{len(data) // 4}I", data))

    def find_range(self, row: dict) -> int | None:
        """Where the range's own bytes are in the target, if only one place.

        Jump tables are searched with their entries translated to the target
        code, strings as they are. Search the same section only."""
        usa_start = int(row["start"], 16)
        section = self.usa.section_of(usa_start)
        if section is None:
            return None
        original = self.usa.read(usa_start, row.get("compiled_size", row["size"]))
        textual = self.is_textual(row, usa_start) and self.usa.section_of(usa_start) != ".lit4"
        if not textual:
            if len(original) % 4:
                original = original[:len(original) & -4]
            words = []
            for word in struct.unpack(f"<{len(original) // 4}I", original):
                if self.usa.section_of(word) == ".text":
                    new, _ = self.text.translate(word)
                    if new is None:
                        return None
                    word = new
                words.append(word)
            original = struct.pack(f"<{len(words)}I", *words)
        if len(original) < 8:
            return None
        lo, size = self.target.vram(section), self.target.size(section)
        haystack = self.target.read(lo, size)

        def unique(needle: bytes, shift: int = 0) -> int | None:
            hits = []
            at = haystack.find(needle)
            while at >= 0 and len(hits) < 2:
                if (lo + at - shift) % 4 == 0:
                    hits.append(lo + at - shift)
                at = haystack.find(needle, at + 1)
            return hits[0] if len(hits) == 1 else None

        found = unique(original)
        if found is not None:
            return found
        replaced = original
        for old, new in self.text_substitutions():
            replaced = replaced.replace(old, new)
        if replaced != original:
            found = unique(replaced)
            if found is not None:
                return found
        if textual:
            # the longest string that is still there pins the range; a
            # string whose text changed length moves the ones after it, so
            # only trust the offset of strings before any changed one
            strings = [(m.start(), m.group()) for m in re.finditer(rb"[^\0]{8,}\0", original)]
            for offset, text in sorted(strings, key=lambda x: -len(x[1])):
                found = unique(text, offset)
                if found is not None:
                    return found
            for offset, text in strings:
                changed = text
                for old, new in self.text_substitutions():
                    changed = changed.replace(old, new)
                if changed != text:
                    found = unique(changed, offset)
                    if found is not None:
                        return found
                    break
            return None
        # strings then a jump table: the first strings pin the start, as
        # long as nothing before them changed
        raw = self.usa.read(usa_start, row.get("compiled_size", row["size"]))
        for offset, text in [(m.start(), m.group()) for m in re.finditer(rb"[^\0]{8,}\0", raw)][:3]:
            if any(old in text for old, _ in self.text_substitutions()):
                break
            found = unique(text, offset)
            if found is not None:
                return found
        # jump table followed by strings: its translated entries alone
        words = struct.unpack(f"<{len(original) // 4}I", original)
        usa_words = struct.unpack(f"<{len(words)}I", self.usa.read(usa_start, 4 * len(words)))
        runs, k = [], 0
        while k < len(usa_words):
            if self.usa.section_of(usa_words[k]) == ".text":
                j = k
                while j < len(usa_words) and self.usa.section_of(usa_words[j]) == ".text":
                    j += 1
                runs.append((k, j))
                k = j
            else:
                k += 1
        for k, j in sorted(runs, key=lambda r: r[0] - r[1]):
            if j - k >= 3 and j - k < len(words):
                found = unique(struct.pack(f"<{j - k}I", *words[k:j]), 4 * k)
                if found is not None:
                    return found
        # jump table: the aligned spot where most entries agree
        hay = struct.unpack(f"<{len(haystack) // 4}I", haystack[:len(haystack) & -4])
        best, best_score, second = None, 0, 0
        first = {w for w in words}
        for k in range(len(hay) - len(words) + 1):
            if hay[k] not in first:
                continue
            score = sum(1 for x, y in zip(words, hay[k:k + len(words)]) if x == y)
            if score > best_score:
                best, best_score, second = k, score, best_score
            elif score > second:
                second = score
        if best is not None and best_score >= 0.75 * len(words) and second < 0.5 * len(words):
            return lo + 4 * best
        return None

    def resize_strings(self, row: dict, usa_start: int, start: int, label: str) -> None:
        """Walk the USA strings of a range through the target; some are gone."""
        original = self.usa.read(usa_start, row["size"])
        strings = [(m.start(), m.group()) for m in re.finditer(rb"[^\0]+\0", original)]
        following = None
        for align in (4, 8, 16):
            end = (usa_start + row["size"] + align - 1) & -align
            text = self.usa.read(end, 64) or b""
            if text[:1].isalnum() or text[:1] in b"%@-_ \n":
                following, note = self.data.translate(end)
                if not note:
                    break
        if not strings:
            return
        if following is not None and following < start:
            following = None
        bound = following - start if following is not None else row["size"] + 0x100
        window = self.target.read(start, bound) or b""
        cursor, kept, notes = 0, [], []
        for k, (offset, text) in enumerate(strings):
            found = window.find(text, cursor)
            if found >= 0 and found - cursor < 16:
                cursor = found + len(text)
                kept.append(text)
                continue
            later = [t for _, t in strings[k + 1:] if 0 <= window.find(t, cursor) < cursor + 16]
            while cursor < len(window) and window[cursor] == 0:
                cursor += 1
            end_of_text = window.find(b"\0", cursor)
            if later or end_of_text < 0:
                notes.append(f"string not in the target: {text[:-1].decode('latin1')[:40]!r}")
                continue
            notes.append(f"string at +0x{offset:X} changed to {window[cursor:end_of_text].decode('latin1')[:40]!r}")
            cursor = end_of_text + 1
            kept.append(text)
        for note in notes:
            self.notes["data"].append(f"{label} {row['tu']}: {note}")
        if not kept:
            row["drop"] = True
            return
        if not notes:
            return  # same strings: keep the USA sizes
        # The strings end at the last NUL before what follows; the rest is
        # alignment the layout fills from the retail image.
        compiled = len(window.rstrip(b"\0")) + 1 if following is not None else cursor
        if "compiled_size" in row:
            row["compiled_size"] = compiled
        row["size"] = (compiled + 3) & -4
        if following is not None:
            row["size"] = min(following - start, row["size"])

    def run(self) -> None:
        source = ROOT / self.usa_version.config_dir
        dest = ROOT / self.version.config_dir
        dest.mkdir(parents=True, exist_ok=True)
        settings_path = dest / "revo.port.json"
        self.settings = json.loads(settings_path.read_text(encoding="utf-8")) if settings_path.is_file() else {}
        self.asm_units = self.find_asm_units()
        symbol = re.compile(r"(?P<head>^\s*(?P<name>[\w.$]+)\s*=\s*)(?P<addr>0x[0-9A-Fa-f]+)", re.M)
        provide = re.compile(r"(?P<head>PROVIDE\(\s*(?P<name>[\w.$]+)\s*=\s*)(?P<addr>0x[0-9A-Fa-f]+)")
        read = lambda name: (source / f"revo.{name}").read_text(encoding="utf-8")
        outputs = {
            "yaml": self.port_yaml(read("yaml")),
            "symbol_addrs.txt": self.add_local_symbols(self.shadow_auto_names(
                self.port_symbol_lines(read("symbol_addrs.txt"), symbol, "symbol"),
                [read("undefined_syms.txt"), read("relocation_aliases.json")])),
            "undefined_syms.txt": self.port_auto_aliases(
                self.port_symbol_lines(self.port_symbol_lines(read("undefined_syms.txt"), provide, "undefined"),
                                       symbol, "undefined"),
                read("symbol_addrs.txt")),
            "reloc_addrs.txt": self.port_reloc_addrs(read("reloc_addrs.txt")),
            "relocation_aliases.json": self.port_aliases(read("relocation_aliases.json")),
            "c_rodata.json": self.add_local_ranges(self.port_ranges(read("c_rodata.json"), "c_rodata"),
                                                   dest / "revo.c_rodata.local.json"),
            "c_literals.json": self.port_ranges(read("c_literals.json"), "c_literals"),
            "checksum.sha1": f"{hashlib.sha1(self.target.data).hexdigest()}  {self.version.iso}\n",
        }
        for name, content in outputs.items():
            (dest / f"revo.{name}").write_text(content, encoding="utf-8", newline="\n")
        self.write_report(dest / "revo.port_report.txt")
        if self.fatal:
            print("\n".join(["", "must be fixed by hand (see the report):", *self.fatal]))
            raise SystemExit(1)

    def write_report(self, path: Path) -> None:
        t = self.text
        lines = [
            f"USA -> {self.version.region} ({self.version.basename}) port report",
            f"functions: {len(t.functions)}, same code: {len(t.matched)} "
            f"({len(t.identical)} byte-identical), changed: {len(t.changed)}",
            f"gp: 0x{self.data.gp[0]:X} -> 0x{self.data.gp[1]:X}",
            f"data addresses seen in code: {len(self.data.exact)}",
            "",
            "## Changed functions (USA address, size, name, target address)",
        ]
        for address, name, size in t.changed:
            placed = t.placed.get(address)
            where = f"0x{placed:08X}" if placed is not None else "unknown"
            if address in t.absent:
                where = "absent"
            new_size = t.target_sizes.get(address)
            lines.append(f"0x{address:08X} {size:6} {name} -> {where} {new_size if new_size else '?':>6}")
        for key, title in (("unplaced", "Not placed (USA address kept)"),
                           ("uncertain", "Placed, but not proven"),
                           ("data", "Registered C data that differs")):
            pass
        lines += ["", f"## Must be fixed by hand: {len(self.fatal)}", *self.fatal]
        lines += ["", f"## C units built from the retail assembly: {len(self.asm_units)}", *sorted(self.asm_units)]
        for key, title in (("unplaced", "Not placed (USA address kept)"),
                           ("uncertain", "Placed, but not proven"),
                           ("data", "Registered C data that differs")):
            lines += ["", f"## {title}: {len(self.notes[key])}", *sorted(set(self.notes[key]))]
        path.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
        print("\n".join(lines[:4]))
        print(f"changed functions: {len(t.changed)}, unplaced: {len(set(self.notes['unplaced']))}, "
              f"uncertain: {len(set(self.notes['uncertain']))}, C data differing: {len(self.notes['data'])}")
        print(f"report: {path.relative_to(ROOT)}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("version", choices=[v for v in revo_version.VERSIONS if v != "usa"])
    parser.add_argument("--usa-elf", type=Path, default=ROOT / "build" / "SLUS_201.38.elf",
                        help="linked USA ELF from a matching build (for function sizes)")
    args = parser.parse_args()
    if not args.usa_elf.is_file():
        raise SystemExit(f"{args.usa_elf}: build the USA version first (python3 configure.py --version usa && ninja)")
    Porter(revo_version.VERSIONS[args.version], args.usa_elf).run()


if __name__ == "__main__":
    main()
