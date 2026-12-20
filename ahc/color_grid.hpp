#pragma once

// 色を塗ったグリッドで、色どうしの接触数・隣接関係の違反数・色ごとのマス一覧を差分で持つ部品。
// 外周 1 マスを色 0 の枠として持ち、色 0 は枠を通じてつながる色として扱う。
// マスを隣の色に塗り替える局所探索 (焼きなましなど) で、合法性の判定を O(1) で行うための土台。
//
// 使い方:
//   ahc::ColorGrid<50, 101> grid;   // 内側 N×N、色は 0..MAXC-1 (0 は枠の色)
//   grid.clear();
//   grid.put(i, j, color);          // 内側のマス (i,j) に色を置く
//   grid.buildAllowed();            // 今の盤面から、隣り合ってよい色の組 allowed を作る
//   grid.rebuild();                 // 接触数・違反数・一覧を数え直す
//   bool ok = grid.canRemove(p);    // p の色を 0 にしてもその色が連結のままか
//   grid.paint(p, b);               // p を色 b に塗る (元に戻すのも同じ呼び方)

#include <algorithm>
#include <array>
#include <bitset>
#include <cstring>
#include <vector>

namespace ahc {

template <int N, int MAXC>
struct ColorGrid {
 static constexpr int W = N + 2;
 static constexpr int SZ = W * W;
 static constexpr int DIR[4] = {-W, 1, W, -1};

 int g[SZ];
 unsigned char allowed[MAXC][MAXC];
 int contact[MAXC][MAXC];  // contact[a][b] は a < b のときだけ使う (a と b の隣接する辺の数)
 int hcontact[MAXC][MAXC];  // hcontact[a][b] は a < b のときだけ使う (contact のうち左右に隣り合う辺の数)
 bool inside[SZ];

 int area = 0;  // 色 0 でない内側のマスの数
 int bad = 0;   // 隣接関係が元の地図と食い違う色の組の数
 int occ[SZ];   // 色 0 でない内側のマスの一覧
 int occPos[SZ];
 int occN = 0;

 // 隣接関係の違反になっている色の組 (min*MAXC+max)
 int violList[256];
 int violN = 0;

 // 色ごとのマスの一覧 (色 0 は持たない)
 std::vector<int> cells[MAXC];
 int colorPos[SZ];

 int mark[SZ];
 int markSerial = 0;

 ColorGrid() { init(); }

 void init() {
  std::memset(g, 0, sizeof(g));
  std::memset(contact, 0, sizeof(contact));
  std::memset(hcontact, 0, sizeof(hcontact));
  std::memset(mark, 0, sizeof(mark));
  for(int i = 0; i < W; i++)
   for(int j = 0; j < W; j++) inside[i * W + j] = (i >= 1 && i <= N && j >= 1 && j <= N);
 }

 void clear() {
  std::memset(g, 0, sizeof(g));
  std::memset(contact, 0, sizeof(contact));
  std::memset(hcontact, 0, sizeof(hcontact));
  for(int c = 0; c < MAXC; c++) cells[c].clear();
  area = bad = 0;
  occN = 0;
  violN = 0;
 }

 // 内側のマス (i,j) に色を置く (i,j は 0..N-1)。
 void put(int i, int j, int color) { g[(i + 1) * W + (j + 1)] = color; }

 int& ct(int a, int b) {
  if(a > b) std::swap(a, b);
  return contact[a][b];
 }
 int ctVal(int a, int b) const {
  if(a > b) std::swap(a, b);
  return contact[a][b];
 }
 int& hct(int a, int b) {
  if(a > b) std::swap(a, b);
  return hcontact[a][b];
 }
 int hctVal(int a, int b) const {
  if(a > b) std::swap(a, b);
  return hcontact[a][b];
 }
 int pairBad(int a, int b) const {
  if(a == b) return 0;
  bool present = ctVal(a, b) > 0;
  bool req = allowed[a][b];
  return present == req ? 0 : 1;
 }
 void addViol(int code) {
  if(violN < 256) violList[violN++] = code;
 }
 void removeViol(int code) {
  for(int i = 0; i < violN; i++) {
   if(violList[i] == code) {
    violList[i] = violList[--violN];
    return;
   }
  }
 }
 void changeContact(int a, int b, int delta, bool horizontal) {
  if(a == b) return;
  int before = pairBad(a, b);
  ct(a, b) += delta;
  if(horizontal) hct(a, b) += delta;
  int after = pairBad(a, b);
  bad += after - before;
  if(before != after) {
   int code = std::min(a, b) * MAXC + std::max(a, b);
   if(after)
    addViol(code);
   else
    removeViol(code);
  }
 }

 // 今の g から allowed を作る (同じ色どうしも allowed)。
 void buildAllowed() {
  std::memset(allowed, 0, sizeof(allowed));
  for(int a = 0; a < MAXC; a++) allowed[a][a] = 1;
  for(int i = 0; i < W; i++) {
   for(int j = 0; j < W; j++) {
    int p = i * W + j;
    if(j + 1 < W) allowed[g[p]][g[p + 1]] = allowed[g[p + 1]][g[p]] = 1;
    if(i + 1 < W) allowed[g[p]][g[p + W]] = allowed[g[p + W]][g[p]] = 1;
   }
  }
 }

 // g から contact・bad・area・一覧を数え直す。
 void rebuild() {
  std::memset(contact, 0, sizeof(contact));
  std::memset(hcontact, 0, sizeof(hcontact));
  for(int c = 0; c < MAXC; c++) cells[c].clear();
  area = 0;
  occN = 0;
  for(int i = 1; i < W - 1; i++) {
   for(int j = 1; j < W - 1; j++) {
    int p = i * W + j;
    if(g[p] != 0) {
     occPos[p] = occN;
     occ[occN++] = p;
     colorPos[p] = (int)cells[g[p]].size();
     cells[g[p]].push_back(p);
     area++;
    }
    if(j + 1 < W - 1) {
     ct(g[p], g[p + 1])++;
     hct(g[p], g[p + 1])++;
    }
    if(i + 1 < W - 1) ct(g[p], g[p + W])++;
   }
  }
  // 内側の外周のマスと枠 (色 0) の接触。角は 2 つの枠に接するので 2 回数える。
  // 上下の枠とは縦の辺で、左右の枠とは横の辺で接する。
  for(int j = 1; j < W - 1; j++) {
   ct(0, g[1 * W + j])++;
   ct(0, g[(W - 2) * W + j])++;
   ct(0, g[j * W + 1])++;
   hct(0, g[j * W + 1])++;
   ct(0, g[j * W + W - 2])++;
   hct(0, g[j * W + W - 2])++;
  }
  rebuildBad();
 }

 void rebuildBad() {
  bad = 0;
  violN = 0;
  for(int a = 0; a < MAXC; a++) {
   for(int b = a + 1; b < MAXC; b++) {
    int v = pairBad(a, b);
    bad += v;
    if(v) addViol(a * MAXC + b);
   }
  }
 }

 // マス p を色 b に塗り替える。接触数と一覧を差分で更新する。元に戻すのも同じ呼び方でよい。
 void paint(int p, int b) {
  int a = g[p];
  if(a == b) return;
  for(int di = 0; di < 4; di++) {
   int d = DIR[di];
   int c = g[p + d];
   bool horizontal = (d == 1 || d == -1);
   if(c != a) changeContact(a, c, -1, horizontal);
   if(c != b) changeContact(b, c, +1, horizontal);
  }
  g[p] = b;
  if(a != 0) {
   int i = colorPos[p];
   int last = cells[a].back();
   cells[a][i] = last;
   colorPos[last] = i;
   cells[a].pop_back();
  }
  if(b != 0) {
   colorPos[p] = (int)cells[b].size();
   cells[b].push_back(p);
  }
  if(a == 0 && b != 0) {
   occPos[p] = occN;
   occ[occN++] = p;
   area++;
  } else if(a != 0 && b == 0) {
   int i = occPos[p];
   int last = occ[--occN];
   occ[i] = last;
   occPos[last] = i;
   area--;
  }
 }

 int count4(int p, int c) const {
  int n = 0;
  for(int d : DIR) n += (g[p + d] == c);
  return n;
 }
 bool hasNeighborColor(int p, int c) const { return count4(p, c) > 0; }

 // p の色のマスを 0 にした (取り除いた) とき、その色の残りが連結のままかを局所的に確かめる。
 // 4 近傍に同じ色が無ければ色が消えるので false。
 // 4 近傍の同色のマスが 8 近傍の輪で 1 つの組なら true。複数の組に分かれるときは、
 // p を通らずに同色だけをたどる近くの BFS (上限 limit マス) で全部つながるかを確かめる。
 // 届かなければ false (安全側に倒す)。
 bool canRemove(int p, int limit = 250) {
  int a = g[p];
  int nbr[4];
  int nn = 0;
  for(int d : DIR) {
   if(g[p + d] == a) nbr[nn++] = p + d;
  }
  if(nn == 0) return false;
  if(nn == 1) return true;

  static const int ring[8] = {-W - 1, -W, -W + 1, 1, W + 1, W, W - 1, -1};
  int comps = 0;
  bool prev = (g[p + ring[7]] == a);
  for(int t = 0; t < 8; t++) {
   bool cur = (g[p + ring[t]] == a);
   if(cur && !prev) comps++;
   prev = cur;
  }
  if(comps == 1) return true;

  int serial = ++markSerial;
  mark[p] = serial;  // p 自身は色 a だが、通してはいけない
  int que[300];
  int qh = 0, qt = 0;
  que[qt++] = nbr[0];
  mark[nbr[0]] = serial;
  int found = 1;
  while(qh < qt) {
   int x = que[qh++];
   for(int d : DIR) {
    int y = x + d;
    if(y < 0 || y >= SZ) continue;
    if(mark[y] == serial || g[y] != a) continue;
    mark[y] = serial;
    if(qt < 299) que[qt++] = y;
    for(int t = 1; t < nn; t++) {
     if(nbr[t] == y) found++;
    }
    if(found == nn) return true;
    if(qt > limit) return false;
   }
  }
  return found == nn;
 }

 // 盤面全体の合法的な確認 (素直な実装)。隣接関係と連結性 (色 0..m) の両方を見る。
 bool fullCheck(const int* a, int m) const {
  bool seenPair[MAXC][MAXC] = {};
  int que[SZ];
  bool vis[SZ];
  for(int i = 0; i < W; i++) {
   for(int j = 0; j < W; j++) {
    int p = i * W + j;
    int c = a[p];
    if(c < 0 || c >= MAXC) return false;
    if(!inside[p] && c != 0) return false;
    for(int d : {1, W}) {
     if(d == 1 && j + 1 >= W) continue;
     if(d == W && i + 1 >= W) continue;
     int b = a[p + d];
     if(b == c) continue;
     if(!allowed[c][b]) return false;
     seenPair[std::min(c, b)][std::max(c, b)] = true;
    }
   }
  }
  for(int c = 0; c < MAXC; c++) {
   for(int d = c + 1; d < MAXC; d++) {
    if(seenPair[c][d] != (bool)allowed[c][d]) return false;
   }
  }
  for(int c = 0; c <= m; c++) {
   int start = -1;
   for(int p = 0; p < SZ; p++) {
    if(a[p] == c) {
     start = p;
     break;
    }
   }
   if(start < 0) return false;
   std::memset(vis, 0, sizeof(vis));
   int qh = 0, qt = 0;
   que[qt++] = start;
   vis[start] = true;
   while(qh < qt) {
    int x = que[qh++];
    int xi = x / W, xj = x % W;
    for(int d : DIR) {
     int yi = xi + (d == -W ? -1 : d == W ? 1 : 0);
     int yj = xj + (d == 1 ? 1 : d == -1 ? -1 : 0);
     if(yi < 0 || yi >= W || yj < 0 || yj >= W) continue;
     int y = yi * W + yj;
     if(vis[y] || a[y] != c) continue;
     vis[y] = true;
     que[qt++] = y;
    }
   }
   for(int p = 0; p < SZ; p++) {
    if(a[p] == c && !vis[p]) return false;
   }
  }
  return true;
 }
};

}  // namespace ahc
