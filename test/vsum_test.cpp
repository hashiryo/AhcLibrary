// ahc/vsum.hpp のテスト。test/run.sh が -DLOCAL を付けて組む。
#include "ahc/vsum.hpp"

#include <cmath>
#include <cstdio>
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

int main() {
 CHECK(ahc::vsum(0, [](int) { return 1.f; }) == 0);
 for(int n : {32, 64, 448, 3200}) {
  // 0 から n - 1 を 1 回ずつ使う (整数なので誤差は出ない)
  CHECK(ahc::vsum(n, [](int i) { return (float)i; }) == (float)(n * (n - 1) / 2));
  std::vector<float> a(n), b(n);
  double naive = 0;
  for(int i = 0; i < n; i++) a[i] = ahc::rng.randf() - .5, b[i] = ahc::rng.randf(), naive += (double)a[i] * b[i];
  CHECK(std::abs(ahc::vsum(n, [&](int i) { return a[i] * b[i]; }) - naive) < 1e-3);
 }
 if(failures) {
  std::fprintf(stderr, "vsum_test: %d failure(s)\n", failures);
  return 1;
 }
 std::printf("vsum_test: ok\n");
}
