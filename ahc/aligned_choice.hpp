#pragma once

// 少しずつ違う集合から同じ乱数で 1 つを選ぶとき、選ぶ先がなるべく同じになる選び方。
// 共通の乱数で候補手を比べる先読み (common random numbers) で、合法手が 1 つ増えただけで以後の乱択が全部ずれる、という偶然の差を減らす。
// 出典: AHC061 の GPT-6.3 Astra の alignedChoice。
//
// 乱数 r の下位 19 ビットで、表から 3 段のランダムなマスクを選ぶ。
// 各段で、集合とマスクの共通部分が空でなければ集合をそれに絞る。
// 最後に、r の上位のビットで残りから一様に選ぶ。
// マスクは集合によらず r だけで決まるので、似た集合からは同じ要素が残りやすい。

#include <array>
#include <cstdint>

#include "ahc/b128.hpp"

namespace ahc {

struct AlignedChooser {
 struct Masks {
  b128::u128 m[3];
 };
 std::array<Masks, 1024> table;  // 48 KB。前半と後半から 1 つずつ選んで XOR する

 // 既定の seed で作ると、Astra の SeedPartitions と同じ表になる
 explicit AlignedChooser(uint64_t seed = 823470210849123ULL) {
  uint64_t s = seed;
  auto next = [&s]() {
   s ^= s << 13;
   s ^= s >> 7;
   s ^= s << 17;
   return uint32_t(s >> 16);
  };
  for(auto& t : table)
   for(auto& m : t.m) {
    m = 0;
    for(int k = 0; k < 4; k++) m = (m << 32) | next();
   }
 }

 // b から 1 つを選ぶ (b は空でない)。r は 32 ビットの乱数
 int choose(b128::u128 b, uint32_t r) const {
  const Masks& s = table[r & 511];
  const Masks& t = table[512 + ((r >> 10) & 511)];
  for(int k = 0; k < 3; k++) {
   b128::u128 hit = b & (s.m[k] ^ t.m[k]);
   b = hit ? hit : b;
  }
  // 下位 19 ビットはマスクに使ったので、上位のビットで選ぶ (18 ビット目を立てて区間の真ん中に寄せる)
  return b128::random(b, (r & ~524287U) | 262144U);
 }
};

}  // namespace ahc
