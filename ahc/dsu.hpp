#pragma once

// 素集合 (Union-Find): 頂点を組にまとめていき、同じ組かどうかを調べる。
//
//   Dsu g(n);
//   if(g.join(u, v)) ...           // 別々の組だった u と v をつないだときだけ true
//   if(g.root(u) == g.root(v)) ... // 同じ組か
//
// 写しを取れば、今の状態から仮につないで試せる。
// 一部の頂点だけを繰り返し使うときは、使う頂点の up[v] を v に戻せば、全体を作り直さずに済む (戻さない頂点とはつながないこと)。

#include <numeric>
#include <vector>

namespace ahc {

struct Dsu {
 std::vector<int> up;  // 親。組の代表は自分自身
 explicit Dsu(int n) : up(n) { std::iota(up.begin(), up.end(), 0); }
 int root(int v) {
  while(up[v] != v) v = up[v] = up[up[v]];
  return v;
 }
 bool join(int u, int v) {
  u = root(u), v = root(v), up[u] = v;
  return u != v;
 }
};

}  // namespace ahc
