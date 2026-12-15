#pragma once

// 128 ビットのビット集合の操作。マスが 128 個以下の盤面で、マスの集合を unsigned __int128 の 1 つで持つ。
// x86 で BMI2 が使えるとき (AtCoder のジャッジ) は nth を _pdep_u64 で求め、それ以外はループで同じ値を返す。
// 出典: AHC061 の GPT-6.3 Astra の BB (first、countb、pop、nth、random_bit)。

#include <bit>
#include <cstdint>
#if defined(__BMI2__)
#include <immintrin.h>
#endif

namespace ahc::b128 {

using u128 = unsigned __int128;

constexpr u128 bit(int i) { return u128(1) << i; }
// 下位の n ビットが立った集合 (0 <= n <= 128)
constexpr u128 mask(int n) { return n >= 128 ? ~u128(0) : bit(n) - 1; }
inline int count(u128 b) { return std::popcount(uint64_t(b)) + std::popcount(uint64_t(b >> 64)); }
// 立っている一番下のビットの番号。空なら 128
inline int lowest(u128 b) {
 uint64_t lo = uint64_t(b);
 return lo ? std::countr_zero(lo) : 64 + std::countr_zero(uint64_t(b >> 64));
}
// 一番下のビットの番号を返し、そのビットを消す (b は空でない)
inline int pop(u128& b) {
 int i = lowest(b);
 b &= b - 1;
 return i;
}
// 下から数えて n 番目 (0 始まり) に立っているビットの番号 (0 <= n < count(b))
inline int nth(u128 b, int n) {
 uint64_t lo = uint64_t(b);
 int k = std::popcount(lo);
 uint64_t w = n < k ? lo : uint64_t(b >> 64);
 int m = n < k ? n : n - k;
#if defined(__BMI2__)
 int r = std::countr_zero(_pdep_u64(uint64_t(1) << m, w));
#else
 for(int i = 0; i < m; i++) w &= w - 1;
 int r = std::countr_zero(w);
#endif
 return n < k ? r : 64 + r;
}
// 立っているビットから 1 つを、32 ビットの乱数 r で一様に選ぶ (b は空でない)
inline int random(u128 b, uint32_t r) { return nth(b, int((uint64_t(r) * uint64_t(count(b))) >> 32)); }
// 立っているビットの番号ごとに、下から順に f を呼ぶ
template <class F>
inline void each(u128 b, F f) {
 while(b) f(pop(b));
}

}  // namespace ahc::b128
