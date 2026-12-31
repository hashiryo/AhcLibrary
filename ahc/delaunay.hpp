#pragma once

// 平面の点の Delaunay 三角形分割 (点を 1 つずつ足す Bowyer-Watson 法、O(n^2))。
//
//   std::vector<std::array<int, 3>> tri = ahc::delaunay(points);  // points[i] = {x, y}。三角形は反時計回りの番号の組
//
// 座標は整数で、絶対値は 100 万まで。外接円の内側かの判定は __int128 で正確に行う。同じ点が 2 つあってはいけない。
// 一直線に並んだ点だけのときは、三角形が無いので空を返す。

#include <array>
#include <utility>
#include <vector>

namespace ahc {

inline std::vector<std::array<int, 3>> delaunay(const std::vector<std::array<long long, 2>>& points) {
 const int n = points.size();
 // 全部の点を含む大きな三角形の 3 頂点を n, n+1, n+2 に置き、最後にそれを使う三角形を捨てる
 constexpr long long BIG = 400000000;
 std::vector<std::array<long long, 2>> p = points;
 p.push_back({-BIG, -BIG});
 p.push_back({BIG, -BIG});
 p.push_back({0, BIG});
 std::vector<std::array<int, 3>> tri{{n, n + 1, n + 2}};
 // d が反時計回りの三角形 abc の外接円の内側にあるか
 auto inside = [&](int a, int b, int c, int d) {
  long long ax = p[a][0] - p[d][0], ay = p[a][1] - p[d][1];
  long long bx = p[b][0] - p[d][0], by = p[b][1] - p[d][1];
  long long cx = p[c][0] - p[d][0], cy = p[c][1] - p[d][1];
  __int128 det = (__int128)(ax * ax + ay * ay) * (bx * cy - by * cx) + (__int128)(bx * bx + by * by) * (cx * ay - cy * ax) + (__int128)(cx * cx + cy * cy) * (ax * by - ay * bx);
  return det > 0;
 };
 std::vector<std::pair<int, int>> edges;
 for(int i = 0; i < n; i++) {
  // 外接円に p[i] を含む三角形を消し、消した穴の縁と p[i] を結ぶ
  edges.clear();
  std::size_t keep = 0;
  for(const auto& t : tri) {
   if(inside(t[0], t[1], t[2], i))
    for(int k = 0; k < 3; k++) edges.push_back({t[k], t[(k + 1) % 3]});
   else
    tri[keep++] = t;
  }
  tri.resize(keep);
  for(auto [a, b] : edges) {
   bool shared = false;
   for(auto [c, d] : edges) shared |= a == d && b == c;
   if(!shared) tri.push_back({a, b, i});
  }
 }
 std::size_t keep = 0;
 for(const auto& t : tri)
  if(t[0] < n && t[1] < n && t[2] < n) tri[keep++] = t;
 tri.resize(keep);
 return tri;
}

}  // namespace ahc
