#pragma once

// 学習した重みを、提出コードに文字列で埋め込んで戻す。
// 文字列は tools/pack_weights.py が、構造体のメモリの中身 (リトルエンディアンの float の並び) から作る。
// 出典: AHC061 の GPT-6.3 Astra の loadWeights。
//
// 学習した float の最上位のバイト (符号と指数の上位) は、少ない種類に偏る。
// そこで、よく出る最上位のバイト 15 個を表にして先頭に置き、float ごとに 4 ビットの印で表の番号を指す。
// 印が 15 の float だけ、最上位のバイトをそのまま置く。
// 下位の 3 バイトはそのまま置く。
// float 2 個 (8 バイト) ごとに、2 個分の印を 1 バイトにまとめて、その 2 個の前に置く。
// このバイト列を 4 バイトずつ、85 種類の文字の 5 文字にする。
// 85 種類の文字は、C++ の文字列にそのまま書けるもの (" と \ と ? などを除いたもの) にしてある。
// 最上位のバイトがみな表にあれば、文字数は元のバイト数のおよそ 1.09 倍になる。
//
// 使い方 (pack_weights.py が kNet と kNet_bytes を書き出す):
//   static_assert(sizeof(net) == kNet_bytes);
//   if(!ahc::load_weights(net, kNet)) { /* 文字列と構造体が合っていない */ }

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace ahc {

// data を戻して、object から size バイトに書く (size は 8 の倍数)。
// data をちょうど使い切ったときだけ true を返す。
// false のときは、文字列と構造体の大きさが合っていない (重みを書き出したあとで層の大きさを変えたなど)。
// そのとき object の中身は途中まで書き換わっている。
inline bool load_weights(void* object, std::size_t size, const char* data) {
 constexpr char alphabet[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz!#$%&()*+-;<=>:@^_`{|}~";
 static_assert(sizeof(alphabet) == 86);
 unsigned char digit[256];
 for(auto& d : digit) d = 255;
 for(unsigned i = 0; i < 85; i++) digit[(unsigned char)alphabet[i]] = (unsigned char)i;
 unsigned char* dst = static_cast<unsigned char*>(object);
 uint32_t word = 0;
 unsigned avail = 0;
 bool ok = size % 8 == 0;
 auto next = [&]() -> unsigned char {
  if(!avail) {
   uint64_t w = 0;
   for(int k = 0; k < 5; k++) {
    unsigned char d = digit[(unsigned char)*data];
    // 文字列が途中で終わったか、85 種類に無い文字がある
    if(d == 255) {
     ok = false;
     return 0;
    }
    ++data;
    w = w * 85 + d;
   }
   if(w >> 32) ok = false;
   word = uint32_t(w);
   avail = 32;
  }
  avail -= 8;
  return (unsigned char)(word >> avail);
 };
 unsigned char common[15];
 for(auto& b : common) b = next();
 for(std::size_t i = 0; ok && i < size; i += 8) {
  unsigned code = next();
  for(std::size_t p = i; p < i + 8; p += 4) {
   dst[p] = next();
   dst[p + 1] = next();
   dst[p + 2] = next();
   unsigned tag = code & 15;
   code >>= 4;
   dst[p + 3] = tag == 15 ? next() : common[tag];
  }
 }
 return ok && *data == '\0';
}

// 構造体 1 つに戻す。
// Model は float などを並べた構造体で、大きさは 8 バイトの倍数にする。
template <class Model>
inline bool load_weights(Model& model, const char* data) {
 static_assert(!std::is_pointer_v<Model>, "load_weights には構造体そのものを渡す (ポインタではない)");
 static_assert(std::is_trivially_copyable_v<Model>);
 static_assert(sizeof(Model) % 8 == 0, "重みの構造体の大きさは 8 バイトの倍数にする");
 return load_weights(static_cast<void*>(&model), sizeof(Model), data);
}

}  // namespace ahc
