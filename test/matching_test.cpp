// ahc/matching.hpp のテスト。小さな場合を全部試す方法と、値を比べる。test/run.sh が -DLOCAL を付けて組む。
#include "ahc/matching.hpp"

#include <algorithm>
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

// 頂点の部分集合ごとに、中で作れる組の重みの合計の最大を全部求める
static long long best(int n, const std::vector<long long>& w) {
 std::vector<long long> f(1 << n);
 for(int s = 1; s < (1 << n); s++) {
  int a = __builtin_ctz(s);
  f[s] = f[s & (s - 1)];  // a は相手なし
  for(int b = a + 1; b < n; b++)
   if((s >> b & 1) && w[a * n + b] > 0) f[s] = std::max(f[s], w[a * n + b] + f[s ^ (1 << a) ^ (1 << b)]);
 }
 return f[(1 << n) - 1];
}
static long long total(int n, const std::vector<long long>& w, const std::vector<int>& mate) {
 long long t = 0;
 for(int a = 0; a < n; a++) {
  int b = mate[a];
  if(b < 0) continue;
  CHECK(mate[b] == a && a != b && w[a * n + b] > 0);
  if(a < b) t += w[a * n + b];
 }
 return t;
}

static void testGeneral() {
 ahc::Xorshift64 rng(1);
 for(int it = 0; it < 20000; it++) {
  int n = rng.randint(1, 11);
  int density = rng.randint(1, 100), top = it % 3 == 0 ? 3 : it % 3 == 1 ? 1000 : 1000000;
  std::vector<long long> w(n * n), unit(n * n);
  std::vector<std::array<int, 3>> edges;
  std::vector<std::pair<int, int>> pairs;
  for(int a = 0; a < n; a++)
   for(int b = a + 1; b < n; b++) {
    if(rng(100) >= density) continue;
    int x = rng.randint(1, top);
    w[a * n + b] = w[b * n + a] = x;
    unit[a * n + b] = unit[b * n + a] = 1;
    edges.push_back({a, b, x});
    pairs.push_back({b, a});
   }
  CHECK(total(n, w, ahc::maxWeightMatching(n, edges)) == best(n, w));
  CHECK(total(n, unit, ahc::maxMatching(n, pairs)) == best(n, unit));
 }
}

// 大きめのグラフで、組の数を先に最大にする使い方 (全部の辺に同じ大きな値を足す) が、組の数だけの方法と合う
static void testLarge() {
 ahc::Xorshift64 rng(2);
 for(int it = 0; it < 30; it++) {
  int n = rng.randint(100, 300), m = rng.randint(n / 2, 4 * n);
  std::vector<long long> w(n * n);
  std::vector<std::array<int, 3>> edges;
  std::vector<std::pair<int, int>> pairs;
  for(int i = 0; i < m; i++) {
   int a = rng(n), b = rng(n);
   if(a == b || w[a * n + b]) continue;
   int x = 1000000 + rng(100);
   w[a * n + b] = w[b * n + a] = x;
   edges.push_back({a, b, x});
   pairs.push_back({a, b});
  }
  auto mate = ahc::maxWeightMatching(n, edges);
  auto plain = ahc::maxMatching(n, pairs);
  total(n, w, mate);
  CHECK(std::count(mate.begin(), mate.end(), -1) == std::count(plain.begin(), plain.end(), -1));
 }
}

static void testAssignment() {
 ahc::Xorshift64 rng(3);
 for(int it = 0; it < 6000; it++) {
  int m = rng.randint(1, 9), n = rng.randint(1, m);
  std::vector<long long> cost(n * m);
  int low = it % 3 == 2 ? 0 : -50, high = it % 3 == 0 ? 50 : it % 3 == 1 ? 1000000 : 2;  // 値の種類が少ないと同点だらけになる
  for(auto& c : cost) c = rng.randint(low, high);
  std::vector<int> order(m);
  for(int j = 0; j < m; j++) order[j] = j;
  long long want = 1LL << 60;
  do {
   long long t = 0;
   for(int i = 0; i < n; i++) t += cost[i * m + order[i]];
   want = std::min(want, t);
  } while(std::next_permutation(order.begin(), order.end()));
  auto col = ahc::assignment(n, m, cost);
  long long got = 0;
  std::vector<int> used(m);
  for(int i = 0; i < n; i++) {
   CHECK(col[i] >= 0 && col[i] < m && !used[col[i]]++);
   got += cost[i * m + col[i]];
  }
  CHECK(got == want);
 }
}

// 少しずつ書き換える正方行列を、price を引き継いで解いても、初めから解いた値と同じになる
static void testWarm() {
 ahc::Xorshift64 rng(4);
 for(int it = 0; it < 300; it++) {
  int n = rng.randint(1, 30), top = it % 2 ? 5 : 1000;
  std::vector<long long> cost(n * n), price;
  for(auto& c : cost) c = rng.randint(0, top);
  for(int step = 0; step < 30; step++) {
   for(int k = 0; k <= n / 4; k++) cost[rng(n * n)] = rng.randint(0, top);
   auto a = ahc::assignment(n, n, cost, &price), b = ahc::assignment(n, n, cost);
   long long x = 0, y = 0;
   std::vector<int> used(n);
   for(int i = 0; i < n; i++) {
    CHECK(a[i] >= 0 && a[i] < n && !used[a[i]]++);
    x += cost[i * n + a[i]], y += cost[i * n + b[i]];
   }
   CHECK(x == y);
  }
 }
}

int main() {
 testWarm();
 testGeneral();
 testLarge();
 testAssignment();
 if(failures) return 1;
 std::puts("matching: ok");
 return 0;
}
