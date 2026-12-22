// ahc/dsu.hpp のテスト。名札を付け替えるだけの素朴な方法と、答えを比べる。test/run.sh が -DLOCAL を付けて組む。
#include "ahc/dsu.hpp"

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

struct Naive {
 std::vector<int> name;
 explicit Naive(int n) : name(n) { std::iota(name.begin(), name.end(), 0); }
 bool join(int u, int v) {
  int a = name[u], b = name[v];
  std::replace(name.begin(), name.end(), a, b);
  return a != b;
 }
};

static bool agree(ahc::Dsu g, const Naive& t) {
 for(int u = 0; u < (int)t.name.size(); u++)
  for(int v = 0; v < u; v++)
   if((g.root(u) == g.root(v)) != (t.name[u] == t.name[v])) return false;
 return true;
}

int main() {
 ahc::Xorshift64 rng(1);
 for(int round = 0; round < 200; round++) {
  int n = 1 + rng(30);
  ahc::Dsu g(n);
  Naive t(n);
  bool same = true;
  for(int k = 0; k < 2 * n; k++) {
   int u = rng(n), v = rng(n);
   same &= g.join(u, v) == t.join(u, v);
  }
  CHECK(same);
  CHECK(agree(g, t));

  // 写しをつないでも、元は変わらない
  auto copy = g;
  for(int v = 1; v < n; v++) copy.join(0, v);
  CHECK(agree(g, t));

  // 一部の頂点を 1 人の組に戻して使い直す。前の回の親をたどった先が残っていても、その頂点どうしの答えは正しい
  std::vector<int> some;
  for(int v = 0; v < n; v++)
   if(rng(2)) some.push_back(v), g.up[v] = v;
  Naive fresh(n);
  same = true;
  for(int k = 0; k < 2 * (int)some.size(); k++) {
   int u = some[rng((int)some.size())], v = some[rng((int)some.size())];
   same &= g.join(u, v) == fresh.join(u, v);
  }
  for(int u : some)
   for(int v : some) same &= (g.root(u) == g.root(v)) == (fresh.name[u] == fresh.name[v]);
  CHECK(same);
 }
 if(failures) {
  std::fprintf(stderr, "dsu_test: %d failure(s)\n", failures);
  return 1;
 }
 std::printf("dsu_test: ok\n");
}
