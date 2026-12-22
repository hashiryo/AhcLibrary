#pragma once

// 候補を同じ乱数で試して比べ、1 位との差がはっきりした候補から外していく。
// 値のばらつきが大きくても、同じ乱数なら差のばらつきは小さいことが多いので、少ない回数で決められる。
//
//   int choice = paired_race(4, 20, [&](int a, uint64_t seed) { return ...; });  // 4 つの候補を 20 ms まで比べる
//
// 関数は、seed から作った乱数で候補 a を 1 回試した値を返す (大きいほどよい)。
// 差が標準誤差の z 倍以上になった候補と、いつも同じ値になる候補を外し、1 つに絞れたら時間を残して終わる。
// 外し始めるのは least 回 (16 の倍数) 試してから。何度も決める問題で、ほとんどが簡単に決まるなら、小さくすると速い。

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <vector>

#include "ahc/core.hpp"

namespace ahc {

template <class F>
int paired_race(int n, double ms, F value, double z = 3, int least = 64) {
 std::vector<int> alive(n);
 std::iota(alive.begin(), alive.end(), 0);
 std::vector<double> v(n), sum(n);
 std::vector square(n, v);  // 2 つの候補の差の 2 乗の和
 Budget budget(ms);
 for(int count = 1;; count++) {
  uint64_t seed = rng.next();
  for(int a : alive) sum[a] += v[a] = value(a, seed);
  for(int a : alive)
   for(int b : alive) square[a][b] += (v[a] - v[b]) * (v[a] - v[b]);
  int top = *std::ranges::max_element(alive, {}, [&](int a) { return sum[a]; });
  if(count % 16 == 0 && count >= least) std::erase_if(alive, [&](int a) {
    double gap = (sum[top] - sum[a]) / count;
    return a != top && gap >= z * std::sqrt(std::max(0.0, square[top][a] / count - gap * gap) / count);
   });
  if(alive.size() == 1 || !budget.step()) return top;
 }
}

}  // namespace ahc
