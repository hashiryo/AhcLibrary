// ahc/key_index.hpp のテスト: std::unordered_map で番号を振る素直な実装と、番号と fresh が一致するか。
#include "ahc/key_index.hpp"

#include <cstdio>
#include <unordered_map>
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

// 素直な実装と照らしながら、key を引く。番号の先の key は keys[番号] に置く
template <class Index>
struct Checker {
 Index& index;
 std::vector<uint64_t> keys = std::vector<uint64_t>(Index::capacity);
 std::unordered_map<uint64_t, int> naive;

 explicit Checker(Index& index_) : index(index_) {}

 void clear() {
  index.clear();
  naive.clear();
 }
 void find(uint64_t key) {
  bool fresh = false;
  int id = index.find(key, [&](int i) { return keys[i]; }, fresh);
  auto it = naive.find(key);
  if(it != naive.end()) {
   CHECK(id == it->second && !fresh);
  } else if(naive.size() == Index::capacity) {
   CHECK(id == -1 && !fresh);
  } else {
   CHECK(id == int(naive.size()) && fresh);
   naive[key] = id;
   keys[id] = key;
  }
  CHECK(index.size() == int(naive.size()));
 }
};

static ahc::KeyIndex<1024> small;
static ahc::KeyIndex<1u << 20> large;  // 世代が 1 周するまでの clear が 4096 回で済む大きさ

int main() {
 ahc::Xorshift64 rng(7);

 // よく混ざった key と、上位のビットがそろって同じ場所に集まる key を、何度も引き直す
 {
  Checker c(small);
  for(int round = 0; round < 50; round++) {
   c.clear();
   std::vector<uint64_t> pool;
   for(int k = 0; k < 600; k++) {
    uint64_t key = round % 2 ? rng.next() : (uint64_t(round) << 56) | uint64_t(k * 7);
    pool.push_back(key);
   }
   for(int t = 0; t < 3000; t++) c.find(pool[rng.randu(uint32_t(pool.size()))]);
  }
 }

 // 番号を使い切ったら、新しい key は -1 で、前からある key は引ける
 {
  Checker c(small);
  c.clear();
  for(int k = 0; k < 1024; k++) c.find(rng.next());
  CHECK(small.full());
  for(int t = 0; t < 100; t++) c.find(rng.next());
  for(auto [key, id] : c.naive) c.find(key);
  c.clear();
  CHECK(small.size() == 0 && !small.full());
  c.find(42);
 }

 // 世代が 1 周しても (clear が 4096 回)、前の周の印を今の番号と取り違えない
 {
  Checker c(large);
  std::vector<uint64_t> keys;
  for(int k = 0; k < 8; k++) keys.push_back(rng.next());
  for(int round = 0; round < 4100; round++) {
   c.clear();
   for(int t = 0; t < 12; t++) c.find(keys[rng.randu(8)]);
  }
  CHECK(large.generation < 10u * (1u << 20));  // 1 周して小さい値に戻った
 }

 if(failures) {
  std::fprintf(stderr, "key_index_test: %d failure(s)\n", failures);
  return 1;
 }
 std::printf("key_index_test: ok\n");
}
