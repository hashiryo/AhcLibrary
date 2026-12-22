#pragma once

// AHC の解で共通に使う部品: Timer / Budget / Xorshift64 / 計測の出力 / dbg。
// LOCAL を定義して組んだときだけ、環境変数 AHC_STEPS と report と dbg が効く。提出物では効かない。

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <utility>

namespace ahc {

// ==================== Timer ====================
struct Timer {
 using clock = std::chrono::steady_clock;
 clock::time_point start_ = clock::now();
 void reset() { start_ = clock::now(); }
 double ms() const { return std::chrono::duration<double, std::milli>(clock::now() - start_).count(); }
};

// ==================== Budget ====================
// 打ち切りの基準。ふだんは時間で打ち切る。
// 手元で環境変数 AHC_STEPS=N を付けると、時間の代わりに N 回で打ち切る (LOCAL で組んだときだけ)。
// 回数で打ち切ると、並列に回しても結果がぶれず、同じ入力なら毎回同じ結果になる。
// 手法どうしの比べ合いは回数で回し、時間の配分は本番と同じ条件 (AHC_STEPS なし) で確かめる。
// 対話型でターンごとに Budget を作るときは、AHC_STEPS は 1 つの Budget あたりの回数になる。
// 時計は steps が 16 (check_mask + 1) の倍数のときにだけ見る。1 回の step() で複数の回数を数えるときは steps を自分で足す (steps += k - 1) が、
// 足す量が 16 の倍数だと次の確認を踏まなくなる (16 の倍数からずれ続ける)。重い処理をまとめて数えるときは、自分で timer.ms() を見る。
struct Budget {
 Timer timer;
 double limit_ms;
 long long max_steps;  // 0 なら時間で打ち切る
 long long steps = 0;
 double elapsed_ms = 0;
 unsigned check_mask;  // 時計を見る間隔 (2^k - 1)。時計を毎回見ると重いので間引く

 explicit Budget(double limit_ms_, unsigned check_mask_ = 15) : limit_ms(limit_ms_), max_steps(env_steps()), check_mask(check_mask_) {}

 static long long env_steps() {
#ifdef LOCAL
  if(const char* s = std::getenv("AHC_STEPS")) return std::atoll(s);
#endif
  return 0;
 }
 bool fixed() const { return max_steps > 0; }
 // 1 回分進める。まだ続けてよければ true (steps は true を返した回数)
 bool step() {
  if(fixed()) {
   if(steps >= max_steps) return false;
  } else {
   if((steps & check_mask) == 0) elapsed_ms = timer.ms();
   if(elapsed_ms >= limit_ms) return false;
  }
  ++steps;
  return true;
 }
 // 0 から 1 への進み具合 (焼きなましの温度などに使う)
 double progress() const {
  double p = fixed() ? double(steps) / double(max_steps) : elapsed_ms / limit_ms;
  return p < 1.0 ? p : 1.0;
 }
};

// ==================== Xorshift64 ====================
struct Xorshift64 {
 uint64_t s;
 explicit Xorshift64(uint64_t seed = 88172645463325252ULL) : s(seed ? seed : 1) {}
 uint64_t next() {
  s ^= s << 13;
  s ^= s >> 7;
  s ^= s << 17;
  return s;
 }
 // [0, n)
 uint32_t randu(uint32_t n) { return (uint32_t)((next() >> 32) * (uint64_t)n >> 32); }
 int operator()(int n) { return (int)randu((uint32_t)n); }
 // [lo, hi]
 int randint(int lo, int hi) { return lo + (int)randu((uint32_t)(hi - lo + 1)); }
 // [0, 1)
 double randf() { return (next() >> 11) * (1.0 / (1ULL << 53)); }
 template <class T>
 void shuffle(T& v) {
  for(int i = (int)v.size() - 1; i > 0; --i) std::swap(v[i], v[randu(i + 1)]);
 }
};

// どの解でも 1 つずつ要るもの。timer はプログラムの開始からの時間、rng は共通の乱数。
inline Timer timer;
inline Xorshift64 rng;

// ==================== 計測の出力 ====================
// report("iters", n) は stderr に "[DATA] iters = n" を出す (LOCAL で組んだときだけ)。
// scripts/compare.py と scripts/run.py が拾って、ケースごとの平均を出す。
template <class T>
inline void report(const char* name, const T& value) {
#ifdef LOCAL
 std::cerr << "[DATA] " << name << " = " << value << std::endl;
#else
 (void)name;
 (void)value;
#endif
}

}  // namespace ahc

// ==================== Debug ====================
// LOCAL で組んだときだけ stderr に出す。提出物では消える。
#ifdef LOCAL
#define dbg(x) (std::cerr << #x << " = " << (x) << std::endl)
#define dbgln(...) (std::cerr << __VA_ARGS__ << std::endl)
#else
#define dbg(x) ((void)0)
#define dbgln(...) ((void)0)
#endif
