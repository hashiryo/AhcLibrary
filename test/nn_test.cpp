// ahc/nn.hpp のテスト。
// Dense: double の素直な計算と照らし、run (x86 では AVX2) と run_portable がビットまで一致するか。
// SetPool: double の素直な計算と照らし、書く範囲が dst[0, 3H) だけか。
#include "ahc/nn.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>

#include "ahc/core.hpp"

static int failures = 0;
#define CHECK(cond)                                                               \
 do {                                                                             \
  if(!(cond)) {                                                                   \
   std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
   ++failures;                                                                    \
  }                                                                               \
 } while(0)

static float uniform(ahc::Xorshift64& rng, float scale) { return float(rng.randf() * 2 - 1) * scale; }

template <int A, int B>
static void check_dense(ahc::Xorshift64& rng) {
 auto d = std::make_unique<ahc::nn::Dense<A, B>>();
 CHECK(reinterpret_cast<std::uintptr_t>(d->w) % 32 == 0 && reinterpret_cast<std::uintptr_t>(d->bias) % 32 == 0);
 for(auto& row : d->w)
  for(auto& v : row) v = uniform(rng, 0.3f);
 for(auto& v : d->bias) v = uniform(rng, 0.1f);
 for(int t = 0; t < 20; t++) {
  float x[A], relu1[B], relu2[B], lin1[B], lin2[B];
  for(auto& v : x) v = uniform(rng, 1.f);
  d->template run<true>(x, relu1);
  d->template run_portable<true>(x, relu2);
  d->template run<false>(x, lin1);
  d->template run_portable<false>(x, lin2);
  CHECK(std::memcmp(relu1, relu2, sizeof relu1) == 0);
  CHECK(std::memcmp(lin1, lin2, sizeof lin1) == 0);
  for(int j = 0; j < B; j++) {
   double s = d->bias[j];
   for(int i = 0; i < A; i++) s += double(x[i]) * d->w[i][j];
   CHECK(std::fabs(lin1[j] - s) < 1e-4);
   CHECK(relu1[j] == (lin1[j] > 0.f ? lin1[j] : 0.f));
  }
 }
 // 入力に NaN があると、ReLU の出力はどちらの版でも +0 になる
 {
  float x[A], out1[B], out2[B];
  for(auto& v : x) v = uniform(rng, 1.f);
  x[A / 2] = std::numeric_limits<float>::quiet_NaN();
  d->template run<true>(x, out1);
  d->template run_portable<true>(x, out2);
  for(int j = 0; j < B; j++) CHECK(out1[j] == 0.f && !std::signbit(out1[j]) && out2[j] == 0.f && !std::signbit(out2[j]));
 }
}

static void check_set_pool(ahc::Xorshift64& rng) {
 constexpr int H = 16;
 for(int t = 0; t < 200; t++) {
  int n = rng.randint(1, 7);
  float v[7][H], weight[7];
  for(int p = 0; p < n; p++) {
   for(auto& x : v[p]) x = rng.randu(4) ? float(rng.randf()) : 0.f;
   weight[p] = float(rng.randf()) + 0.01f;
  }
  float buf[3 * H + 2];
  for(auto& x : buf) x = -7.f;
  ahc::nn::SetPool<H> pool(buf + 1);
  for(int p = 0; p < n; p++) pool.add(v[p], weight[p]);
  pool.finish();
  CHECK(buf[0] == -7.f && buf[3 * H + 1] == -7.f);
  double wsum = 0;
  for(int p = 0; p < n; p++) wsum += weight[p];
  for(int j = 0; j < H; j++) {
   double mean = 0, wmean = 0, mx = 0;
   for(int p = 0; p < n; p++) {
    mean += v[p][j] / double(n);
    wmean += v[p][j] * weight[p] / wsum;
    mx = std::max(mx, double(v[p][j]));
   }
   CHECK(std::fabs(buf[1 + j] - mean) < 1e-5);
   CHECK(std::fabs(buf[1 + H + j] - wmean) < 1e-5);
   CHECK(buf[1 + 2 * H + j] == float(mx));
  }
 }
}

int main() {
 ahc::Xorshift64 rng(11);
 // 出力の数ごとに、入力を分ける組の数 K が 8、4、2、1 になる形を全部試す
 check_dense<8, 8>(rng);      // K = 8
 check_dense<64, 16>(rng);    // K = 4
 check_dense<24, 24>(rng);    // K = 2
 check_dense<88, 32>(rng);    // K = 2
 check_dense<48, 48>(rng);    // K = 1
 check_dense<144, 64>(rng);   // K = 1
 check_set_pool(rng);
#if defined(__AVX2__) && defined(__FMA__)
 std::printf("nn_test: run は AVX2 の版を照らした\n");
#else
 std::printf("nn_test: AVX2 が無いので、run は run_portable と同じ (x86 の CI で AVX2 の版を照らす)\n");
#endif
 if(failures) {
  std::fprintf(stderr, "nn_test: %d failure(s)\n", failures);
  return 1;
 }
 std::printf("nn_test: ok\n");
}
