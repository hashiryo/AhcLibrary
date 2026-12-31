#pragma once

// マッチング: 割り当て (ハンガリアン法)、一般グラフの最大マッチング、一般グラフの最大重みマッチング (花の収縮)。
//
//   std::vector<int> col = ahc::assignment(n, m, cost);          // n 行を別々の列へ (n <= m)。cost[i*m+j] の合計が最小
//   std::vector<T> price; ... ahc::assignment(n, n, cost, &price);  // 似た正方行列を続けて解くときは、price を引き継ぐと速い
//   std::vector<int> mate = ahc::maxMatching(n, edges);          // 辺 (u, v) の中から組の数が最大。相手がいなければ -1
//   std::vector<int> mate = ahc::maxWeightMatching(n, edges);    // 辺 {u, v, w} (w > 0) の中から重みの合計が最大
//
// 最大重みは組の数を問わない。組の数を先に最大にしたいときは、全部の辺の重みに同じ大きな値を足す。
// 計算量は割り当てが O(n m^2)、ほかの 2 つが O(n^3)。重みは 2 倍しても int に収まる大きさにする。

#include <algorithm>
#include <array>
#include <deque>
#include <limits>
#include <utility>
#include <vector>

namespace ahc {

template <class T>
std::vector<int> assignment(int n, int m, const std::vector<T>& cost, std::vector<T>* price = nullptr) {
 // 余りの費用 cost - u - v は 0 以上で、割り当てた所は 0。列の v は 0 以下で、空いた列は 0 のまま (長方形でも最適になる)。
 // 正方形なら全部の列が埋まるので、v はどんな値から始めてもよい
 std::vector<T> u(n), v(m, 0), dist(m);
 if(price && n == m && (int)price->size() == m) v = *price;
 std::vector<int> col(n, -1), row(m, -1), from(m), rest(m), done;
 for(int i = 0; i < n; i++) {  // 行の最小値を引き、その値の列が空いていれば先に割り当てる (多くの行はこれで決まる)
  const T* c = cost.data() + (std::size_t)i * m;
  u[i] = c[0] - v[0];
  for(int j = 1; j < m; j++) u[i] = std::min(u[i], c[j] - v[j]);
  for(int j = 0; j < m; j++)
   if(row[j] < 0 && c[j] - v[j] == u[i]) {
    row[j] = i, col[i] = j;
    break;
   }
 }
 for(int s = 0; s < n; s++) {  // 残りの行は、余りの費用のダイクストラで空いた列までの最短路を伸ばす
  if(col[s] >= 0) continue;
  const T* first = cost.data() + (std::size_t)s * m;
  for(int j = 0; j < m; j++) dist[j] = first[j] - u[s] - v[j], from[j] = s, rest[j] = j;
  done.clear();
  int size = m, found = -1;
  T low = 0;
  while(found < 0) {
   int at = 0;
   low = dist[rest[0]];
   for(int k = 1; k < size; k++) {
    int j = rest[k];
    if(dist[j] < low || (dist[j] == low && row[j] < 0)) low = dist[j], at = k;  // 同点なら空いた列を選んで早く終える
   }
   int j = rest[at];
   if(row[j] < 0) {
    found = j;
    break;
   }
   rest[at] = rest[--size], done.push_back(j);
   int i = row[j];
   const T* c = cost.data() + (std::size_t)i * m;
   T base = low - u[i];
   for(int k = 0; k < size; k++) {
    int to = rest[k];
    T d = base + c[to] - v[to];
    if(d < dist[to]) dist[to] = d, from[to] = i;
   }
  }
  u[s] += low;
  for(int j : done) {
   T diff = low - dist[j];
   v[j] -= diff, u[row[j]] += diff;
  }
  for(int j = found;;) {  // 路に沿って割り当てを入れ替える
   int i = from[j];
   row[j] = i;
   std::swap(col[i], j);
   if(i == s) break;
  }
 }
 if(price) *price = v;
 return col;
}

inline std::vector<int> maxMatching(int n, const std::vector<std::pair<int, int>>& edges) {
 std::vector<int> head(n, -1), next, to;
 for(auto [a, b] : edges) {
  if(a == b) continue;
  to.push_back(b), next.push_back(head[a]), head[a] = (int)to.size() - 1;
  to.push_back(a), next.push_back(head[b]), head[b] = (int)to.size() - 1;
 }
 std::vector<int> mate(n, -1), par(n), base(n), que, mark(n);
 std::vector<char> outer(n), inside(n);
 for(auto [a, b] : edges)  // 先に貪欲に組にする
  if(a != b && mate[a] < 0 && mate[b] < 0) mate[a] = b, mate[b] = a;
 int stamp = 0;
 auto lca = [&](int a, int b) {
  ++stamp;
  for(;;) {
   a = base[a], mark[a] = stamp;
   if(mate[a] < 0) break;
   a = par[mate[a]];
  }
  for(;;) {
   b = base[b];
   if(mark[b] == stamp) return b;
   b = par[mate[b]];
  }
 };
 auto shrink = [&](int v, int top, int child) {
  while(base[v] != top) {
   inside[base[v]] = inside[base[mate[v]]] = 1;
   par[v] = child, child = mate[v], v = par[mate[v]];
  }
 };
 auto augmentFrom = [&](int root) {
  std::fill(outer.begin(), outer.end(), 0);
  std::fill(par.begin(), par.end(), -1);
  for(int i = 0; i < n; i++) base[i] = i;
  que.assign(1, root), outer[root] = 1;
  for(std::size_t h = 0; h < que.size(); h++) {
   int v = que[h];
   for(int e = head[v]; e >= 0; e = next[e]) {
    int w = to[e];
    if(base[v] == base[w] || mate[v] == w) continue;
    if(w == root || (mate[w] >= 0 && par[mate[w]] >= 0)) {  // 奇数の輪を 1 点に縮める
     int top = lca(v, w);
     std::fill(inside.begin(), inside.end(), 0);
     shrink(v, top, w), shrink(w, top, v);
     for(int i = 0; i < n; i++) {
      if(!inside[base[i]]) continue;
      base[i] = top;
      if(!outer[i]) outer[i] = 1, que.push_back(i);
     }
    } else if(par[w] < 0) {
     par[w] = v;
     if(mate[w] < 0) {  // 増加路が見つかった
      for(int x = w; x >= 0;) {
       int p = par[x], next_x = mate[p];
       mate[x] = p, mate[p] = x, x = next_x;
      }
      return;
     }
     outer[mate[w]] = 1, que.push_back(mate[w]);
    }
   }
  }
 };
 for(int i = 0; i < n; i++)
  if(mate[i] < 0) augmentFrom(i);
 return mate;
}

namespace detail {

// 双対変数を持つ最大重みマッチング。頂点は 1 始まりで、n より後ろの番号は縮めた花。
struct WeightedBlossom {
 struct Edge {
  int u, v, w;
 };
 int n, size, width;
 std::vector<Edge> g;                  // g[a * width + b]: 花 (か頂点) a と b を結ぶいちばん良い辺
 std::vector<long long> lab;           // 双対変数 (頂点と花)
 std::vector<int> match, slack, st, par, side, seen, from;  // st: いま属している花、side: -1 未訪問、0 外側、1 内側
 std::vector<std::vector<int>> flower;  // 花の中の輪 (根から順)
 std::deque<int> que;
 int stamp = 0;

 explicit WeightedBlossom(int n) : n(n), size(n), width(2 * n + 1), g((std::size_t)width * width), lab(width), match(width), slack(width), st(width), par(width), side(width), seen(width), from((std::size_t)width * (n + 1)), flower(width) {
  for(int a = 0; a < width; a++)
   for(int b = 0; b < width; b++) edge(a, b) = {a, b, 0};
  for(int u = 1; u <= n; u++) st[u] = u, from[(std::size_t)u * (n + 1) + u] = u;
 }
 Edge& edge(int a, int b) { return g[(std::size_t)a * width + b]; }
 int& origin(int b, int x) { return from[(std::size_t)b * (n + 1) + x]; }  // 花 b の中で、頂点 x を含む子
 long long gap(const Edge& e) { return lab[e.u] + lab[e.v] - 2LL * edge(e.u, e.v).w; }
 void updateSlack(int u, int x) {
  if(!slack[x] || gap(edge(u, x)) < gap(edge(slack[x], x))) slack[x] = u;
 }
 void setSlack(int x) {
  slack[x] = 0;
  for(int u = 1; u <= n; u++)
   if(edge(u, x).w > 0 && st[u] != x && side[st[u]] == 0) updateSlack(u, x);
 }
 void push(int x) {
  if(x <= n)
   que.push_back(x);
  else
   for(int y : flower[x]) push(y);
 }
 void setTop(int x, int b) {
  st[x] = b;
  if(x > n)
   for(int y : flower[x]) setTop(y, b);
 }
 // 子 c まで偶数本でたどれる向きに輪をそろえて、c の位置を返す
 int evenPosition(int b, int c) {
  auto& f = flower[b];
  int at = (int)(std::find(f.begin(), f.end(), c) - f.begin());
  if(at % 2 == 0) return at;
  std::reverse(f.begin() + 1, f.end());
  return (int)f.size() - at;
 }
 void setMatch(int u, int v) {
  Edge e = edge(u, v);
  match[u] = e.v;
  if(u <= n) return;
  int c = origin(u, e.u), at = evenPosition(u, c);
  for(int i = 0; i < at; i++) setMatch(flower[u][i], flower[u][i ^ 1]);
  setMatch(c, v);
  std::rotate(flower[u].begin(), flower[u].begin() + at, flower[u].end());
 }
 void augment(int u, int v) {
  for(;;) {
   int next = st[match[u]];
   setMatch(u, v);
   if(!next) return;
   setMatch(next, st[par[next]]);
   u = st[par[next]], v = next;
  }
 }
 int commonAncestor(int u, int v) {
  for(++stamp; u || v; std::swap(u, v)) {
   if(!u) continue;
   if(seen[u] == stamp) return u;
   seen[u] = stamp;
   u = st[match[u]];
   if(u) u = st[par[u]];
  }
  return 0;
 }
 void makeFlower(int u, int top, int v) {
  int b = n + 1;
  while(b <= size && st[b]) ++b;
  if(b > size) ++size;
  lab[b] = 0, side[b] = 0, match[b] = match[top];
  auto& f = flower[b];
  f.assign(1, top);
  auto walk = [&](int x) {
   while(x != top) {
    int y = st[match[x]];
    f.push_back(x), f.push_back(y), push(y);
    x = st[par[y]];
   }
  };
  walk(u);
  std::reverse(f.begin() + 1, f.end());
  walk(v);
  setTop(b, b);
  for(int x = 1; x <= size; x++) edge(b, x).w = edge(x, b).w = 0;
  for(int x = 1; x <= n; x++) origin(b, x) = 0;
  for(int c : f) {
   for(int x = 1; x <= size; x++)
    if(!edge(b, x).w || gap(edge(c, x)) < gap(edge(b, x))) edge(b, x) = edge(c, x), edge(x, b) = edge(x, c);
   for(int x = 1; x <= n; x++)
    if(origin(c, x)) origin(b, x) = c;
  }
  setSlack(b);
 }
 void openFlower(int b) {
  auto& f = flower[b];
  for(int x : f) setTop(x, x);
  int c = origin(b, edge(b, par[b]).u), at = evenPosition(b, c);
  for(int i = 0; i < at; i += 2) {
   int a = f[i], d = f[i + 1];
   par[a] = edge(d, a).u, side[a] = 1, side[d] = 0, slack[a] = 0;
   setSlack(d), push(d);
  }
  side[c] = 1, par[c] = par[b];
  for(std::size_t i = at + 1; i < f.size(); i++) side[f[i]] = -1, setSlack(f[i]);
  st[b] = 0;
 }
 // 余りが 0 の辺を使う。増加路ができたら true
 bool use(const Edge& e) {
  int u = st[e.u], v = st[e.v];
  if(side[v] == -1) {
   par[v] = e.u, side[v] = 1;
   int w = st[match[v]];
   slack[v] = slack[w] = 0, side[w] = 0;
   push(w);
  } else if(side[v] == 0) {
   int top = commonAncestor(u, v);
   if(!top) {
    augment(u, v), augment(v, u);
    return true;
   }
   makeFlower(u, top, v);
  }
  return false;
 }
 // 増加路を 1 本伸ばす。これ以上重みが増えないときは false
 bool grow() {
  std::fill(side.begin(), side.end(), -1);
  std::fill(slack.begin(), slack.end(), 0);
  que.clear();
  for(int x = 1; x <= size; x++)
   if(st[x] == x && !match[x]) par[x] = 0, side[x] = 0, push(x);
  if(que.empty()) return false;
  for(;;) {
   while(!que.empty()) {
    int u = que.front();
    que.pop_front();
    if(side[st[u]] == 1) continue;
    for(int v = 1; v <= n; v++) {
     if(edge(u, v).w <= 0 || st[u] == st[v]) continue;
     if(gap(edge(u, v)) == 0) {
      if(use(edge(u, v))) return true;
     } else {
      updateSlack(u, st[v]);
     }
    }
   }
   long long d = std::numeric_limits<long long>::max() / 4;  // 縛りが無いときも lab に足せる大きさ
   for(int b = n + 1; b <= size; b++)
    if(st[b] == b && side[b] == 1) d = std::min(d, lab[b] / 2);
   for(int x = 1; x <= size; x++) {
    if(st[x] != x || !slack[x]) continue;
    if(side[x] == -1) d = std::min(d, gap(edge(slack[x], x)));
    if(side[x] == 0) d = std::min(d, gap(edge(slack[x], x)) / 2);
   }
   for(int u = 1; u <= n; u++) {
    if(side[st[u]] == 0) {
     if(lab[u] <= d) return false;
     lab[u] -= d;
    } else if(side[st[u]] == 1) {
     lab[u] += d;
    }
   }
   for(int b = n + 1; b <= size; b++) {
    if(st[b] != b) continue;
    if(side[b] == 0) lab[b] += 2 * d;
    if(side[b] == 1) lab[b] -= 2 * d;
   }
   que.clear();
   for(int x = 1; x <= size; x++)
    if(st[x] == x && slack[x] && st[slack[x]] != x && gap(edge(slack[x], x)) == 0)
     if(use(edge(slack[x], x))) return true;
   for(int b = n + 1; b <= size; b++)
    if(st[b] == b && side[b] == 1 && lab[b] == 0) openFlower(b);
  }
 }
};

}  // namespace detail

inline std::vector<int> maxWeightMatching(int n, const std::vector<std::array<int, 3>>& edges) {
 detail::WeightedBlossom s(n);
 int top = 0;
 for(auto [a, b, w] : edges) {
  if(a == b || w <= 0 || w <= s.edge(a + 1, b + 1).w) continue;
  s.edge(a + 1, b + 1).w = s.edge(b + 1, a + 1).w = w;
  top = std::max(top, w);
 }
 for(int u = 1; u <= n; u++) s.lab[u] = top;
 while(s.grow()) {
 }
 std::vector<int> mate(n, -1);
 for(int u = 1; u <= n; u++)
  if(s.match[u]) mate[u - 1] = s.match[u] - 1;
 return mate;
}

}  // namespace ahc
