#pragma once

// f(0) + f(1) + ... + f(n - 1)。n は 32 の倍数。
// 32 本に分けて足すので、f が単純な式なら、-ffast-math を付けなくてもベクトル化される (普通のループの和は、足す順番を変えられないのでベクトル化されない)。
//
//   float dot = vsum(N, [&](int i) { return a[i] * b[i]; });

#include <numeric>

namespace ahc {

template <class F>
float vsum(int n, F f) {
 float lane[32] = {};
 for(int i = 0; i < n; i += 32)
  for(int k = 0; k < 32; k++) lane[k] += f(i + k);
 return std::accumulate(lane, lane + 32, 0.f);
}

}  // namespace ahc
