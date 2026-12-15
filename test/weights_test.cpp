// ahc/weights.hpp のテスト: tools/pack_weights.py が作った文字列を戻して、元のバイト列と一致するか。
// 見本の入力と文字列は、test/pack_weights_test.py にも同じものがある (Python の側は pack の出力を見る)。
#include "ahc/weights.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

static int failures = 0;
#define CHECK(cond)                                                               \
 do {                                                                             \
  if(!(cond)) {                                                                   \
   std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
   ++failures;                                                                    \
  }                                                                               \
 } while(0)

// pack_weights_test.py の GOLDEN と同じ
static const char kGolden[] = "y}Ug<(&SNlP@cP#W7EWNV@)4=%i4r~R<P=aOp-kqGRG-|T5Wsmru-:(7B9{P9S`j~fc#EmDG#649R{3m${%n*=#l_N76S`{8|E4TV92ZEB`nPmJ)uXfpKC!P(^<T5kMOe<n}s!xO)w!HVIv`A|6^N6au@&mQ~$&CtS9~EU`Fw5kB0e$015CzSIqIvqW=-SdahxB$nj$ZP`%G}BoCQK;jU*u<p1+0`VyGY<5nY#$M}c}CjZlboz^t9abf=y!>JCcKE7^mazy*+Cr!W~`8d!3G|5vBP7&3hN(<co5d0F6)x#GlFMfU!6Qmk*|5v@<AJ-mM>:JwMO(qOB";

// pack_weights_test.py の golden_input と同じ 64 個の値 (リトルエンディアンで 256 バイト)
static void golden_input(uint32_t* out) {
 uint32_t x = 2463534242u;
 auto next = [&x]() {
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  return x;
 };
 const uint32_t frequent[4] = {0x3C, 0x3D, 0xBC, 0xBD};
 for(int k = 0; k < 64; k++) {
  uint32_t r = next();
  uint32_t sel = (r >> 24) & 7;
  uint32_t high = sel < 4 ? frequent[sel] : next() >> 24;
  out[k] = (high << 24) | (r & 0xFFFFFF);
 }
}

struct Net {
 alignas(32) float w[48];
 alignas(32) float b[16];
};
static_assert(sizeof(Net) == 256);

int main() {
 uint32_t expected[64];
 golden_input(expected);
 unsigned char bytes[256];
 for(int k = 0; k < 64; k++)
  for(int j = 0; j < 4; j++) bytes[4 * k + j] = (unsigned char)(expected[k] >> (8 * j));

 // 見本の文字列を構造体に戻すと、元のバイト列と一致する
 {
  Net net;
  CHECK(ahc::load_weights(net, kGolden));
  CHECK(std::memcmp(&net, bytes, sizeof net) == 0);
 }
 {
  unsigned char buf[256];
  CHECK(ahc::load_weights(buf, sizeof buf, kGolden));
  CHECK(std::memcmp(buf, bytes, sizeof buf) == 0);
 }

 // 文字列と大きさが合わないときは false
 {
  const std::string golden = kGolden;
  unsigned char buf[264];
  CHECK(!ahc::load_weights(buf, 264, kGolden));                             // 構造体が大きすぎる
  CHECK(!ahc::load_weights(buf, 248, kGolden));                             // 構造体が小さすぎる
  CHECK(!ahc::load_weights(buf, 256, golden.substr(0, golden.size() - 5).c_str()));  // 文字列が足りない
  CHECK(!ahc::load_weights(buf, 256, (golden + "00000").c_str()));          // 文字列が余る
  std::string broken = golden;
  broken[100] = '"';
  CHECK(!ahc::load_weights(buf, 256, broken.c_str()));                      // 85 種類に無い文字
  CHECK(!ahc::load_weights(buf, 252, kGolden));                             // 8 の倍数でない大きさ
 }

 if(failures) {
  std::fprintf(stderr, "weights_test: %d failure(s)\n", failures);
  return 1;
 }
 std::printf("weights_test: ok\n");
}
