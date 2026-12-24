#pragma once

// 状態を配列に詰めて持つビームサーチ。状態が小さく (数百バイトまで)、1 手の適用が軽く、幅を数万にしたい問題向け。
// 手によって進む段が違う、点を小数で比べる、残した状態の点を付け直す、といった使い方には ahc/beam.hpp を使う。
// 候補は「親の番号と手」と整数の点だけを持ち、点ごとの個数を数えて上位を選んでから、選んだ分だけ状態を写して手を適用する。
// たどってきた手は段ごとに (親の番号, 手) の 4 バイトで残すので、状態の確保や参照の数え上げがない。
//
//   ahc::FlatBeam<State> beam;                          // 同じ盤面を除く表は 2^20 個 (引数で個数を指定できる。2 のべき乗に切り上げる)
//   std::vector<int> moves;
//   bool solved = beam.run(root, root_point, {.max_width = 30000, .max_depth = 1000}, moves,
//    [&](const State& s, auto&& push) {                  // s の子を挙げる
//     for(int m = 0; m < 4; m++) push(key, m, [&] { return point; });   // 点は、key が初めてのときだけ計算する
//    },
//    [&](State& s, int move, int point) { ... },         // 写した状態に手を適用する
//    [&](const State& s, int point) { return ...; });    // 目的の状態か
//
// 点は 0 以上 65536 未満の整数で、小さいほど良い (65535 より大きい値は 65535 とみなす)。手は 0 以上 256 未満。幅は 2^24 未満。
// key は盤面のハッシュで、上位ビットで表を引く。一度出た key の子は、後から来たほうが良くても捨てる。表は上書きするので、古いものは忘れる。
// 目的の状態に着いたら、その段の目的の状態のうち点が一番小さいものまでの手順を moves に入れて true を返す。
// 着かずに終わったら、途中で点が一番小さかった状態までの手順を入れて false を返す。

#include <algorithm>
#include <bit>
#include <climits>
#include <cmath>
#include <cstdint>
#include <vector>

#include "ahc/core.hpp"

namespace ahc {

template <class State>
struct FlatBeam {
 static constexpr int POINTS = 1 << 16;
 struct Plan {
  int max_width, max_depth;
  int expected = 0;            // 解までの手数の見込み。0 なら幅は max_width のまま。そうでなければ、残り時間を残りの段数で割って毎段決め直す
  double deadline = INFINITY;  // ahc::timer.ms() の時刻。過ぎたら打ち切る
  int first_width = 1000, min_width = 500;  // expected を渡すときの、初めの幅と一番狭い幅
  int max_stall = INT_MAX;     // 点の最小値がこの段数のあいだ下がらなければ打ち切る
 };
 std::vector<uint64_t> seen;
 int shift;
 std::vector<State> cur, next;
 int width = 0;  // 最後の段の幅

 explicit FlatBeam(size_t table_size = 1 << 20) : seen(std::bit_ceil(std::max<size_t>(table_size, 2))), shift(std::countl_zero(seen.size()) + 1) {}

 template <class Expand, class Apply, class Done>
 bool run(const State& root, int root_point, const Plan& plan, std::vector<int>& moves, Expand&& expand, Apply&& apply, Done&& done) {
  moves.clear();
  std::ranges::fill(seen, 0);
  int cap = plan.max_width;
  cur.resize(cap), next.resize(cap);
  cur[0] = root;
  int size = 1;
  std::vector<std::vector<uint32_t>> history;  // 段ごとの (親の番号 * 256 + 手)
  std::vector<uint32_t> back_of;               // 候補の (親の番号 * 256 + 手)
  std::vector<uint16_t> point_of;
  std::vector<int> count(POINTS);
  bool timed = plan.deadline < INFINITY, adaptive = timed && plan.expected > 0;
  width = adaptive ? std::min(cap, plan.first_width) : cap;
  double mark = timer.ms(), rate = 5000;  // rate は 1 ミリ秒に広げられる状態の数
  long long expanded = 0;
  int low = root_point, low_depth = 0, low_index = 0;
  auto walk = [&](int depth, int index) {
   for(int t = depth - 1; t >= 0; t--) {
    uint32_t pm = history[t][index];
    moves.push_back(int(pm & 255));
    index = int(pm >> 8);
   }
   std::ranges::reverse(moves);
  };
  for(int depth = 1; depth <= plan.max_depth; depth++) {
   if(timed) {
    double now = timer.ms();
    if(now > plan.deadline) break;
    if(adaptive) {
     if(now - mark > 5) {
      rate = 0.5 * rate + 0.5 * double(expanded) / (now - mark);
      mark = now, expanded = 0;
     }
     int rest = std::max(plan.expected - depth, plan.expected / 8 + 16);  // 見込みを過ぎても、まだ先があるとみなす
     width = int(std::clamp(rate * (plan.deadline - now) / rest, double(std::min(plan.min_width, cap)), double(cap)));
    }
   }
   // 子を挙げる
   back_of.clear();
   point_of.clear();
   int lo = POINTS, hi = 0;
   expanded += size;
   for(int i = 0; i < size; i++) {
    expand(static_cast<const State&>(cur[i]), [&](uint64_t key, int move, auto&& point_of_child) {
     uint64_t& slot = seen[key >> shift];
     if(slot == key) return;
     slot = key;
     int point = std::min<int>(point_of_child(), POINTS - 1);
     back_of.push_back(uint32_t(i) << 8 | uint32_t(move));
     point_of.push_back(uint16_t(point));
     count[point]++;
     lo = std::min(lo, point);
     hi = std::max(hi, point);
    });
   }
   int m = int(back_of.size());
   if(m == 0) break;
   // 点が小さい順に width 個選ぶ。境目の点のものは、乱数で必要な数だけ選ぶ
   int limit = lo, below = 0;
   while(limit < hi && below + count[limit] < width) below += count[limit], limit++;
   int need = std::min(width - below, count[limit]), tie = count[limit];
   std::fill(count.begin() + lo, count.begin() + hi + 1, 0);
   auto& back = history.emplace_back();
   back.reserve(std::min(m, width));
   int kept = 0, found = -1, found_point = POINTS;
   for(int k = 0; k < m; k++) {
    int point = point_of[k];
    if(point > limit) continue;
    if(point == limit) {
     bool take = rng.randu(tie) < uint32_t(need);
     tie--;
     if(!take) continue;
     need--;
    }
    next[kept] = cur[back_of[k] >> 8];
    apply(next[kept], int(back_of[k] & 255), point);
    back.push_back(back_of[k]);
    if(point < found_point && done(static_cast<const State&>(next[kept]), point)) found = kept, found_point = point;
    if(point < low) low = point, low_depth = depth, low_index = kept;
    kept++;
   }
   std::swap(cur, next);
   size = kept;
   if(found >= 0) {
    walk(depth, found);
    return true;
   }
   if(depth - low_depth > plan.max_stall) break;
  }
  walk(low_depth, low_index);
  return false;
 }
};

}  // namespace ahc
