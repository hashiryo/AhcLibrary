#!/usr/bin/env python3
"""tools/pack_weights.py のテスト。test/run.sh が python3 で動かす。

見本の入力 (golden_input) と、それを pack した文字列 (GOLDEN) は、test/weights_test.cpp にも同じものがある。
C++ の側はその文字列を load_weights で戻して、同じ入力と一致するかを見る。
pack の出力を変えたときは、両方の GOLDEN を書き直す。
"""

from __future__ import annotations

import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
from pack_weights import pack, to_cpp, unpack  # noqa: E402

GOLDEN = (
    "y}Ug<(&SNlP@cP#W7EWNV@)4=%i4r~R<P=aOp-kqGRG-|T5Wsmru-:(7B9{P9S`j~fc#EmDG#649R{3m${%n*=#l_N76S`{8|E4TV92ZEB`nPmJ)uXfpKC!P(^<T5kMOe<n}s!xO)w!HVIv`A|6^N6au@&mQ~$&CtS9~EU`Fw5kB0e$015CzSIqIvqW=-SdahxB$nj$ZP`%G}BoCQK;jU*u<p1+0`VyGY<5nY#$M}c}CjZlboz^t9abf=y!>JCcKE7^mazy*+Cr!W~`8d!3G|5vBP7&3hN(<co5d0F6)x#GlFMfU!6Qmk*|5v@<AJ-mM>:JwMO(qOB"
)

failures = 0


def check(cond: bool, what: str) -> None:
    global failures
    if not cond:
        print(f"pack_weights_test: CHECK failed: {what}", file=sys.stderr)
        failures += 1


def golden_input() -> bytes:
    """64 個の 32 ビットの値。最上位のバイトは半分がよく出る 4 種類、残りはばらばら (表に入らない値も出る)。"""
    x = 2463534242

    def nxt() -> int:
        nonlocal x
        x ^= (x << 13) & 0xFFFFFFFF
        x ^= x >> 17
        x ^= (x << 5) & 0xFFFFFFFF
        return x

    out = bytearray()
    for _ in range(64):
        r = nxt()
        sel = (r >> 24) & 7
        high = [0x3C, 0x3D, 0xBC, 0xBD][sel] if sel < 4 else nxt() >> 24
        out += ((high << 24) | (r & 0xFFFFFF)).to_bytes(4, "little")
    return bytes(out)


def raises(f) -> bool:
    try:
        f()
    except ValueError:
        return True
    return False


def main() -> int:
    data = golden_input()
    check(len(set(data[3::4])) > 15, "見本の入力に、表に入らない最上位のバイトがある")
    check(pack(data) == GOLDEN, "見本の入力を pack すると GOLDEN になる")
    check(unpack(GOLDEN, len(data)) == data, "GOLDEN を unpack すると見本の入力に戻る")

    # ばらばらのバイト列、学習した重みに近い float の並び、最上位のバイトが少ない種類のものを、行って戻す
    rng = random.Random(1)
    for t in range(300):
        n = 8 * rng.randint(0, 40)
        kind = t % 3
        if kind == 0:
            data = bytes(rng.getrandbits(8) for _ in range(n))
        elif kind == 1:
            data = struct.pack(f"<{n // 4}f", *(rng.gauss(0, 0.1) for _ in range(n // 4)))
        else:
            data = bytes(rng.choice((0x3D, 0xBD)) if i % 4 == 3 else rng.getrandbits(8) for i in range(n))
        text = pack(data)
        check(len(text) % 5 == 0, "文字数は 5 の倍数")
        check(unpack(text, n) == data, f"行って戻すと一致する (kind {kind}, {n} バイト)")

    # 学習した重みに近い float の並びは、元のバイト数の 1.1 倍未満の文字数になる (表の 15 バイトを除けば 7/8 × 5/4 倍)
    data = struct.pack("<4096f", *(rng.gauss(0, 0.1) for _ in range(4096)))
    ratio = len(pack(data)) / len(data)
    check(ratio < 1.1, f"重みに近い float の並びの文字数は元の 1.1 倍未満 ({ratio:.4f} 倍)")

    # 大きさが合わないときは ValueError
    check(raises(lambda: pack(b"\0" * 12)), "8 の倍数でない長さは pack できない")
    check(raises(lambda: unpack(GOLDEN[:-5], 256)), "文字列が足りないと ValueError")
    check(raises(lambda: unpack(GOLDEN + "00000", 256)), "文字列が余ると ValueError")
    check(raises(lambda: unpack(GOLDEN, 264)), "構造体が大きすぎると ValueError")
    check(raises(lambda: unpack(GOLDEN, 248)), "構造体が小さすぎると ValueError")
    check(raises(lambda: unpack(GOLDEN[:-1] + '"', 256)), "85 種類に無い文字は ValueError")

    cpp = to_cpp(GOLDEN, "kNet", 256, 100)
    check("inline constexpr std::size_t kNet_bytes = 256;" in cpp, "C++ に大きさの定数が出る")
    check(cpp.rstrip().endswith('";') and cpp.count('"') == 2 * 4, "C++ の文字列は 100 文字ずつ 4 行")

    if failures:
        print(f"pack_weights_test: {failures} failure(s)", file=sys.stderr)
        return 1
    print("pack_weights_test: ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
