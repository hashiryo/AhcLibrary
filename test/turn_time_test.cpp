// ahc/turn_time.hpp のテスト。test/run.sh が -DLOCAL を付けて組む。
#include "ahc/turn_time.hpp"

#include <cmath>
#include <cstdio>
#include <vector>

static int failures = 0;
#define CHECK(cond)                                                               \
 do {                                                                             \
  if(!(cond)) {                                                                   \
   std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
   ++failures;                                                                    \
  }                                                                               \
 } while(0)

static bool near(double a, double b) { return std::fabs(a - b) < 1e-9 * (1 + std::fabs(b)); }

// 重みが同じなら、残り時間を残りのターン数で割った時間になる
static void test_equal_weights() {
 ahc::TurnTime share(std::vector<double>(10, 1.0), 1000.0);
 CHECK(near(share.ms(0, 0.0), 100.0));
 CHECK(near(share.ms(4, 400.0), 100.0));
 CHECK(near(share.ms(9, 950.0), 50.0));  // 最後のターンは残りを全部使う
}

// 毎ターン持ち時間をちょうど使い切ると、合計が total_ms になる。重みの比のとおりに配られる
static void test_spend_exactly() {
 std::vector<double> w(100, 0.0);
 for(int t = 0; t < 94; ++t) w[t] = 109.0 - t;
 ahc::TurnTime share(w, 1700.0);
 double elapsed = 0, first = share.ms(0, 0.0);
 for(int t = 0; t < 100; ++t) {
  double b = share.ms(t, elapsed);
  if(t >= 94) CHECK(b == 0.0);  // 重みが 0 のターンには配らない
  if(t > 0 && t < 94) CHECK(near(b / first, w[t] / w[0]));
  elapsed += b;
 }
 CHECK(near(elapsed, 1700.0));
}

// 早く終えたターンの余りは、後のターンに回る
static void test_carry_over() {
 ahc::TurnTime share(std::vector<double>(4, 1.0), 400.0);
 double b0 = share.ms(0, 0.0);
 CHECK(near(b0, 100.0));
 CHECK(near(share.ms(1, 50.0), 350.0 / 3));   // 0 ターン目に半分しか使わなかった
 CHECK(near(share.ms(1, 150.0), 250.0 / 3));  // 0 ターン目に使いすぎた
}

// 時間を使い切ったあとや、範囲の外のターンは 0
static void test_edges() {
 ahc::TurnTime share(std::vector<double>(5, 2.0), 100.0);
 CHECK(share.ms(2, 100.0) == 0.0);
 CHECK(share.ms(2, 150.0) == 0.0);
 CHECK(share.ms(-1, 0.0) == 0.0);
 CHECK(share.ms(5, 0.0) == 0.0);
 ahc::TurnTime empty(std::vector<double>(3, 0.0), 100.0);
 CHECK(empty.ms(0, 0.0) == 0.0);
}

int main() {
 test_equal_weights();
 test_spend_exactly();
 test_carry_over();
 test_edges();
 if(failures) {
  std::fprintf(stderr, "turn_time_test: %d 件の失敗\n", failures);
  return 1;
 }
 std::printf("turn_time_test: ok\n");
}
