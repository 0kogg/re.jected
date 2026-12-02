#!/usr/bin/env python3
"""Hardware safety gate for RE:jected.

Verifies Section 8 mandatory rules across src/backends/avermedia/:
  1. Bootstrap tables must NEVER contain AT88SC CryptoMemory commands
     (opcodes 0x05, 0x06, 0x07, 0x08, 0x09).
  2. Bootstrap tables must NEVER contain SPI flash write/erase commands
     (opcodes 0x0D, 0x0F, 0x10).
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

FORBIDDEN_OPCODES = {
    "05": "AT88SendCmd",
    "06": "AT88RevData",
    "07": "AT88SendData",
    "08": "AT88PowerOn",
    "09": "AT88WaitClock",
    "0D": "SPIWrite",
    "0F": "SPIErase",
    "10": "SPIEraseChip",
}


def audit_bootstrap_tokens(tokens: list[str]) -> list[tuple[int, str, str]]:
    violations: list[tuple[int, str, str]] = []
    for idx, tok in enumerate(tokens):
        if tok.startswith(">") and len(tok) >= 3:
            opcode = tok[1:3].upper()
            if opcode in FORBIDDEN_OPCODES:
                violations.append((idx, tok, FORBIDDEN_OPCODES[opcode]))
    return violations


def main() -> int:
    repo = Path(__file__).resolve().parent.parent
    avermedia_dir = repo / "src" / "backends" / "avermedia"
    if not avermedia_dir.exists():
        print(f"SKIP: {avermedia_dir} does not exist yet")
        return 0

    bootstrap_files = sorted(avermedia_dir.glob("*Bootstrap*.cpp")) + sorted(
        avermedia_dir.glob("*bootstrap*.cpp")
    )
    if not bootstrap_files:
        print("OK: no bootstrap command tables present yet")
        return 0

    failed = False
    for path in dict.fromkeys(bootstrap_files):
        text = path.read_text(encoding="utf-8", errors="replace")
        # Look for string-encoded >HEX command sequences
        tokens = re.findall(r">[0-9A-Fa-f]{2,}\b", text)
        if not tokens:
            continue
        violations = audit_bootstrap_tokens(tokens)
        if violations:
            failed = True
            print(f"FAIL: {path} contains {len(violations)} forbidden opcode(s):")
            for idx, tok, desc in violations[:10]:
                print(f"  token[{idx}] {tok} ({desc})")
        else:
            print(f"OK: {path.relative_to(repo)} ({len(tokens)} write tokens audited, 0 forbidden opcodes)")

    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
