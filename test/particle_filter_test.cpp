// ahc/particle_filter.hpp のテスト。
// 表が出る確率 p が分からない硬貨を投げ続け、粒子の事後分布が、厳密な事後分布 (一様な事前分布ならベータ分布) と合うか。
// sample が重みの累積を素直に先頭から探した結果と一致するか。
#include "ahc/particle_filter.hpp"

#include <cmath>
#include <cstdio>

#include "ahc/core.hpp"

static int failures = 0;
#define CHECK(cond)                                                               \
 do {                                                                             \
  if(!(cond)) {                                                                   \
   std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
   ++failures;                                                                    \
  }                                                                               \
 } while(0)

struct Coin {
 float p;
};

static ahc::ParticleFilter<Coin, 512> filter;

static double normal(ahc::Xorshift64& rng) {
 double u = std::max(rng.randf(), 1e-300), v = rng.randf();
 return std::sqrt(-2 * std::log(u)) * std::cos(6.283185307179586 * v);
}

int main() {
 ahc::Xorshift64 rng(17);
 auto uniform = [&] { return float(rng.randf()); };

 // sample(r) は、cdf[i] >= r となる最初の i の粒子を返す
 {
  filter.reset([&](Coin& c) { c.p = float(rng.randf()); });
  for(int t = 0; t < 5; t++) filter.update([&](const Coin& c) { return 0.2f + c.p; }, [](Coin&) {}, uniform);
  for(int k = 0; k < 2000; k++) {
   float r = float(rng.randf());
   int naive = 0;
   while(naive < 511 && filter.cdf[naive] < r) naive++;
   CHECK(&filter.sample(r) == &filter.x[naive]);
  }
 }

 // 表が出る確率 0.3 の硬貨を 400 回投げる。散らす手順は、これまでの結果を使うメトロポリス法の 3 歩
 const double truth = 0.3;
 int heads = 0, tails = 0, resampled = 0;
 filter.reset([&](Coin& c) { c.p = float(rng.randf()); });
 auto log_post = [&](double p) { return heads * std::log(p) + tails * std::log(1 - p); };
 auto move = [&](Coin& c) {
  for(int step = 0; step < 3; step++) {
   double q = c.p + 0.05 * normal(rng);
   if(q <= 0 || q >= 1) continue;
   if(std::log(std::max(rng.randf(), 1e-300)) < log_post(q) - log_post(c.p)) c.p = float(q);
  }
 };
 for(int t = 0; t < 400; t++) {
  bool head = rng.randf() < truth;
  heads += head;
  tails += !head;
  resampled += filter.update([&](const Coin& c) { return head ? c.p : 1 - c.p; }, move, uniform);

  double wsum = 0, mean = 0, sq = 0;
  for(int i = 0; i < 512; i++) {
   wsum += filter.wt[i];
   mean += filter.wt[i] * filter.x[i].p;
  }
  for(int i = 0; i < 512; i++) sq += filter.wt[i] * std::pow(filter.x[i].p - mean, 2);
  CHECK(std::fabs(wsum - 1) < 1e-4 && std::fabs(filter.cdf[511] - 1) < 1e-4);
  if(t + 1 == 20 || t + 1 == 100 || t + 1 == 400) {
   // 厳密な事後分布は Beta(1 + 表の回数, 1 + 裏の回数)
   double a = 1 + heads, b = 1 + tails;
   double exact_mean = a / (a + b), exact_sd = std::sqrt(a * b / ((a + b) * (a + b) * (a + b + 1)));
   std::printf("particle_filter_test: %3d 回投げて、事後平均 %.4f (厳密 %.4f)、事後の標準偏差 %.4f (厳密 %.4f)\n", t + 1, mean, exact_mean, std::sqrt(sq), exact_sd);
   CHECK(std::fabs(mean - exact_mean) < 0.25 * exact_sd);
   CHECK(std::fabs(std::sqrt(sq) - exact_sd) < 0.25 * exact_sd);
  }
 }
 std::printf("particle_filter_test: リサンプリングは 400 回の観測のうち %d 回\n", resampled);
 CHECK(resampled >= 3);  // リサンプリングと散らす手順を通った

 // sample で選んだ粒子の平均も、重み付きの平均に近い
 {
  double mean = 0, picked = 0;
  for(int i = 0; i < 512; i++) mean += filter.wt[i] * filter.x[i].p;
  for(int k = 0; k < 20000; k++) picked += filter.sample(float(rng.randf())).p / 20000;
  CHECK(std::fabs(picked - mean) < 0.01);
 }

 if(failures) {
  std::fprintf(stderr, "particle_filter_test: %d failure(s)\n", failures);
  return 1;
 }
 std::printf("particle_filter_test: ok\n");
}
