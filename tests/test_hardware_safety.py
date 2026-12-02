#!/usr/bin/env python3
"""Self-test for tools/check_hardware_safety.py."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import check_hardware_safety as gate


def main() -> None:
    safe = [">0E0207FE0200", ">0174010600", ">0318010390"]
    assert gate.audit_bootstrap_tokens(safe) == []

    for bad_op in ("05", "06", "07", "08", "09", "0D", "0F", "10"):
        res = gate.audit_bootstrap_tokens([f">{bad_op}0001"])
        assert len(res) == 1, f"expected violation for {bad_op}"

    print("test_hardware_safety: PASS")


if __name__ == "__main__":
    main()
