// ahc/beam.hpp のテスト。test/run.sh が -DLOCAL を付けて組む。
#include "ahc/beam.hpp"

#include <cmath>
#include <cstdio>
#include <map>
#include <utility>
#include <vector>

#include "ahc/core.hpp"

static int failures = 0;
#define CHECK(cond)                                                               \
 do {                                                                             \
  if(!(cond)) {                                                                   \
   std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
   ++failures;                                                                    \
  }                                                                               \
 } while(0)

struct State {
 static inline int alive = 0;  // 今ある状態の数
 std::vector<int> moves;       // ここまでの手
 State() { alive++; }
 State(const State& s) : moves(s.moves) { alive++; }
 ~State() { alive--; }
};

// 候補を全部とっておいて並べ替える素直な版と、残る状態、順番、手の列が一致するか。手によって 1 段から 4 段先へ進む
static void test_random(int keep, double ratio, bool rewrite, bool keyed) {
 // 番号が 7 の倍数の段だけ、3 倍残す
 auto room = [&](int layer) { return layer % 7 ? keep : 3 * keep; };
 constexpr int LAYERS = 300;
 ahc::Beam<State, int> beam(State{}, keep);
 std::map<int, std::vector<std::pair<double, std::vector<int>>>> naive;
 std::map<int, std::map<uint64_t, size_t>> where;  // 段ごとの、key と naive の中の位置
 int id = 0, seen = 0;
 int most = 0;
 do {
  seen++;
  for(int k = 1; k <= 4; k++)
   if((beam.now + k) % 7 == 0) beam.widen(beam.now + k, 3);
  for(int i = 0; i < beam.size() && beam.now < LAYERS; i++)
   for(int k = ahc::rng(6); k >= 0; k--) {
    int layer = beam.now + 1 + ahc::rng(4);
    double value = ahc::rng.randf();
    auto moves = beam[i].moves;
    moves.push_back(++id);
    // key は 1〜7 を上位 3 ビットに置く。どの表の大きさでも別の場所になるので、素直な版と一致する
    uint64_t key = keyed ? uint64_t(1 + ahc::rng(7)) << 61 : 0;
    auto& list = naive[layer];
    if(!key || !where[layer].contains(key)) {
     if(key) where[layer][key] = list.size();
     list.push_back({value, moves});
    } else if(auto& same = list[where[layer][key]]; value > same.first)
     same = {value, moves};
    CHECK(beam.bar(layer) < 1);
    beam.add(layer, value, i, id, key);
   }
  most = std::max(most, State::alive);
  naive.erase(naive.begin(), naive.upper_bound(beam.now));
  if(naive.empty()) break;
  // 番号が 5 の倍数の手は捨て、rewrite なら値も付け直す
  auto fix = [&](int move, double& value) {
   if(rewrite) value = move % 5 ? move * 0x9E3779B97F4A7C15 % 1000003 : -INFINITY;
  };
  int layer = naive.begin()->first;
  auto want = naive.begin()->second;
  std::ranges::sort(want, std::greater{});
  if((int)want.size() > room(layer)) want.resize(room(layer));
  for(auto& [value, moves] : want) fix(moves.back(), value);
  std::erase_if(want, [](auto& w) { return w.first == -INFINITY; });
  std::ranges::sort(want, std::greater{});
  if(int width = (int)std::ceil(room(layer) * ratio); (int)want.size() > width) want.resize(width);
  bool more = beam.next([&](State& s, int move, double& value) { s.moves.push_back(move), fix(move, value); }, ratio);
  CHECK(more && beam.now == layer && beam.size() == (int)want.size());
  for(int i = 0; i < beam.size() && i < (int)want.size(); i++) {
   CHECK(beam[i].moves == want[i].second);
   CHECK(beam.path(i) == want[i].second);
  }
 } while(!naive.empty());
 CHECK(seen > (rewrite && keep == 1 ? 5 : LAYERS / 5));  // 1 つずつ残して捨てもすると、早く尽きることがある
 CHECK(most <= 20 + 12 * keep);  // 使い終えた状態は消える (段が 300 あっても、生きている状態の数は残す数に比例する)
}

// 候補がなくなったら false を返し、最後の段の状態が残る
static void test_end() {
 ahc::Beam<int, int> beam(0, 3);
 auto add = [](int& s, int move, double) { s += move; };
 for(int step = 0; step < 4; step++) {
  for(int i = 0; i < beam.size(); i++)
   for(int m = 1; m <= 3; m++) beam.add(beam.now + 1, beam[i] + m, i, m);
  CHECK(beam.next(add));
 }
 CHECK(!beam.next(add) && !beam.next(add));
 CHECK(beam.now == 4 && beam.size() == 3 && beam[0] == 12);
 CHECK((beam.path(0) == std::vector<int>{3, 3, 3, 3}));
}

// 残す数は、余裕があれば増え、間に合わなければ減って、決めた時刻のあとは 1 つずつ進む。候補が足りないあいだは増えない
static void test_time() {
 auto run = [](int keep, int layers, double ms, int children, double slow) {
  double start = ahc::timer.ms();
  ahc::Beam<int, int> beam(0, keep, layers, start + ms);
  size_t most = 0;
  bool ok = true;
  while(ok && beam.now < layers) {
   for(int i = 0; i < beam.size(); i++) {
    for(double t = ahc::timer.ms(); ahc::timer.ms() < t + slow;);
    for(int m = 0; m < children; m++) beam.add(beam.now + 1, ahc::rng.randf(), i, m);
   }
   ok = beam.next([](int&, int, double) {}) && beam.size() >= 1 && beam.size() <= (int)beam.keep;
   most = std::max(most, beam.keep);
  }
  CHECK(ok);
  return std::pair{most, ahc::timer.ms() - start};
 };
 CHECK(run(1, 100, 100, 3, 0).first >= 20);
 CHECK(run(1000, 100, 50, 3, 0.05).second < 1000);  // 残す数を変えなければ 5000 ms かかる
 CHECK(run(10, 1000, 1000, 1, 0).first == 10);
 // front を 0 にすると今の段に時間を使わないので、残す数は 1 になる
 ahc::Beam<int, int> beam(0, 8, 10, ahc::timer.ms() + 1000);
 beam.front = 0;
 for(int m = 0; m < 20; m++) beam.add(1, m, 0, m);
 CHECK(beam.next([](int&, int, double) {}) && beam.keep == 1 && beam.size() == 1);
}

int main() {
 for(int keep : {1, 2, 7, 40})
  for(double ratio : {0.01, 0.5, 1.})
   for(bool rewrite : {false, true}) test_random(keep, ratio, rewrite, false);
 // key を渡すと、段ごとに同じ key の良いほうだけが残る。値を付け直すと候補が尽きやすいので、付け直さない
 for(int keep : {1, 2, 7, 40})
  for(double ratio : {0.01, 0.5, 1.}) test_random(keep, ratio, false, true);
 test_end();
 test_time();
 if(failures) {
  std::fprintf(stderr, "beam_test: %d failure(s)\n", failures);
  return 1;
 }
 std::printf("beam_test: ok\n");
}
