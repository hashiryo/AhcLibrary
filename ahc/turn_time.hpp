#pragma once

// ターンごとの時間配分。
// 毎ターン、残り時間を「そのターンの重み ÷ この先のターンの重みの合計」で配る。
// 毎ターン残り時間から計算し直すので、早く終えたターンや打ち切ったターンの余りは、後のターンに回る。
// 出典: AHC061 の GPT-6.3 Astra の share と nexttime。
// AHC015 の強い AI の提出 (wata_admin、重みは 109 - t) と、ALE-Bench の gpt-6.2-astra-max (重みの表) も同じ形。
//
// 使い方 (100 ターンのうち、最後の 6 ターンは別に厳密に計算するので、そこには時間を配らない場合):
//   std::vector<double> w(100, 0.0);
//   for(int t = 0; t < 94; ++t) w[t] = 109.0 - t;
//   ahc::TurnTime share(w, 1800.0 - 100.0);  // 配る時間の合計 (ミリ秒)。終盤のぶんを先に引いておく
//   ahc::Timer timer;                        // プログラムの開始から測る
//   ...
//   ahc::Budget budget(share.ms(t, timer.ms()));  // ターン t は、この時間で打ち切る

#include <utility>
#include <vector>

namespace ahc {

struct TurnTime {
 std::vector<double> w;     // ターンごとの重み (0 なら時間を配らない)
 std::vector<double> rest;  // rest[t] = w[t] + w[t + 1] + ... + w[末尾]
 double total_ms;           // 全部のターンに配る時間の合計

 TurnTime(std::vector<double> weights, double total_ms_) : w(std::move(weights)), rest(w.size() + 1, 0.0), total_ms(total_ms_) {
  for(int t = (int)w.size() - 1; t >= 0; --t) rest[t] = rest[t + 1] + w[t];
 }
 // ターン t に使ってよい時間 (ミリ秒)。elapsed_ms は、開始から今までに使った時間
 double ms(int t, double elapsed_ms) const {
  if(t < 0 || t >= (int)w.size() || rest[t] <= 0) return 0.0;
  double remain = total_ms - elapsed_ms;
  return remain > 0 ? remain * w[t] / rest[t] : 0.0;
 }
};

}  // namespace ahc
