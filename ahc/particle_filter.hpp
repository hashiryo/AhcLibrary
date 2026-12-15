#pragma once

// 隠れたパラメータ (相手の AI の重みなど) の事後分布を、重み付きの粒子で持つフィルタ。
// 観測のたびに粒子の重みに尤度を掛ける。
// 有効粒子数 (重みの和の二乗 / 重みの二乗の和) が粒子の数の ess_ratio 倍を割ったら、系統抽出でリサンプリングする。
// リサンプリングで選び直した粒子は、呼び出し側の手順で散らす (resample-move。同じ粒子の写しばかりになるのを防ぐ)。
// 出典: AHC061 の GPT-6.3 Astra の Filter (相手ごとに 512 粒子、ess_ratio 0.38、散らすのはギブスサンプリング)。
//
// 使い方:
//   ahc::ParticleFilter<Param, 512> f;   // 粒子の写しの置き場も持つので、大きさは粒子 2N 個分。グローバルに置く
//   f.reset([&](Param& p) { p = 事前分布から 1 つ; });
//   // 観測のたびに
//   f.update([&](const Param& p) { return その観測が p のもとで起きる確率 (の定数倍); },
//            [&](Param& p) { これまでの観測を使って p を散らす (MCMC の 1 歩など); },
//            [&] { return rng.f(); });   // [0, 1) の乱数。リサンプリングのときだけ 1 回呼ぶ
//   const Param& s = f.sample(r);         // 事後分布から 1 つ (r は [0, 1) の乱数)
//   f.x[i], f.wt[i]                        // 粒子と、和が 1 の重み (事後平均などに使う)

#include <algorithm>

namespace ahc {

template <class Particle, int N>
struct ParticleFilter {
 static_assert(N >= 2 && (N & (N - 1)) == 0, "粒子の数は 2 のべき乗にする (sample が二分探索で選ぶ)");
 Particle x[N];
 float wt[N];   // 和が 1 の重み
 float cdf[N];  // 重みの累積 (sample が使う)

 // 粒子を init で作り直し、重みをそろえる
 template <class Init>
 void reset(Init&& init) {
  for(int i = 0; i < N; i++) {
   init(x[i]);
   wt[i] = 1.f / N;
   cdf[i] = (i + 1.f) / N;
  }
 }
 // 重みに比例して 1 つ選ぶ (r は [0, 1) の乱数)
 const Particle& sample(float r) const {
  int i = 0;
  for(int h = N / 2; h; h >>= 1) i += h * (cdf[i + h - 1] < r);
  return x[i];
 }
 // 観測を 1 つ反映する。
 // likelihood(粒子) は、その粒子のもとでこの観測が起きる確率 (全部の粒子に共通の定数倍は気にしなくてよい)。
 // リサンプリングしたら、選び直した粒子ごとに move(粒子) を呼んで散らし、true を返す。
 // uniform() は [0, 1) の乱数を返す関数で、リサンプリングの最初に 1 回だけ呼ぶ (乱数の列がずれないように、ほかでは呼ばない)。
 // 尤度がどの粒子でも 0 だと重みが付けられないので、そうならない観測だけを渡す。
 template <class Likelihood, class Move, class Uniform>
 bool update(Likelihood&& likelihood, Move&& move, Uniform&& uniform, double ess_ratio = .38) {
  double sum = 0, ss = 0;
  for(int i = 0; i < N; i++) {
   float t = wt[i] * likelihood(x[i]);
   wt[i] = t;
   sum += t;
   ss += t * t;
  }
  if(sum * sum < ss * (N * ess_ratio)) {
   // 系統抽出: [0, sum) を N 等分した区間に、同じずれの点を 1 つずつ置き、その点を含む粒子を選ぶ
   double r = uniform() * sum / N, c = wt[0];
   int j = 0;
   for(int i = 0; i < N; i++, r += sum / N) {
    while(c < r && j + 1 < N) c += wt[++j];
    next_[i] = x[j];
    move(next_[i]);
   }
   std::copy(next_, next_ + N, x);
   for(int i = 0; i < N; i++) {
    wt[i] = 1.f / N;
    cdf[i] = (i + 1.f) / N;
   }
   return true;
  }
  double c = 0;
  for(int i = 0; i < N; i++) {
   c += wt[i];
   cdf[i] = c / sum;
   wt[i] /= sum;
  }
  return false;
 }

 private:
 Particle next_[N];  // リサンプリングの写しの置き場
};

}  // namespace ahc
