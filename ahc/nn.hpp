#pragma once

// 小さな全結合の NN の推論。学習は Python で行い、重みは ahc/weights.hpp で埋め込む。
// 出典: AHC061 の GPT-6.3 Astra の Dense と MultiNet。
//
// Dense<A, B> は、入力 A 個、出力 B 個の全結合の層。
// 重みは w[入力][出力] の並び (入力ごとの行) で、そのあとに bias[出力] が続く。
// AVX2 と FMA が使えるとき (AtCoder のジャッジ) は、出力 8 個ずつの積和で計算する。
// 使えないときは同じ順番の積和 (std::fma) で計算し、ビットまで同じ値を返す。
// 積和の依存の鎖が長くならないよう、入力を K 個の組に分けて別々に足し、最後に木の形で足し合わせる。
//
// SetPool<H> は、人数が変わる集合 (相手のプレイヤーなど) をまとめる。
// 要素ごとに共通の層に通した H 個の値を、平均、重み付きの平均、最大の 3H 個にして、次の層の入力に並べる。
// 集合の大きさによらず同じ長さになるので、人数の違うケースを 1 つのモデルで扱える。
//
// 使い方:
//   struct Net { ahc::nn::Dense<80, 16> other; ahc::nn::Dense<160, 48> l1; ahc::nn::Dense<48, 8> out; } net;
//   alignas(32) float in[160], latent[16], h[48], y[8];
//   // in[0, 112) に全体の特徴を入れる
//   ahc::nn::SetPool<16> pool(in + 112);   // in[112, 160) を使う
//   for(int p = 1; p < m; p++) { net.other.run(feat[p], latent); pool.add(latent, weight[p]); }
//   pool.finish();
//   net.l1.run(in, h);
//   net.out.run<false>(h, y);   // 最後の層は活性化なし

#include <algorithm>
#include <cmath>
#if defined(__AVX2__) && defined(__FMA__)
#include <immintrin.h>
#endif

namespace ahc::nn {

template <int A, int B>
struct Dense {
 static_assert(B % 8 == 0, "出力の数は 8 の倍数にする");
 // 入力を分ける組の数。出力が少ないほど 1 つの積和の鎖が短くなるので、組を増やして並べる
 static constexpr int K = B >= 40 ? 1 : B >= 24 ? 2 : B == 16 ? 4 : 8;
 static_assert(A % K == 0, "入力の数は K (出力の数で決まる組の数) の倍数にする");
 alignas(32) float w[A][B];
 alignas(32) float bias[B];

 // out[j] = bias[j] + Σ x[i] w[i][j] を ReLU に通す (relu が false なら通さない)。
 // x は A 個、out は B 個。どちらも境界にそろっていなくてよい
 template <bool relu = true>
 void run(const float* x, float* out) const {
#if defined(__AVX2__) && defined(__FMA__)
  constexpr int F = B / 8;
  __m256 v[K][F];
  for(int k = 0; k < K; k++)
   for(int j = 0; j < F; j++) v[k][j] = k ? _mm256_setzero_ps() : _mm256_load_ps(bias + 8 * j);
  for(int i = 0; i < A; i += K) {
   for(int k = 0; k < K; k++) {
    __m256 y = _mm256_set1_ps(x[i + k]);
    for(int j = 0; j < F; j++) v[k][j] = _mm256_fmadd_ps(y, _mm256_load_ps(w[i + k] + 8 * j), v[k][j]);
   }
  }
  for(int h = K / 2; h > 0; h /= 2)
   for(int k = 0; k < h; k++)
    for(int j = 0; j < F; j++) v[k][j] = _mm256_add_ps(v[k][j], v[k + h][j]);
  for(int j = 0; j < F; j++) _mm256_storeu_ps(out + 8 * j, relu ? _mm256_max_ps(v[0][j], _mm256_setzero_ps()) : v[0][j]);
#else
  run_portable<relu>(x, out);
#endif
 }

 // AVX2 を使わない版。積和の順番は run と同じで、結果もビットまで同じ
 template <bool relu = true>
 void run_portable(const float* x, float* out) const {
  float v[K][B];
  for(int k = 0; k < K; k++)
   for(int j = 0; j < B; j++) v[k][j] = k ? 0.f : bias[j];
  for(int i = 0; i < A; i += K) {
   for(int k = 0; k < K; k++) {
    float y = x[i + k];
    for(int j = 0; j < B; j++) v[k][j] = std::fma(y, w[i + k][j], v[k][j]);
   }
  }
  for(int h = K / 2; h > 0; h /= 2)
   for(int k = 0; k < h; k++)
    for(int j = 0; j < B; j++) v[k][j] = v[k][j] + v[k + h][j];
  // _mm256_max_ps(v, 0) と同じく、NaN と -0 は +0 にする
  for(int j = 0; j < B; j++) out[j] = relu ? (v[0][j] > 0.f ? v[0][j] : 0.f) : v[0][j];
 }
};

template <int H>
struct SetPool {
 float* dst;  // dst[0, H) が平均、[H, 2H) が重み付きの平均、[2H, 3H) が最大
 float weight_sum = 0;
 int count = 0;

 explicit SetPool(float* dst_) : dst(dst_) { std::fill(dst, dst + 3 * H, 0.f); }
 // 要素 1 つ分の H 個の値 v を足す。最大は 0 から始めるので、v は ReLU の出力のような 0 以上の値を想定する
 void add(const float* v, float weight) {
  weight_sum += weight;
  ++count;
  for(int j = 0; j < H; j++) {
   dst[j] += v[j];
   dst[H + j] += v[j] * weight;
   dst[2 * H + j] = std::max(dst[2 * H + j], v[j]);
  }
 }
 // 和を平均にする。add を 1 回以上呼び、重みの和が 0 でないときに使う
 void finish() {
  float a = 1.f / count, b = 1.f / weight_sum;
  for(int j = 0; j < H; j++) {
   dst[j] *= a;
   dst[H + j] *= b;
  }
 }
};

}  // namespace ahc::nn
