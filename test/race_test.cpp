// ahc/race.hpp のテスト。
// PairedStats: 試行ごとの値を全部とっておく素直な計算 (double の 2 パス) と、差の分散を照らす。
// Verdict: 決まった入力での打ち切りと残す数、共通の乱数で候補を比べる逐次半減で、1 位をどのくらい選べるか。
#include "ahc/race.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numeric>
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

// 平均 0、分散 1 の正規乱数
static double normal(ahc::Xorshift64& rng) {
 double u = std::max(rng.randf(), 1e-300), v = rng.randf();
 return std::sqrt(-2 * std::log(u)) * std::cos(6.283185307179586 * v);
}

static void check_paired_stats(ahc::Xorshift64& rng) {
 constexpr int C = 12;
 for(int t = 0; t < 30; t++) {
  int n = rng.randint(2, C);
  ahc::race::PairedStats<C> stats;
  stats.reset();
  std::vector<int> order(n);
  std::iota(order.begin(), order.end(), 0);
  std::vector<std::vector<double>> values(n);  // 最初の並びでの番号ごとの、試行ごとの値 (scale で割ったもの)
  float scale = float(10 + rng.randu(1000));
  int count = rng.randint(1, 60);
  for(int k = 0; k < count; k++) {
   rng.shuffle(order);  // 試行ごとに並びが変わっても、番号ごとに貯まる
   double common = 1000 * normal(rng);
   float v[C];
   int index[C];
   for(int r = 0; r < n; r++) {
    index[r] = order[r];
    v[r] = float(common + 5 * order[r] + 20 * normal(rng));
    values[order[r]].push_back(v[r] / scale);
   }
   stats.add(n, index, v, scale);
  }
  for(int i = 0; i < n; i++)
   for(int j = 0; j < n; j++) {
    if(i == j) continue;
    double mean = 0, sq = 0;
    for(int k = 0; k < count; k++) mean += (values[i][k] - values[j][k]) / count;
    for(int k = 0; k < count; k++) sq += std::pow(values[i][k] - values[j][k] - mean, 2);
    double naive = std::max(0.01, sq / std::max(1, count - 1));
    double got = stats.variance(i, j, count);
    CHECK(std::fabs(got - naive) <= 1e-3 * naive + 1e-4);
   }
 }
}

static void check_verdict_rules() {
 ahc::race::Tune tune;
 const float v0 = 6.3f;
 // どの候補とも差がはっきりしていれば打ち切る
 {
  ahc::race::Verdict g;
  for(int r = 1; r < 8; r++) g.add(60.f * r, 0.5f, 40, v0, tune);
  CHECK(g.z > tune.gate);
  CHECK(g.more(tune, v0) == 0);
 }
 // 差がはっきりしない候補があれば続け (無ければ打ち切る)、残す数は n の 3 分の 1 から 3 分の 2 の間
 for(int n : {4, 5, 8, 13, 28}) {
  for(int close = 0; close < n; close++) {
   ahc::race::Verdict g;
   for(int r = 1; r < n; r++) g.add(r <= close ? 0.5f : 500.f, 4.f, 10, v0, tune);
   float m = g.more(tune, v0);
   CHECK(close == 0 ? m == 0 : m >= .22f && m <= 1.7f);
   int k = g.survive(n, tune);
   CHECK(k >= std::max(2, (n + 2) / 3) && k <= std::min(n - 1, (2 * n + 1) / 3));
   CHECK(k == std::clamp(1 + close, std::max(2, (n + 2) / 3), std::min(n - 1, (2 * n + 1) / 3)));
  }
 }
 // keep が 0 か、候補が 3 つ以下なら半分を残す
 {
  ahc::race::Tune half = tune;
  half.keep = 0;
  ahc::race::Verdict g;
  for(int r = 1; r < 9; r++) g.add(0.f, 1.f, 5, v0, tune);
  CHECK(g.survive(9, half) == 5);
  CHECK(g.survive(3, tune) == 2);
 }
}

// 候補 n 個を逐次半減で比べ、選んだ候補と使った試行の数を返す。
// 候補 i の値は mu[i] + 共通の偶然 + 候補ごとの偶然。共通の偶然は候補ごとの偶然よりずっと大きい
struct RaceResult {
 int chosen, trials;
};
static RaceResult run_race(const std::vector<double>& mu, ahc::Xorshift64& rng) {
 constexpr int C = 16;
 const ahc::race::Tune tune;
 const float v0 = 1.f, scale = 1.f;
 int n = int(mu.size());
 struct Cand {
  int id;
  float score;
 };
 std::vector<Cand> a(n);
 for(int i = 0; i < n; i++) a[i] = {i, 0.f};
 ahc::race::PairedStats<C> stats;
 stats.reset();
 int t = 0, per_stage = 4;
 while(n > 1) {
  for(int k = 0; k < per_stage; k++) {
   double common = 10 * normal(rng);
   float v[C];
   int index[C];
   for(int r = 0; r < n; r++) {
    v[r] = float(mu[a[r].id] + common + 0.5 * normal(rng));
    a[r].score += v[r];
    index[r] = a[r].id;
   }
   stats.add(n, index, v, scale);
   ++t;
  }
  std::sort(a.begin(), a.begin() + n, [](const Cand& x, const Cand& y) { return x.score > y.score; });
  ahc::race::Verdict g;
  for(int r = 1; r < n; r++) g.add((a[0].score - a[r].score) / scale, stats.variance(a[0].id, a[r].id, t), t, v0, tune);
  float more = g.more(tune, v0);
  if(more == 0) break;
  per_stage = std::max(1, int(per_stage * 2 * more));
  n = g.survive(n, tune);
 }
 return {a[0].id, t};
}

static void check_race(ahc::Xorshift64& rng) {
 // 1 位が 1 だけ良い (候補ごとの偶然の 2 倍)。共通の偶然は 10 なので、差を見ずに平均を比べると見分けにくい
 std::vector<double> clear(12, 0.0), close(12, 0.0);
 clear[0] = 1.0;
 for(int i = 1; i < 12; i++) close[i] = -0.01 * i;
 int right = 0, clear_trials = 0, close_trials = 0;
 const int runs = 300;
 for(int k = 0; k < runs; k++) {
  RaceResult r = run_race(clear, rng);
  right += r.chosen == 0;
  clear_trials += r.trials;
  close_trials += run_race(close, rng).trials;
 }
 std::printf("race_test: 差がはっきりした 12 候補で 1 位を選んだ割合 %.3f、試行の平均 %.1f 回 (差がほとんど無い 12 候補では %.1f 回)\n", double(right) / runs, double(clear_trials) / runs, double(close_trials) / runs);
 CHECK(right >= runs * 9 / 10);
 CHECK(clear_trials * 2 < close_trials);  // はっきりしていれば早く打ち切る
}

int main() {
 ahc::Xorshift64 rng(3);
 check_paired_stats(rng);
 check_verdict_rules();
 check_race(rng);
 if(failures) {
  std::fprintf(stderr, "race_test: %d failure(s)\n", failures);
  return 1;
 }
 std::printf("race_test: ok\n");
}
