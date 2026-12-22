#pragma once

// ビームサーチの骨組み。状態を丸ごと写して進め、たどってきた手を覚えておく。
//
//   Beam<State, Move> beam(root, 100);                    // 段ごとに、候補を良い順に 100 個まで残す
//   do {
//    for(int i = 0; i < beam.size(); i++) …               // 今の段の状態は、良い順に beam[0], beam[1], …
//     beam.add(beam.now + 1, value, i, move);             // beam[i] から手 move で進む候補を、段 now + 1 に入れる。value は大きいほどよい
//   } while(beam.next([&](State& s, const Move& m, double& value) { … }));   // 候補のある次の段へ進み、写した状態に手を適用する
//   for(Move m : beam.path(0)) …                          // 一番良い状態までの手
//
// 段は「進み具合が同じ状態どうしを比べる」ための番号で、何を進み具合とするかで強さが大きく変わる。
// 1 手で進む量が手によって違うなら、now + 2 や now + 5 の段に入れてよい。
// next に渡す関数の中で、詳しく調べ直して value を書き換えてもよい。-INFINITY にすると捨てる (同じ状態の除去など)。
// 調べ直したあとの良い順に 50 個だけ残したいときは、next(関数, 50) とする。

#include <algorithm>
#include <climits>
#include <cmath>
#include <functional>
#include <vector>

namespace ahc {

template <class State, class Move>
struct Beam {
 struct Candidate {
  double value;
  int from, to;  // 元の状態と、手を適用した状態 (states の番号)
  Move move;
 };
 struct Layer {
  std::vector<Candidate> found;
  double bar = -INFINITY;
 };
 struct Step {
  int parent;
  Move move;
 };
 std::vector<State> states;
 std::vector<int> step{-1}, last{0};              // states ごとの、最後の手 (steps の番号) と、候補を入れた一番先の段
 std::vector<int> order{0}, live{0}, idle;        // 今の段の状態 (良い順)、これからも使う状態、空いている場所
 std::vector<Step> steps;
 std::vector<Layer> layers{1};
 int now = 0;
 size_t keep;

 Beam(const State& root, int keep_) : states{root}, keep(keep_) {}
 int size() const { return (int)order.size(); }
 State& operator[](int i) { return states[order[i]]; }

 // これより良くない候補は、その段に残らない。候補を作る途中で打ち切るのに使ってよい
 double bar(int layer) const { return layer < (int)layers.size() ? layers[layer].bar : -INFINITY; }
 void add(int layer, double value, int i, const Move& move) {
  if(layer >= (int)layers.size()) layers.resize(layer + 1);
  auto& l = layers[layer];
  if(value <= l.bar) return;
  l.found.push_back({value, order[i], 0, move});
  last[order[i]] = std::max(last[order[i]], layer);
  if(l.found.size() >= 2 * keep) cut(l);
 }
 void cut(Layer& l) {
  if(l.found.size() <= keep) return;
  std::ranges::nth_element(l.found, l.found.begin() + (keep - 1), std::greater{}, &Candidate::value);
  l.found.resize(keep);
  l.bar = l.found.back().value;
 }
 // もう候補がなければ、今の段を残したまま false を返す
 template <class F>
 bool next(F apply, int width = INT_MAX) {
  int to = now + 1;
  while(to < (int)layers.size() && layers[to].found.empty()) to++;
  if(to >= (int)layers.size()) return false;
  now = to;
  auto& found = layers[now].found;
  cut(layers[now]);
  std::erase_if(live, [&](int i) { return last[i] < now && (idle.push_back(i), true); });
  for(auto& c : found) {
   if(idle.empty()) {
    idle.push_back((int)states.size());
    states.push_back(states[c.from]);
    step.push_back(0);
    last.push_back(0);
   }
   c.to = idle.back();
   states[c.to] = states[c.from];
   apply(states[c.to], c.move, c.value);
   if(c.value > -INFINITY) idle.pop_back();
  }
  std::erase_if(found, [](const Candidate& c) { return c.value == -INFINITY; });
  std::ranges::sort(found, std::greater{}, &Candidate::value);
  order.clear();
  for(auto& c : found) {
   if((int)order.size() == width) {
    idle.push_back(c.to);
    continue;
   }
   order.push_back(c.to);
   live.push_back(c.to);
   step[c.to] = (int)steps.size();
   last[c.to] = 0;
   steps.push_back({step[c.from], c.move});
  }
  layers[now] = {};
  return true;
 }
 std::vector<Move> path(int i) const {
  std::vector<Move> moves;
  for(int s = step[order[i]]; s >= 0; s = steps[s].parent) moves.push_back(steps[s].move);
  std::ranges::reverse(moves);
  return moves;
 }
};

}  // namespace ahc
