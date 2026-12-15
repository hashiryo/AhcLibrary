// ahc/aligned_choice.hpp のテスト: 選ぶのは集合の要素か、ほぼ一様か、似た集合から同じ要素を選びやすいか。
#include "ahc/aligned_choice.hpp"

#include <cstdio>

#include "ahc/core.hpp"

using ahc::b128::u128;

static int failures = 0;
#define CHECK(cond)                                                               \
 do {                                                                             \
  if(!(cond)) {                                                                   \
   std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
   ++failures;                                                                    \
  }                                                                               \
 } while(0)

static u128 random_set(ahc::Xorshift64& rng, int size, int universe) {
 u128 b = 0;
 while(ahc::b128::count(b) < size) b |= ahc::b128::bit(int(rng.randu(universe)));
 return b;
}

int main() {
 const ahc::AlignedChooser chooser;
 ahc::Xorshift64 rng(5);

 // 選ぶのは集合の要素で、同じ (集合, 乱数) なら同じ要素
 for(int t = 0; t < 20000; t++) {
  u128 b = random_set(rng, int(rng.randint(1, 40)), 100);
  uint32_t r = uint32_t(rng.next());
  int x = chooser.choose(b, r);
  CHECK(0 <= x && x < 128 && ((b >> x) & 1));
  CHECK(chooser.choose(b, r) == x);
 }

 // 乱数を変えたときの選ばれ方は、ほぼ一様 (10 要素に 20 万回で、期待値 2 万回から 10% 以内)
 {
  u128 b = random_set(rng, 10, 100);
  int cnt[128] = {};
  for(int t = 0; t < 200000; t++) cnt[chooser.choose(b, uint32_t(rng.next()))]++;
  ahc::b128::each(b, [&](int i) { CHECK(18000 < cnt[i] && cnt[i] < 22000); });
 }

 // 1 要素だけ違う集合から同じ乱数で選んだとき、同じ要素になる割合が、素直な一様選択より高い
 {
  int aligned = 0, plain = 0, trials = 0;
  for(int t = 0; t < 2000; t++) {
   u128 b1 = random_set(rng, int(rng.randint(5, 30)), 100);
   int extra;
   do extra = int(rng.randu(100));
   while((b1 >> extra) & 1);
   u128 b2 = b1 | ahc::b128::bit(extra);
   for(int k = 0; k < 50; k++, trials++) {
    uint32_t r = uint32_t(rng.next());
    aligned += chooser.choose(b1, r) == chooser.choose(b2, r);
    plain += ahc::b128::random(b1, r) == ahc::b128::random(b2, r);
   }
  }
  double a = double(aligned) / trials, p = double(plain) / trials;
  std::printf("aligned_choice_test: 1 要素だけ違う集合で同じ要素を選ぶ割合 aligned %.3f / plain %.3f\n", a, p);
  CHECK(a > p + 0.1);
 }

 if(failures) {
  std::fprintf(stderr, "aligned_choice_test: %d failure(s)\n", failures);
  return 1;
 }
 std::printf("aligned_choice_test: ok\n");
}
