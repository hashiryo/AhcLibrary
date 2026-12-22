// ahc/anneal.hpp のテスト。test/run.sh が -DLOCAL を付けて組む。
#include "ahc/anneal.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <numeric>

static int failures = 0;
#define CHECK(cond)                                                               \
 do {                                                                             \
  if(!(cond)) {                                                                   \
   std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
   ++failures;                                                                    \
  }                                                                               \
 } while(0)

// 回数で打ち切る Anneal を作る (時間に左右されないように)
static ahc::Anneal fixed(const char* steps, double from, double to) {
 setenv("AHC_STEPS", steps, 1);
 ahc::Anneal sa(1e9, from, to);
 unsetenv("AHC_STEPS");
 return sa;
}

static void test_temperature() {
 auto sa = fixed("3200", 100, 1);
 int n = 0;
 for(; sa.step(); n++) {
  double want = 100 * std::pow(0.01, (n / 32 * 32 + 1) / 3200.0);  // 32 回に 1 回だけ下げる
  CHECK(std::abs(sa.temp - want) < 1e-9 * want);
 }
 CHECK(n == 3200);
}

static void test_time() {
 ahc::Timer t;
 ahc::Anneal sa(20, 5, 1);
 double last = 5;
 while(sa.step()) {
  CHECK(sa.temp <= last && sa.temp >= 1);
  last = sa.temp;
 }
 CHECK(t.ms() >= 20 && t.ms() < 5000);  // 混んでいる環境でも止まることだけを見る
}

static void test_accept() {
 auto sa = fixed("1", 2, 1);
 CHECK(sa.temp == 2);
 for(double gain : {0.0, 1e-9, 3.0}) CHECK(sa.accept(gain));
 for(double loss : {0.5, 2.0, 6.0}) {
  int n = 200000, hit = 0;
  for(int i = 0; i < n; i++) hit += sa.accept(-loss);
  double p = std::exp(-loss / 2);
  CHECK(std::abs(hit - n * p) < 5 * std::sqrt(n * p * (1 - p)));
 }
 CHECK(!sa.accept(-1e18));
}

static void test_best() {
 ahc::Best best{1.0, std::array{0, 0}};
 CHECK(!best.offer(1.0, {9, 9}));  // 同じ値では入れ替えない
 CHECK(!best.offer(0.5, {9, 9}));
 CHECK(best.offer(2.0, {3, 4}));
 CHECK(best.value == 2.0 && best.state[0] == 3 && best.state[1] == 4);
}

// 小さい割り当て問題を焼きなましで解き、全部の並べ方を試した最適値と一致するかを見る
static void test_assignment() {
 constexpr int N = 7;
 for(int t = 0; t < 20; t++) {
  double value[N][N];
  for(auto& row : value)
   for(double& x : row) x = ahc::rng.randf();
  std::array<int, N> a;
  std::iota(a.begin(), a.end(), 0);
  auto total = [&] {
   double s = 0;
   for(int i = 0; i < N; i++) s += value[i][a[i]];
   return s;
  };
  double top = 0;
  do top = std::max(top, total());
  while(std::next_permutation(a.begin(), a.end()));
  double now = total();
  ahc::Best best{now, a};
  for(auto sa = fixed("20000", 0.5, 0.01); sa.step();) {
   int i = ahc::rng(N), j = ahc::rng(N);
   std::swap(a[i], a[j]);
   double v = total();
   if(sa.accept(v - now)) best.offer(now = v, a);
   else std::swap(a[i], a[j]);
  }
  CHECK(std::abs(best.value - top) < 1e-9);
  a = best.state;
  CHECK(std::abs(total() - best.value) < 1e-9);
 }
}

int main() {
 test_temperature();
 test_time();
 test_accept();
 test_best();
 test_assignment();
 if(failures) {
  std::fprintf(stderr, "anneal_test: %d failure(s)\n", failures);
  return 1;
 }
 std::printf("anneal_test: ok\n");
}
