// ahc/color_grid.hpp を、盤面から素直に数え直した値と照合する。
#include "ahc/color_grid.hpp"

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

constexpr int N = 8;
constexpr int MAXC = 10;
constexpr int M = 6;

using Grid = ahc::ColorGrid<N, MAXC>;

// 入力を AHC024 と同じ形 (種を置いて、隣に生やして埋める) で作る。
static void generate(Grid& grid, ahc::Xorshift64& rng) {
 grid.clear();
 int map[N][N] = {};
 std::vector<int> cells;
 for(int i = 0; i < N; i++)
  for(int j = 0; j < N; j++) cells.push_back(i * N + j);
 rng.shuffle(cells);
 for(int k = 1; k <= M; k++) {
  int p = cells[k - 1];
  map[p / N][p % N] = k;
 }
 std::vector<int> free;
 for(int idx = M; idx < N * N; idx++) free.push_back(cells[idx]);
 while(!free.empty()) {
  // 塗られているマスに隣接する空きマスを 1 つ選び、隣の色を写す
  for(int tries = 0;; tries++) {
   int fi = rng.randu((uint32_t)free.size());
   int p = free[fi];
   int y = p / N, x = p % N;
   int cand[4], nc = 0;
   if(y > 0 && map[y - 1][x]) cand[nc++] = map[y - 1][x];
   if(y + 1 < N && map[y + 1][x]) cand[nc++] = map[y + 1][x];
   if(x > 0 && map[y][x - 1]) cand[nc++] = map[y][x - 1];
   if(x + 1 < N && map[y][x + 1]) cand[nc++] = map[y][x + 1];
   if(nc > 0) {
    map[y][x] = cand[rng.randu(nc)];
    free[fi] = free.back();
    free.pop_back();
    break;
   }
   if(tries > 100000) return;  // ここには来ない
  }
 }
 for(int i = 0; i < N; i++)
  for(int j = 0; j < N; j++) grid.put(i, j, map[i][j]);
}

// 盤面から素直に数え直して、差分で持つ値と比べる。
static bool naiveCheck(Grid& grid, const char* tag) {
 int ct[MAXC][MAXC] = {};
 for(int i = 0; i < Grid::W; i++) {
  for(int j = 0; j < Grid::W; j++) {
   int p = i * Grid::W + j;
   if(j + 1 < Grid::W) {
    int a = std::min(grid.g[p], grid.g[p + 1]), b = std::max(grid.g[p], grid.g[p + 1]);
    if(a != b) ct[a][b]++;
   }
   if(i + 1 < Grid::W) {
    int a = std::min(grid.g[p], grid.g[p + Grid::W]), b = std::max(grid.g[p], grid.g[p + Grid::W]);
    if(a != b) ct[a][b]++;
   }
  }
 }
 for(int a = 0; a < MAXC; a++)
  for(int b = a + 1; b < MAXC; b++) {
   if(grid.contact[a][b] != ct[a][b]) {
    std::fprintf(stderr, "%s: contact mismatch %d,%d %d vs %d\n", tag, a, b, grid.contact[a][b], ct[a][b]);
    return false;
   }
  }
 // 左右の接触数 (横の辺だけを数える)
 int hc[MAXC][MAXC] = {};
 for(int i = 0; i < Grid::W; i++)
  for(int j = 0; j + 1 < Grid::W; j++) {
   int p = i * Grid::W + j;
   int a = std::min(grid.g[p], grid.g[p + 1]), b = std::max(grid.g[p], grid.g[p + 1]);
   if(a != b) hc[a][b]++;
  }
 for(int a = 0; a < MAXC; a++)
  for(int b = a + 1; b < MAXC; b++) {
   if(grid.hcontact[a][b] != hc[a][b]) {
    std::fprintf(stderr, "%s: hcontact mismatch %d,%d %d vs %d\n", tag, a, b, grid.hcontact[a][b], hc[a][b]);
    return false;
   }
  }
 int bad = 0;
 bool viol[MAXC][MAXC] = {};
 for(int a = 0; a < MAXC; a++)
  for(int b = a + 1; b < MAXC; b++) {
   bool present = ct[a][b] > 0;
   bool req = grid.allowed[a][b];
   bad += present != req;
   if(present != req) viol[a][b] = true;
  }
 if(grid.bad != bad) {
  std::fprintf(stderr, "%s: bad mismatch %d vs %d\n", tag, grid.bad, bad);
  return false;
 }
 bool seen[MAXC][MAXC] = {};
 for(int i = 0; i < grid.violN; i++) {
  int a = grid.violList[i] / MAXC, b = grid.violList[i] % MAXC;
  if(seen[a][b] || !viol[a][b]) {
   std::fprintf(stderr, "%s: violList mismatch %d,%d\n", tag, a, b);
   return false;
  }
  seen[a][b] = true;
 }
 for(int a = 0; a < MAXC; a++)
  for(int b = a + 1; b < MAXC; b++)
   if(viol[a][b] && !seen[a][b]) {
    std::fprintf(stderr, "%s: violList missing %d,%d\n", tag, a, b);
    return false;
   }
 int area = 0;
 int cntOcc = 0;
 for(int i = 1; i < Grid::W - 1; i++)
  for(int j = 1; j < Grid::W - 1; j++) {
   int p = i * Grid::W + j;
   if(grid.g[p] != 0) {
    area++;
    if(grid.occ[grid.occPos[p]] != p) {
     std::fprintf(stderr, "%s: occ mismatch\n", tag);
     return false;
    }
    cntOcc++;
   }
  }
 if(area != grid.area || cntOcc != grid.occN) {
  std::fprintf(stderr, "%s: area/occN mismatch\n", tag);
  return false;
 }
 for(int c = 1; c < MAXC; c++) {
  for(int p : grid.cells[c])
   if(grid.g[p] != c) {
    std::fprintf(stderr, "%s: cells color mismatch\n", tag);
    return false;
   }
  int cnt = 0;
  for(int p = 0; p < Grid::SZ; p++)
   if(grid.g[p] == c && grid.inside[p]) cnt++;
  if(cnt != (int)grid.cells[c].size()) {
   std::fprintf(stderr, "%s: cells size mismatch %d\n", tag, c);
   return false;
  }
 }
 return true;
}

static bool naiveCanRemove(Grid& grid, int p) {
 int old = grid.g[p];
 int copy[Grid::SZ];
 std::memcpy(copy, grid.g, sizeof(copy));
 copy[p] = -1;
 int start = -1;
 for(int q = 0; q < Grid::SZ; q++)
  if(copy[q] == old) {
   start = q;
   break;
  }
 if(start < 0) return false;
 static bool vis[Grid::SZ];
 std::memset(vis, 0, sizeof(vis));
 int que[Grid::SZ];
 int qh = 0, qt = 0;
 vis[start] = true;
 que[qt++] = start;
 while(qh < qt) {
  int x = que[qh++];
  int xi = x / Grid::W, xj = x % Grid::W;
  for(int d : Grid::DIR) {
   int yi = xi + (d == -Grid::W ? -1 : d == Grid::W ? 1 : 0);
   int yj = xj + (d == 1 ? 1 : d == -1 ? -1 : 0);
   if(yi < 0 || yi >= Grid::W || yj < 0 || yj >= Grid::W) continue;
   int y = yi * Grid::W + yj;
   if(!vis[y] && copy[y] == old) {
    vis[y] = true;
    que[qt++] = y;
   }
  }
 }
 for(int q = 0; q < Grid::SZ; q++)
  if(copy[q] == old && !vis[q]) return false;
 return true;
}

int main() {
 for(int seed = 1; seed <= 5; seed++) {
  ahc::Xorshift64 rng(seed * 1000003ULL + 7);
  Grid grid;
  generate(grid, rng);
  grid.buildAllowed();
  grid.rebuild();
  CHECK(grid.bad == 0);
  CHECK(grid.fullCheck(grid.g, M));
  CHECK(naiveCheck(grid, "init"));

  // 塗って戻すと元に戻る
  for(int it = 0; it < 500; it++) {
   int p = (1 + rng.randu(N)) * Grid::W + (1 + rng.randu(N));
   int nb = rng.randu(MAXC);
   int old = grid.g[p];
   if(nb == old) continue;
   int g0[Grid::SZ], ct0[MAXC][MAXC], hct0[MAXC][MAXC];
   std::memcpy(g0, grid.g, sizeof(g0));
   std::memcpy(ct0, grid.contact, sizeof(ct0));
   std::memcpy(hct0, grid.hcontact, sizeof(hct0));
   int bad0 = grid.bad, area0 = grid.area, occN0 = grid.occN;
   grid.paint(p, nb);
   CHECK(naiveCheck(grid, "paint"));
   grid.paint(p, old);
   CHECK(std::memcmp(g0, grid.g, sizeof(g0)) == 0);
   CHECK(std::memcmp(ct0, grid.contact, sizeof(ct0)) == 0);
   CHECK(std::memcmp(hct0, grid.hcontact, sizeof(hct0)) == 0);
   CHECK(bad0 == grid.bad && area0 == grid.area && occN0 == grid.occN);
   CHECK(naiveCheck(grid, "undo"));
  }

  // 合法な状態を保つランダムな塗り替えで、canRemove が誤って外せるといわないか
  int moves = 0;
  for(int it = 0; it < 5000 && moves < 100; it++) {
   int p = (1 + rng.randu(N)) * Grid::W + (1 + rng.randu(N));
   int k = rng.randu(4);
   int q = p + Grid::DIR[k];
   int b = grid.g[q];
   int a = grid.g[p];
   if(a == b) continue;
   if(!grid.canRemove(p)) continue;
   CHECK(naiveCanRemove(grid, p));
   bool attach = false;
   for(int d : Grid::DIR)
    if(grid.g[p + d] == b) attach = true;
   if(!attach) continue;
   grid.paint(p, b);
   if(grid.bad != 0) {
    grid.paint(p, a);
    continue;
   }
   moves++;
   CHECK(grid.fullCheck(grid.g, M));
   if(it % 13 == 0) CHECK(naiveCheck(grid, "walk"));
  }
  CHECK(moves > 0);
  CHECK(naiveCheck(grid, "end"));
 }
 if(failures == 0) std::printf("OK\n");
 return failures ? 1 : 0;
}
