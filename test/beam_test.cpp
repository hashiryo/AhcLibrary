// ahc/beam.hpp のテスト。test/run.sh が -DLOCAL を付けて組む。
#include "ahc/beam.hpp"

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
 std::vector<int> moves;  // ここまでの手。場所の使い回しで別の状態と混ざれば分かる
};

// 候補を全部とっておいて並べ替える素直な版と、残る状態、順番、手の列が一致するか。手によって 1 段から 4 段先へ進む
static void test_random(int keep, int width, bool rewrite) {
 constexpr int LAYERS = 300;
 ahc::Beam<State, int> beam(State{}, keep);
 std::map<int, std::vector<std::pair<double, std::vector<int>>>> naive;
 int id = 0, seen = 0;
 size_t most = 0;
 do {
  seen++;
  for(int i = 0; i < beam.size() && beam.now < LAYERS; i++)
   for(int k = ahc::rng(6); k >= 0; k--) {
    int layer = beam.now + 1 + ahc::rng(4);
    double value = ahc::rng.randf();
    auto moves = beam[i].moves;
    moves.push_back(++id);
    naive[layer].push_back({value, moves});
    CHECK(beam.bar(layer) < 1);
    beam.add(layer, value, i, id);
   }
  most = std::max(most, beam.states.size());
  naive.erase(naive.begin(), naive.upper_bound(beam.now));
  if(naive.empty()) break;
  // 番号が 5 の倍数の手は捨て、rewrite なら値も付け直す
  auto fix = [&](int move, double& value) {
   if(rewrite) value = move % 5 ? move * 0x9E3779B97F4A7C15 % 1000003 : -INFINITY;
  };
  int layer = naive.begin()->first;
  auto want = naive.begin()->second;
  std::ranges::sort(want, std::greater{});
  if((int)want.size() > keep) want.resize(keep);
  for(auto& [value, moves] : want) fix(moves.back(), value);
  std::erase_if(want, [](auto& w) { return w.first == -INFINITY; });
  std::ranges::sort(want, std::greater{});
  if((int)want.size() > width) want.resize(width);
  bool more = beam.next([&](State& s, int move, double& value) { s.moves.push_back(move), fix(move, value); }, width);
  CHECK(more && beam.now == layer && beam.size() == (int)want.size());
  for(int i = 0; i < beam.size() && i < (int)want.size(); i++) {
   CHECK(beam[i].moves == want[i].second);
   CHECK(beam.path(i) == want[i].second);
  }
 } while(!naive.empty());
 CHECK(seen > LAYERS / 5);
 CHECK((int)most <= 5 * keep + 1);  // 段が増えても、使う場所は増え続けない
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

int main() {
 for(int keep : {1, 2, 7, 40})
  for(int width : {1, 5, 1000})
   for(bool rewrite : {false, true}) test_random(keep, width, rewrite);
 test_end();
 if(failures) {
  std::fprintf(stderr, "beam_test: %d failure(s)\n", failures);
  return 1;
 }
 std::printf("beam_test: ok\n");
}
