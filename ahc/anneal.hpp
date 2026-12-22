#pragma once

// 焼きなましの骨組み: 時計を見て温度を下げる Anneal と、最良の解を控える Best。
// 近傍の作り方、差の計算、元に戻す方法は解の側に書く。
//
//   Best best{value, state};
//   for(Anneal sa(1800, 100, 1); sa.step();) {        // 1800 ミリ秒で温度を 100 から 1 へ
//    int i = rng(n);
//    ...                                              // 近傍を作り、良くなる量 gain を求める
//    if(sa.accept(gain)) best.offer(value += gain, state = ...);
//    else ...                                         // 元に戻す
//   }

#include <cmath>

#include "ahc/core.hpp"

namespace ahc {

// 制限時間の間、温度を from から to へ等比で下げる。AHC_STEPS を付けると、時間の代わりに回数で進める (core.hpp の Budget と同じ)。
struct Anneal : Budget {
 double from, to, temp;
 Anneal(double ms, double from_, double to_) : Budget(ms, 31), from(from_), to(to_), temp(from_) {}
 bool step() {
  bool look = (steps & check_mask) == 0;
  if(!Budget::step()) return false;
  if(look) temp = from * std::pow(to / from, progress());
  return true;
 }
 // gain だけ良くなる (負なら悪くなる) 手を受けるか
 bool accept(double gain) { return gain >= 0 || rng.randf() < std::exp(gain / temp); }
};

// 値が一番大きかったときの状態を控える。小さいほど良い問題では、符号を逆にした値を渡す。
template <class S>
struct Best {
 double value;
 S state;
 bool offer(double v, const S& s) {
  if(v <= value) return false;
  value = v;
  state = s;
  return true;
 }
};

}  // namespace ahc
