#pragma once

// 候補手を共通の乱数で比べる逐次半減 (successive halving) で、打ち切りと次の段に残す数を決める部品。
// 出典: AHC061 の GPT-6.3 Astra の Race。
//
// 同じ乱数の列 (相手の手や偶然の結果) のもとで、残っている全候補を 1 回ずつ評価することを、1 回の試行と呼ぶ。
// 候補ごとの値のばらつきが大きくても、共通の乱数なら候補どうしの差のばらつきは小さいことが多い。
// PairedStats は、試行ごとの値から、2 つの候補の差の分散 (対応のある比較の分散) を出す。
// Verdict は、今の 1 位とほかの候補それぞれとの差がどのくらい確かかをまとめ、次のことを決める。
// - 1 位との差がどの候補もはっきりしていれば、打ち切る (more が 0)。残りの時間は後のターンに回せる。
// - そうでなければ、次の段に回す予算の倍率 (more) と、残す候補の数 (survive)。
//
// 逐次半減をせず、1 位との差が標準誤差の決まった倍数 (4 倍など) を超えた候補を外すだけの単純な比べ方も、PairedStats だけで書ける。
// 1 位 j と候補 i の差の平均 gap = (sum[j] - sum[i]) / count、差の分散 var = variance(i, j, count) から z = gap / sqrt(var / count) を出す。
//
// 使い方 (候補 a[0, n) を、値の合計 score の大きい順に並べながら逐次半減する):
//   ahc::race::PairedStats<28> stats;
//   stats.reset();
//   int t = 0;  // 試行の回数
//   while(n > 1) {
//     for(この段の試行) {
//       共通の乱数で a[r] を評価して v[r] に入れ、a[r].score += v[r];
//       stats.add(n, index, v, scale);  // index[r] は a[r] の最初の並びでの番号
//       ++t;
//     }
//     a を score の大きい順に並べる;
//     ahc::race::Verdict g;
//     for(int r = 1; r < n; r++) g.add((a[0].score - a[r].score) / scale, stats.variance(番号(a[0]), 番号(a[r]), t), t, v0, tune);
//     if(g.more(tune, v0) == 0) break;
//     次の段の予算に g.more(tune, v0) を掛ける;
//     n = g.survive(n, tune);  // 残すのは a[0, n)。Astra は、2 位以下を -gap + c * sqrt((t + 39) * var) の大きい順に並べ替えてから残した
//   }
//
// scale は値の大きさをそろえる数で、差の分散がおよそ 1 の桁になるように選ぶ (v0 と Tune の値はこの単位で決める)。

#include <algorithm>
#include <cmath>
#include <cstring>

namespace ahc::race {

// 打ち切りと残す数の決め方の定数。既定値は、Astra が AHC061 の多人数戦で使った値
struct Tune {
 float gate = 1.94f;  // 1 位との差の z がどの候補もこれを超えたら打ち切る
 float focus = .42f;  // 次の段の予算の倍率を、不確かさにどれだけ合わせるか (0 なら倍率は 1)
 float keep = 1.57f;  // 1 位との差の z がこれ未満の候補を残す (0 なら半分を残す)
 float head = 54.f;   // z の分母で試行の回数に足す数 (回数が少ないうちに打ち切りすぎないようにする)
};

// 候補を最大 C 個まで持ち、試行ごとの値の和と積の和を貯める
template <int C>
struct PairedStats {
 float sum[C];       // 最初の並びでの番号ごとの値の和
 float cross[C][C];  // 番号の組ごとの値の積の和

 void reset() {
  std::memset(sum, 0, sizeof sum);
  std::memset(cross, 0, sizeof cross);
 }
 // 1 回の試行の値を足す。
 // v[r] は今 r 番目に並んでいる候補の値で、index[r] はその候補の最初の並びでの番号。
 // 値は v[0] を引いてから scale で割って貯める (差は変わらず、浮動小数の桁落ちを減らす)。
 // v は書き換わる
 void add(int n, const int* index, float* v, float scale) {
  float inv = 1.f / scale, origin = v[0];
  for(int r = 0; r < n; r++) {
   v[r] = (v[r] - origin) * inv;
   sum[index[r]] += v[r];
  }
  for(int r = 0; r < n; r++) {
   float* row = cross[index[r]];
   for(int s = 0; s < n; s++) row[index[s]] += v[r] * v[s];
  }
 }
 // 番号 i と j の候補の差 (i - j) の、1 回の試行あたりの分散 (count は両方がそろった試行の回数)。
 // floor より小さくはしない
 float variance(int i, int j, int count, float floor = .01f) const {
  float z = sum[i] - sum[j];
  float square = cross[i][i] + cross[j][j] - 2 * cross[i][j];
  return std::max(floor, (square - z * z / count) / std::max(1, count - 1));
 }
};

// 今の 1 位と、ほかの候補それぞれとの差の確かさをまとめる
struct Verdict {
 float z = 1.e5f;     // 1 位との差の z の最小
 float stress = 0;    // 候補ごとの、逆転の見込みで重みを付けた不確かさの最大
 float variance = 0;  // 同じく二乗の和
 int viable = 1;      // 1 位との差がはっきりしない候補の数 (1 位を含む)

 // 1 位との差を 1 つ足す。
 // gap は 1 位との値の合計の差 (scale で割ったもの)、var は差の 1 回の試行あたりの分散、t は試行の回数。
 // v0 は分散の事前の見込みで、試行が少ないうちは分散を v0 に寄せる (v0 を 3 回分の観測として混ぜる)
 void add(float gap, float var, int t, float v0, const Tune& c) {
  float sd = std::sqrt((std::max(0.f, var) * t + 3 * v0) / (t + 3));
  float signal = std::max(0.f, gap) / (sd * std::sqrt(t + c.head));
  z = std::min(z, signal);
  // 差がはっきりしない候補ほど大きくなる不確かさ
  float u = sd * std::exp(-.53f * std::min(30.f, signal * signal));
  variance += u * u;
  stress = std::max(stress, u);
  viable += signal < c.keep;
 }
 // 次の段に回す予算の倍率 (0.22 から 1.7)。0 なら打ち切ってよい (1 位がはっきりしている)
 float more(const Tune& c, float v0) const {
  if(z > c.gate) return 0;
  if(c.focus == 0) return 1;
  float rel = (stress + .28f * std::sqrt(variance)) / std::sqrt(v0);
  return std::clamp(std::pow(.98f * std::max(rel, .008f), c.focus), .22f, 1.7f);
 }
 // 次の段に残す候補の数 (n は今の候補の数)。
 // はっきりしない候補の数を、n の 3 分の 1 から 3 分の 2 の間に収める
 int survive(int n, const Tune& c) const {
  int k = (n + 1) / 2;
  if(c.keep == 0 || n <= 3) return k;
  return std::clamp(viable, std::max(2, (n + 2) / 3), std::min(n - 1, (2 * n + 1) / 3));
 }
};

}  // namespace ahc::race
