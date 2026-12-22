// ahc/core.hpp のテスト。test/run.sh が -DLOCAL を付けて組む。
#include "ahc/core.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <numeric>
#include <sstream>
#include <vector>

static int failures = 0;
#define CHECK(cond)                                                               \
 do {                                                                             \
  if(!(cond)) {                                                                   \
   std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
   ++failures;                                                                    \
  }                                                                               \
 } while(0)

static void test_xorshift() {
 ahc::Xorshift64 a(42), b(42);
 for(int i = 0; i < 100; i++) CHECK(a.next() == b.next());
 ahc::Xorshift64 zero(0);  // seed 0 は 1 に置き換わり、0 だけが続くことはない
 CHECK(zero.next() != 0);

 ahc::Xorshift64 r(1);
 for(uint32_t n : {1u, 2u, 3u, 7u, 1000u, 1u << 31}) {
  for(int i = 0; i < 10000; i++) CHECK(r.randu(n) < n);
 }
 bool lo = false, hi = false;
 for(int i = 0; i < 10000; i++) {
  int v = r.randint(-3, 3);
  CHECK(-3 <= v && v <= 3);
  lo |= v == -3;
  hi |= v == 3;
 }
 CHECK(lo && hi);
 for(int i = 0; i < 10000; i++) {
  double f = r.randf();
  CHECK(0.0 <= f && f < 1.0);
 }
 int cnt[10] = {};
 for(int i = 0; i < 100000; i++) cnt[r.randu(10)]++;
 for(int c : cnt) CHECK(9500 < c && c < 10500);  // 偏りの大まかな確かめ (期待値 10000)

 for(int i = 0; i < 10000; i++) {
  int x = ahc::rng(7);  // 共通の乱数。rng(n) は [0, n)
  CHECK(0 <= x && x < 7);
 }
 CHECK(ahc::timer.ms() >= 0);

 std::vector<int> v(50);
 std::iota(v.begin(), v.end(), 0);
 r.shuffle(v);
 std::vector<int> s = v;
 std::sort(s.begin(), s.end());
 for(int i = 0; i < 50; i++) CHECK(s[i] == i);
}

static void test_budget_steps() {
 setenv("AHC_STEPS", "1234", 1);
 ahc::Budget b(1e9);
 unsetenv("AHC_STEPS");
 CHECK(b.fixed());
 long long n = 0;
 double last = 0;
 while(b.step()) {
  double p = b.progress();
  CHECK(last <= p && p <= 1.0);
  last = p;
  ++n;
 }
 CHECK(n == 1234);
 CHECK(b.steps == 1234);
 CHECK(b.progress() == 1.0);
 CHECK(!b.step());  // 打ち切った後は false のまま
}

static void test_budget_time() {
 unsetenv("AHC_STEPS");
 ahc::Timer t;  // Budget より先に測り始める
 ahc::Budget b(30.0);
 CHECK(!b.fixed());
 double last = 0;
 while(b.step()) {
  double p = b.progress();
  CHECK(last <= p && p <= 1.0);
  last = p;
 }
 double ms = t.ms();
 CHECK(ms >= 30.0);
 CHECK(ms < 30.0 + 200.0);  // 共有の CI でも止まることだけを見る
 CHECK(b.steps > 0);
}

static void test_report() {
 std::ostringstream os;
 auto* old = std::cerr.rdbuf(os.rdbuf());
 ahc::report("iters", 42);
 ahc::report("ratio", 0.5);
 std::cerr.rdbuf(old);
 CHECK(os.str() == "[DATA] iters = 42\n[DATA] ratio = 0.5\n");
}

int main() {
 test_xorshift();
 test_budget_steps();
 test_budget_time();
 test_report();
 if(failures) {
  std::fprintf(stderr, "core_test: %d failure(s)\n", failures);
  return 1;
 }
 std::printf("core_test: ok\n");
}
