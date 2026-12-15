// ahc/b128.hpp を、1 ビットずつ見る素直な実装と照合する。
#include "ahc/b128.hpp"

#include <cstdio>
#include <vector>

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

static std::vector<int> bits_of(u128 b) {
 std::vector<int> v;
 for(int i = 0; i < 128; i++)
  if((b >> i) & 1) v.push_back(i);
 return v;
}

// いろいろな密度の集合を作る (空、全部、下半分だけ、上半分だけ、1 ビット、ランダム)
static std::vector<u128> samples() {
 ahc::Xorshift64 rng(7);
 std::vector<u128> v = {0, ~u128(0), ahc::b128::mask(64), ~ahc::b128::mask(64), ahc::b128::bit(0), ahc::b128::bit(63), ahc::b128::bit(64), ahc::b128::bit(127)};
 for(int t = 0; t < 2000; t++) {
  u128 b = 0;
  int density = rng.randint(1, 16);  // 1/16 から 16/16
  for(int i = 0; i < 128; i++)
   if(int(rng.randu(16)) < density) b |= ahc::b128::bit(i);
  v.push_back(b);
 }
 return v;
}

int main() {
 namespace b = ahc::b128;
 for(int n = 0; n <= 128; n++) CHECK(b::count(b::mask(n)) == n);
 ahc::Xorshift64 rng(11);
 for(u128 x : samples()) {
  std::vector<int> v = bits_of(x);
  CHECK(b::count(x) == int(v.size()));
  CHECK(b::lowest(x) == (v.empty() ? 128 : v[0]));
  for(int n = 0; n < int(v.size()); n++) CHECK(b::nth(x, n) == v[n]);
  if(!v.empty()) {
   for(int t = 0; t < 20; t++) {
    uint32_t r = uint32_t(rng.next());
    int k = int((uint64_t(r) * v.size()) >> 32);
    CHECK(b::random(x, r) == v[k]);
   }
   u128 y = x;
   int i = b::pop(y);
   CHECK(i == v[0]);
   CHECK(y == (x & ~b::bit(v[0])));
  }
  std::vector<int> seen;
  b::each(x, [&](int i) { seen.push_back(i); });
  CHECK(seen == v);
 }
 if(failures) {
  std::fprintf(stderr, "b128_test: %d failure(s)\n", failures);
  return 1;
 }
 std::printf("b128_test: ok\n");
}
