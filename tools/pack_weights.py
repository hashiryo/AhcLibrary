#!/usr/bin/env python3
"""学習した重みを、C++ の提出コードに埋め込む文字列にする。

C++ の側は ahc/weights.hpp の ahc::load_weights で戻す。
入力は、C++ の構造体のメモリの中身と同じ並びのバイト列 (リトルエンディアンの float32 など)。
numpy なら arr.astype("<f4").tofile("net.bin") で書き出せる。
層を複数並べた構造体は、層の順に w と bias を並べて 1 つのファイルにする。
alignas でできる隙間があるときは、その分の 0 も入れる。

使い方:
  python3 tools/pack_weights.py net.bin --name kNet > src/weights_net.hpp
  python3 tools/pack_weights.py net.bin --name kNet --check   # 戻して元と一致するかだけを確かめる

書き出す C++:
  inline constexpr std::size_t kNet_bytes = 43424;
  inline constexpr char kNet[] = "..." "...";

Python から使うときは pack(バイト列) と unpack(文字列, バイト数)。
形式の説明は ahc/weights.hpp の先頭にある。
依存は標準ライブラリだけ。
"""

from __future__ import annotations

import argparse
import sys
from collections import Counter
from pathlib import Path

ALPHABET = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz!#$%&()*+-;<=>:@^_`{|}~"
assert len(ALPHABET) == 85 and len(set(ALPHABET)) == 85
DIGIT = {c: i for i, c in enumerate(ALPHABET)}


def pack(data: bytes) -> str:
    """バイト列を文字列にする。長さは 8 の倍数。"""
    if len(data) % 8:
        raise ValueError(f"長さが 8 の倍数ではありません ({len(data)} バイト)。C++ の構造体の大きさに合わせてください")
    # よく出る最上位のバイトを 15 個選ぶ (数が同じなら先に出たほうが先)。
    # この並びだと、Astra の埋め込みの 12 個の文字列と同じものができる
    common = [b for b, _ in Counter(data[3::4]).most_common(15)]
    common += [0] * (15 - len(common))
    index: dict[int, int] = {}
    for i, b in enumerate(common):
        index.setdefault(b, i)
    stream = bytearray(common)
    for i in range(0, len(data), 8):
        tags = [index.get(data[p + 3], 15) for p in (i, i + 4)]
        stream.append(tags[0] | tags[1] << 4)
        for p, tag in zip((i, i + 4), tags):
            stream += data[p : p + 3]
            if tag == 15:
                stream.append(data[p + 3])
    stream += bytes(-len(stream) % 4)
    chars = []
    for i in range(0, len(stream), 4):
        w = int.from_bytes(stream[i : i + 4], "big")
        group = []
        for _ in range(5):
            w, d = divmod(w, 85)
            group.append(ALPHABET[d])
        chars.extend(reversed(group))
    return "".join(chars)


def unpack(text: str, size: int) -> bytes:
    """pack の逆。C++ の load_weights と同じ手順で戻す。文字列が余るか足りなければ ValueError。"""
    if len(text) % 5:
        raise ValueError("文字数が 5 の倍数ではありません")
    stream = bytearray()
    for i in range(0, len(text), 5):
        w = 0
        for c in text[i : i + 5]:
            if c not in DIGIT:
                raise ValueError(f"85 種類に無い文字があります: {c!r}")
            w = w * 85 + DIGIT[c]
        if w >> 32:
            raise ValueError("5 文字の値が 32 ビットを超えています")
        stream += w.to_bytes(4, "big")
    if size % 8:
        raise ValueError(f"大きさが 8 の倍数ではありません ({size} バイト)")
    pos = 15
    out = bytearray(size)
    try:
        common = stream[:15]
        for i in range(0, size, 8):
            code = stream[pos]
            pos += 1
            for p in (i, i + 4):
                if len(stream) < pos + 3:
                    raise IndexError
                out[p : p + 3] = stream[pos : pos + 3]
                pos += 3
                tag = code & 15
                code >>= 4
                if tag == 15:
                    out[p + 3] = stream[pos]
                    pos += 1
                else:
                    out[p + 3] = common[tag]
    except IndexError:
        raise ValueError(f"文字列が {size} バイト分に足りません") from None
    if len(stream) - pos >= 4:
        raise ValueError(f"文字列が {size} バイト分より長すぎます")
    return bytes(out)


def to_cpp(text: str, name: str, size: int, width: int) -> str:
    lines = [
        f"// tools/pack_weights.py で作った重み ({size} バイト)。ahc::load_weights で戻す",
        f"inline constexpr std::size_t {name}_bytes = {size};",
        f"inline constexpr char {name}[] =",
    ]
    for i in range(0, len(text), width):
        lines.append(f'    "{text[i : i + width]}"')
    if len(lines) == 3:
        lines.append('    ""')
    lines[-1] += ";"
    return "\n".join(lines) + "\n"


def main() -> int:
    ap = argparse.ArgumentParser(description="学習した重みのバイト列を、C++ に埋め込む文字列にする (ahc::load_weights で戻す)")
    ap.add_argument("input", type=Path, help="構造体のメモリの中身と同じ並びのバイト列のファイル")
    ap.add_argument("--name", default="kWeights", help="C++ の変数名 (既定 kWeights)。大きさは <名前>_bytes になる")
    ap.add_argument("--width", type=int, default=400, help="1 行の文字数 (既定 400)")
    ap.add_argument("--check", action="store_true", help="書き出さずに、戻して元と一致するかだけを確かめる")
    args = ap.parse_args()
    data = args.input.read_bytes()
    try:
        text = pack(data)
    except ValueError as e:
        print(f"pack_weights.py: {args.input}: {e}", file=sys.stderr)
        return 1
    if unpack(text, len(data)) != data:
        print("pack_weights.py: 戻した結果が元と一致しませんでした。この道具の不具合です", file=sys.stderr)
        return 1
    if args.check:
        print(f"{args.input}: {len(data)} バイト → {len(text)} 文字 ({len(text) / len(data):.3f} 倍)。戻すと一致", file=sys.stderr)
        return 0
    sys.stdout.write(to_cpp(text, args.name, len(data), args.width))
    return 0


if __name__ == "__main__":
    sys.exit(main())
