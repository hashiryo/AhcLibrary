// ahc/flat_beam.hpp のテスト。test/run.sh が -DLOCAL を付けて組む。
#include "ahc/flat_beam.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <numeric>
#include <unordered_map>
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

// 3x3 のスライドパズル。手は空きマスを動かす向き (0..3)
struct Puzzle {
 std::array<int, 9> cell{1, 2, 3, 4, 5, 6, 7, 8, 0};
 int blank = 8;
 int target(int d) const {
  int r = blank / 3 + (d == 1) - (d == 0), c = blank % 3 + (d == 3) - (d == 2);
  return r < 0 || r > 2 || c < 0 || c > 2 ? -1 : r * 3 + c;
 }
 void move(int d) {
  int to = target(d);
  std::swap(cell[blank], cell[to]);
  blank = to;
 }
 uint64_t code() const {
  uint64_t x = 0;
  for(int v : cell) x = x * 9 + v;
  return x;
 }
 uint64_t key() const { return (code() + 1) * 0x9E3779B97F4A7C15; }
 int distance() const {
  int sum = 0;
  for(int i = 0; i < 9; i++)
   if(cell[i]) sum += std::abs(i / 3 - (cell[i] - 1) / 3) + std::abs(i % 3 - (cell[i] - 1) % 3);
  return sum;
 }
};

// 完成形からの手数 (幅優先探索)
static std::unordered_map<uint64_t, int> all_distances() {
 std::unordered_map<uint64_t, int> dist{{Puzzle{}.code(), 0}};
 std::vector<Puzzle> queue{Puzzle{}};
 for(size_t i = 0; i < queue.size(); i++) {
  int now = dist[queue[i].code()];
  for(int d = 0; d < 4; d++) {
   if(queue[i].target(d) < 0) continue;
   Puzzle next = queue[i];
   next.move(d);
   if(dist.emplace(next.code(), now + 1).second) queue.push_back(next);
  }
 }
 return dist;
}

static auto expand = [](const Puzzle& s, auto&& push) {
 for(int d = 0; d < 4; d++) {
  if(s.target(d) < 0) continue;
  Puzzle next = s;
  next.move(d);
  push(next.key(), d, [&] { return next.distance(); });
 }
};
static auto apply = [](Puzzle& s, int d, int) { s.move(d); };

static Puzzle scrambled(int steps) {
 Puzzle s;
 for(int i = 0; i < steps; i++) {
  int d = ahc::rng(4);
  if(s.target(d) >= 0) s.move(d);
 }
 return s;
}

// 幅が全部の状態より大きければ、幅優先探索と同じ最短の手順になる。狭くしても、返した手順で完成する
static void test_puzzle(const std::unordered_map<uint64_t, int>& dist) {
 ahc::FlatBeam<Puzzle> beam;
 for(int trial = 0; trial < 20; trial++) {
  Puzzle root = scrambled(200);
  if(root.distance() == 0) continue;
  std::vector<int> moves;
  auto done = [](const Puzzle&, int point) { return point == 0; };
  CHECK(beam.run(root, root.distance(), {.max_width = 200000, .max_depth = 100}, moves, expand, apply, done));
  CHECK((int)moves.size() == dist.at(root.code()));
  Puzzle s = root;
  for(int d : moves) s.move(d);
  CHECK(s.distance() == 0);
  if(beam.run(root, root.distance(), {.max_width = 100, .max_depth = 200}, moves, expand, apply, done)) {
   s = root;
   for(int d : moves) s.move(d);
   CHECK(s.distance() == 0 && (int)moves.size() >= dist.at(root.code()));
  }
 }
}

// 完成しないまま終わると、途中で点が一番小さかった状態までの手順を返す
static void test_unsolved(const std::unordered_map<uint64_t, int>& dist) {
 ahc::FlatBeam<Puzzle> beam;
 Puzzle root = scrambled(200);
 while(dist.at(root.code()) < 16) root = scrambled(200);
 std::vector<Puzzle> layer{root};
 std::unordered_map<uint64_t, int> seen{{root.code(), 0}};
 int best = root.distance();
 for(int depth = 1; depth <= 10; depth++) {
  std::vector<Puzzle> next;
  for(auto& s : layer)
   for(int d = 0; d < 4; d++) {
    if(s.target(d) < 0) continue;
    Puzzle t = s;
    t.move(d);
    if(seen.emplace(t.code(), depth).second) next.push_back(t), best = std::min(best, t.distance());
   }
  layer = std::move(next);
 }
 std::vector<int> moves;
 CHECK(!beam.run(root, root.distance(), {.max_width = 100000, .max_depth = 10}, moves, expand, apply, [](const Puzzle&, int) { return false; }));
 Puzzle s = root;
 for(int d : moves) s.move(d);
 CHECK(s.distance() == best && (int)moves.size() <= 10);
}

// 決まった手数の最適化。目的の状態が同じ段にたくさんあるときは、点が一番小さいものを選ぶ。手の番号は 255 まで使える
static void test_fixed_depth() {
 struct State {
  int depth = 0, cost = 0, residue = 0;
  uint64_t path = 1;
 };
 ahc::FlatBeam<State> beam(1000);  // 表の大きさは 2 のべき乗でなくてよい
 for(int trial = 0; trial < 10; trial++) {
  constexpr int T = 4;
  std::array<std::array<int, 10>, T> price;
  for(auto& row : price)
   for(int& x : row) x = ahc::rng(1000);
  auto step = [&](State s, int move) {
   int d = move - 246;
   s.cost += price[s.depth][d];
   s.residue = (s.residue * 10 + d) % 97;
   s.depth++;
   s.path = s.path * 256 + move;
   return s;
  };
  auto point = [](const State& s) { return s.cost + s.residue * 20; };
  int best = 1 << 30;
  std::vector<State> layer{State{}};
  for(int depth = 0; depth < T; depth++) {
   std::vector<State> next;
   for(auto& s : layer)
    for(int m = 246; m < 256; m++) next.push_back(step(s, m));
   layer = std::move(next);
  }
  for(auto& s : layer) best = std::min(best, point(s));
  std::vector<int> moves;
  bool solved = beam.run(
      State{}, 0, {.max_width = 20000, .max_depth = T}, moves,
      [&](const State& s, auto&& push) {
       for(int m = 246; m < 256; m++) {
        State t = step(s, m);
        push(t.path * 0x9E3779B97F4A7C15, m, [&] { return point(t); });
       }
      },
      [&](State& s, int m, int) { s = step(s, m); }, [](const State& s, int) { return s.depth == T; });
  CHECK(solved && (int)moves.size() == T);
  State s;
  for(int m : moves) s = step(s, m);
  CHECK(point(s) == best);
 }
}

// 時刻を渡すと打ち切り、見込みの手数を渡すと幅を変えながら進む
static void test_time() {
 ahc::FlatBeam<uint64_t> beam;
 std::vector<int> moves;
 double start = ahc::timer.ms();
 bool solved = beam.run(
     1, 0, {.max_width = 100000, .max_depth = 1 << 30, .expected = 1000, .deadline = start + 100}, moves,
     [](uint64_t s, auto&& push) {
      for(int m = 0; m < 4; m++) push((s * 4 + m) * 0x9E3779B97F4A7C15, m, [&] { return int(s % 100); });
     },
     [](uint64_t& s, int m, int) { s = s * 4 + m; }, [](uint64_t, int) { return false; });
 CHECK(!solved);
 CHECK(ahc::timer.ms() - start < 2000);
 CHECK(beam.width >= 500 && beam.width <= 100000);
}

int main() {
 auto dist = all_distances();
 test_puzzle(dist);
 test_unsolved(dist);
 test_fixed_depth();
 test_time();
 if(failures) {
  std::fprintf(stderr, "flat_beam_test: %d failure(s)\n", failures);
  return 1;
 }
 std::printf("flat_beam_test: ok\n");
}
