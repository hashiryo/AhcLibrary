#pragma once

// ビームサーチの骨組み。状態を丸ごと写して進め、たどってきた手を覚えておく。履歴に残すのは手だけで、使い終えた状態は消える。
//
//   Beam<State, Move> beam(root, 50, 300, 1800);          // 段ごとに候補を良い順に残す。300 段目まで進めて 1800 ms で終わるように、残す数を決めていく (初めは 50)
//   do {
//    for(int i = 0; i < beam.size(); i++) …               // 今の段の状態は、良い順に beam[0], beam[1], …
//     beam.add(beam.now + 1, value, i, move);             // beam[i] から手 move で進む候補を、段 now + 1 に入れる。value は大きいほどよい
//   } while(beam.next([&](State& s, const Move& m, double& value) { … }));   // 候補のある次の段へ進み、写した状態に手を適用する
//   for(Move m : beam.path(0)) …                          // 一番良い状態までの手
//
// 段は「進み具合が同じ状態どうしを比べる」ための番号で、何を進み具合とするかで強さが大きく変わる。
// 1 手で進む量が手によって違うなら、now + 2 や now + 5 の段に入れてよい。重い段の前では、番号を多めに進めておくと、時間がならされる。
// next に渡す関数の中で、詳しく調べ直して value を書き換えてもよい。-INFINITY にすると捨てる (同じ状態の除去など)。
// 調べ直したあとの良い順に半分だけ残したいときは、next(関数, 0.5) とする。
// 段の数と時間を省くと、残す数は keep のまま変わらない。
// widen(段, 倍率) で、その段だけ多めに (少なめに) 残せる。1 手番を小さな段に分けたときに、手番の変わり目の段だけ 2〜4 倍にすると、計算をほとんど増やさずに強くなることがある。
//
// add に key (同じ状態なら同じ値) を渡すと、その段では同じ key の候補のうち良いほうだけが残る。
// key は上位ビットで表を引くので、全体がよく混ざった 0 でない値にする。表は小さいので、まれに重複が残る。
// front は、残り時間の平均の何倍を今の段に使うか。終盤の段ほど 1 状態が重くて時間切れになるときは、1 に下げると最後まで幅が保てる。

#include <algorithm>
#include <bit>
#include <climits>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

#include "ahc/core.hpp"

namespace ahc {

template <class State, class Move>
struct Beam {
 struct Step {  // たどってきた手。状態は持たないので、段が多くてもメモリは小さい
  int parent;    // 親の steps の位置 (根の子は -1)
  Move move;
 };
 struct Node {
  State state;
  int step = -1;  // この状態へ来た手の steps の位置
 };
 struct Candidate {
  double value;
  std::shared_ptr<Node> node;  // 手を適用する前の状態。next の中で、適用した状態に替わる
  Move move;
  uint64_t key;
 };
 struct Layer {
  std::vector<Candidate> found;
  double bar = -INFINITY;
  std::vector<int> slot;  // key の上位ビットから、found の位置 + 1 (0 は空き)
  double wide = 1;        // 残す数を、keep の何倍にするか
 };
 std::vector<Layer> layers{1};
 std::vector<std::shared_ptr<Node>> nodes;  // 今の段の状態 (良い順)
 std::vector<Step> steps;                   // 手を適用した状態ごとに 1 つ積む
 int now = 0, end;
 size_t keep;
 double limit, front = 2, last = timer.ms(), work = 0, spent = 0;

 Beam(const State& root, int keep_, int end_ = 0, double limit_ms = INFINITY) : nodes{std::make_shared<Node>(root)}, end(end_), keep(keep_), limit(limit_ms) {}
 // 調べる状態の数。時間を過ぎたら 1 になるので、重い段も途中で終わる
 int size() const { return std::min((int)nodes.size(), timer.ms() > limit ? 1 : INT_MAX); }
 State& operator[](int i) { return nodes[i]->state; }

 // これより良くない候補は、その段に残らない。候補を作る途中で打ち切るのに使ってよい
 double bar(int layer) const { return layer < (int)layers.size() ? layers[layer].bar : -INFINITY; }
 // 段 layer で残す数を、ほかの段の times 倍にする。その段に候補を入れる前に呼ぶ
 void widen(int layer, double times) { at(layer).wide = times; }
 void add(int layer, double value, int i, const Move& move, uint64_t key = 0) {
  if(value <= bar(layer)) return;
  auto& l = at(layer);
  if(key) {
   if(l.slot.empty()) l.slot.resize(std::bit_ceil(8 * room(l)));
   int& at = slot_of(l, key);
   if(at && l.found[at - 1].key == key) {
    if(value > l.found[at - 1].value) l.found[at - 1] = {value, nodes[i], move, key};
    return;
   }
   at = l.found.size() + 1;
  }
  l.found.push_back({value, nodes[i], move, key});
  if(l.found.size() >= 2 * room(l)) cut(l);
 }
 Layer& at(int layer) {
  if(layer >= (int)layers.size()) layers.resize(layer + 1);
  return layers[layer];
 }
 size_t room(const Layer& l) const { return std::max(1., keep * l.wide); }
 static int& slot_of(Layer& l, uint64_t key) { return l.slot[key >> (std::countl_zero(l.slot.size()) + 1)]; }
 void cut(Layer& l) {
  size_t n = room(l);
  if(l.found.size() <= n) return;
  std::ranges::nth_element(l.found, l.found.begin() + (n - 1), std::greater{}, &Candidate::value);
  l.found.resize(n);
  l.bar = l.found.back().value;
  if(!l.slot.empty()) {  // 位置が変わったので、表を作り直す
   std::ranges::fill(l.slot, 0);
   for(int i = 0; auto& c : l.found) slot_of(l, c.key) = ++i;
  }
 }
 // もう候補がなければ、今の段を残したまま false を返す
 template <class F>
 bool next(F apply, double ratio = 1) {
  auto l = std::find_if(layers.begin() + now + 1, layers.end(), [](auto& l) { return !l.found.empty(); });
  if(l == layers.end()) return false;
  int from = now;
  now = int(l - layers.begin());
  if(limit < INFINITY) {
   // 最近の速さ (残した数 × 進んだ段 ÷ 時間) から、残す数を決める。序盤の段ほど重くて大事なことが多いので、残り時間の平均の front 倍 (既定は 2) を今の段に使う。
   // 候補が足りなかった段では、残す数を増やさない
   double t = timer.ms();
   work = .97 * work + double(keep) * (now - from);
   spent = .97 * spent + t - last;
   last = t;
   keep = (size_t)std::clamp(work / spent * front * (limit - t) / std::max(end - now, 1), 1., l->found.size() < keep ? keep : 2. * keep);
  }
  cut(*l);
  for(auto& [value, node, move, key] : l->found) {
   steps.push_back({node->step, move});
   node = std::make_shared<Node>(node->state, int(steps.size()) - 1);
   apply(node->state, move, value);
  }
  std::ranges::sort(l->found, std::greater{}, &Candidate::value);
  nodes.clear();
  for(auto& c : l->found)
   if(c.value > -INFINITY && nodes.size() < room(*l) * ratio) nodes.push_back(c.node);
  *l = {};
  return true;
 }
 std::vector<Move> path(int i) const {
  std::vector<Move> moves;
  for(int s = nodes[i]->step; s >= 0; s = steps[s].parent) moves.push_back(steps[s].move);
  std::ranges::reverse(moves);
  return moves;
 }
};

}  // namespace ahc
