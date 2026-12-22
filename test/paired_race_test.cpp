// ahc/paired_race.hpp のテスト。test/run.sh が -DLOCAL を付けて組む。
#include "ahc/paired_race.hpp"

#include <cstdio>
#include <set>

static int failures = 0;
#define CHECK(cond)                                                               \
 do {                                                                             \
  if(!(cond)) {                                                                   \
   std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
   ++failures;                                                                    \
  }                                                                               \
 } while(0)

// 共通のばらつきが大きく、差が小さい候補から、少ない回数で一番よいものを選べるか
static void test_common_noise() {
 int right = 0, calls = 0;
 for(int t = 0; t < 200; t++) {
  int best = ahc::rng(5);
  int choice = ahc::paired_race(
      5, 1e9,
      [&](int a, uint64_t seed) {
       calls++;
       ahc::Xorshift64 r(seed);
       double common = 100 * r.randf();  // 候補に共通のばらつき。差の 100 倍ある
       for(int i = 0; i < a; i++) r.next();
       return common + r.randf() * 4 + (a == best);
      },
      4);
  right += choice == best;
 }
 CHECK(right >= 195);
 CHECK(calls < 200 * 5 * 600);
}

// いつも同じ値になる候補は 1 つだけ残して、時間を残して終わる
static void test_same() {
 int calls = 0;
 ahc::Timer timer;
 int choice = ahc::paired_race(3, 1e9, [&](int a, uint64_t seed) {
  calls++;
  return (double)(seed % 100) - (a == 1);
 });
 CHECK(choice != 1);
 CHECK(calls == 64 * 3);

 // 外し始めるまでの回数を変える
 calls = 0;
 choice = ahc::paired_race(2, 1e9, [&](int a, uint64_t) { return calls++, (double)a; }, 3, 16);
 CHECK(choice == 1);
 CHECK(calls == 16 * 2);
}

// 差がはっきりしなくても、進むほど残す候補を減らし、それでも一番よいものを選べるか
static void test_shrink() {
 setenv("AHC_STEPS", "60", 1);
 int right = 0, calls = 0;
 for(int t = 0; t < 100; t++) {
  int best = ahc::rng(64);
  int choice = ahc::paired_race(
      64, 1,
      [&](int a, uint64_t seed) {
       calls++;
       ahc::Xorshift64 r(seed * (2 * a + 1));
       return r.randf() * 4 + (a == best);
      },
      1e9);
  right += choice == best;
 }
 unsetenv("AHC_STEPS");
 CHECK(right >= 90);
 CHECK(calls < 100 * 64 * 60 / 3);
}

// 時間が無くても 1 回は試し、時間が来たら終わる。同じ回の候補には同じ seed が渡る
static void test_budget() {
 std::set<uint64_t> seeds;
 int calls = 0;
 auto noisy = [&](int a, uint64_t seed) {
  calls++;
  seeds.insert(seed);
  return a == 1 ? 1.0 : 0.0;
 };
 CHECK(ahc::paired_race(2, -1, noisy) == 1);
 CHECK(calls == 2 && seeds.size() == 1);
 ahc::Timer timer;
 ahc::paired_race(2, 20, [&](int a, uint64_t seed) { return ahc::Xorshift64(seed + a).randf(); }, 1e9);
 CHECK(timer.ms() >= 20);
}

int main() {
 test_common_noise();
 test_same();
 test_shrink();
 test_budget();
 if(failures) {
  std::fprintf(stderr, "paired_race_test: %d failure(s)\n", failures);
  return 1;
 }
 std::printf("paired_race_test: ok\n");
}
