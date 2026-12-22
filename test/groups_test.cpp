// ahc/groups.hpp のテスト。test/run.sh が -DLOCAL を付けて組む。
#include "ahc/groups.hpp"

#include <cmath>
#include <cstdio>
#include <set>
#include <vector>

static int failures = 0;
#define CHECK(cond)                                                               \
 do {                                                                             \
  if(!(cond)) {                                                                   \
   std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
   ++failures;                                                                    \
  }                                                                               \
 } while(0)

// std::set で素直に持ったものと、中身がいつも一致するか
static void test_move() {
 constexpr int N = 30, K = 5;
 ahc::Groups g(N, K);
 std::vector<std::set<int>> naive(K);
 std::vector<int> where(N, -1);
 for(int t = 0; t < 20000; t++) {
  int x = ahc::rng(N), to = ahc::rng(K);  // 同じグループへ移すこともある
  if(where[x] >= 0) naive[where[x]].erase(x);
  naive[where[x] = to].insert(x);
  g.move(x, to);
  if(t % 97) continue;
  for(int k = 0; k < K; k++) {
   CHECK(g.size(k) == (int)naive[k].size());
   CHECK(std::set<int>(g.members[k].begin(), g.members[k].end()) == naive[k]);
  }
  for(int i = 0; i < N; i++) {
   CHECK(g.group[i] == where[i]);
   if(where[i] >= 0) CHECK(g.members[where[i]][g.place[i]] == i);
  }
 }
}

static void test_pick() {
 ahc::Groups g(12, 2);
 for(int i = 0; i < 12; i++) g.move(i, i % 3 == 0);  // グループ 1 は 0, 3, 6, 9
 int n = 40000, count[12] = {};
 for(int i = 0; i < n; i++) count[g.pick(1)]++;
 for(int i = 0; i < 12; i++) {
  if(i % 3) CHECK(count[i] == 0);
  else CHECK(std::abs(count[i] - n / 4) < 5 * std::sqrt(n * 0.25 * 0.75));
 }
}

int main() {
 test_move();
 test_pick();
 if(failures) {
  std::fprintf(stderr, "groups_test: %d failure(s)\n", failures);
  return 1;
 }
 std::printf("groups_test: ok\n");
}
