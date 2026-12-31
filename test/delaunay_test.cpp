// ahc/delaunay.hpp のテスト。三角形が反時計回りで、外接円の内側に点が無く、面積の合計が凸包と同じことを確かめる。test/run.sh が -DLOCAL を付けて組む。
#include "ahc/delaunay.hpp"

#include <algorithm>
#include <cstdio>
#include <set>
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

using P = std::array<long long, 2>;
static long long cross(const P& o, const P& a, const P& b) { return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0]); }
static long long hullArea2(std::vector<P> p) {  // 凸包の面積の 2 倍
 std::sort(p.begin(), p.end());
 std::vector<P> h;
 for(int pass = 0; pass < 2; pass++) {
  std::size_t base = h.size();
  for(const P& q : p) {
   while(h.size() >= base + 2 && cross(h[h.size() - 2], h.back(), q) <= 0) h.pop_back();
   h.push_back(q);
  }
  h.pop_back();
  std::reverse(p.begin(), p.end());
 }
 long long area = 0;
 for(std::size_t i = 0; i < h.size(); i++) area += cross({0, 0}, h[i], h[(i + 1) % h.size()]);
 return area;
}
// d が反時計回りの三角形 abc の外接円の内側にあるか (点を持ち上げた平面の上下で判定する)
static bool insideCircle(const P& a, const P& b, const P& c, const P& d) {
 __int128 m[3][3];
 const P* v[3] = {&a, &b, &c};
 for(int i = 0; i < 3; i++) {
  __int128 x = (*v[i])[0] - d[0], y = (*v[i])[1] - d[1];
  m[i][0] = x, m[i][1] = y, m[i][2] = x * x + y * y;
 }
 __int128 det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
 return det > 0;
}

static void check(const std::vector<P>& p) {
 auto tri = ahc::delaunay(p);
 long long area = 0;
 std::set<std::pair<int, int>> used;
 for(const auto& t : tri) {
  long long s = cross(p[t[0]], p[t[1]], p[t[2]]);
  CHECK(s > 0);
  area += s;
  for(int k = 0; k < 3; k++) CHECK(used.insert({t[k], t[(k + 1) % 3]}).second);  // 同じ向きの辺は 1 回だけ
  for(int i = 0; i < (int)p.size(); i++)
   if(i != t[0] && i != t[1] && i != t[2]) CHECK(!insideCircle(p[t[0]], p[t[1]], p[t[2]], p[i]));
 }
 CHECK(area == hullArea2(p));
}

int main() {
 ahc::Xorshift64 rng(5);
 for(int it = 0; it < 600; it++) {
  int n = rng.randint(3, it % 10 == 0 ? 200 : 30), top = it % 3 == 0 ? 8 : it % 3 == 1 ? 1000 : 10000;  // 狭いと一直線や同じ円が多い
  std::set<P> s;
  for(int i = 0; i < n; i++) s.insert({rng.randint(0, top), rng.randint(0, top)});
  std::vector<P> p(s.begin(), s.end());
  for(int i = (int)p.size() - 1; i > 0; i--) std::swap(p[i], p[rng(i + 1)]);
  if(p.size() >= 3 && hullArea2(p) > 0) check(p);
 }
 CHECK(ahc::delaunay({{0, 0}, {1, 1}, {2, 2}}).empty());
 if(failures) return 1;
 std::puts("delaunay: ok");
 return 0;
}
