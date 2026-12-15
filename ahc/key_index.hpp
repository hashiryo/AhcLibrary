#pragma once

// 64 ビットの key に、0 から順に番号を振る表 (探索木の節を key で引く置換表など)。
// clear は世代の番号を進めるだけで、表を消さない (ターンごとに木を作り直すときに速い)。
// 衝突は線形探索で解き、別の key が同じ番号になることはない。
// 出典: AHC061 の GPT-6.3 Astra の TreeStorage。
//
// key の上位のビットで場所を決めるので、key はよく混ぜたハッシュにする (掛け算のハッシュなら上位がよく混ざる)。
// 番号の先の節 (key と統計) は呼び出し側の配列に置き、find に「番号からその key を読む関数」を渡す。
// 表は key を持たないので、節を読むついでに key を比べられる。
//
// 使い方:
//   ahc::KeyIndex<32768> index;   // 番号は 32768 個まで。表の場所の数は既定でその 2 倍
//   Node pool[32768];
//   index.clear();                // ターンの初めに
//   bool fresh;
//   int id = index.find(key, [&](int i) { return pool[i].key; }, fresh);
//   if(id < 0) { /* 番号を使い切った */ }
//   else if(fresh) { pool[id] = Node{key}; }  // 新しい番号には、次の find までに key を書く

#include <cstdint>
#include <cstring>

namespace ahc {

template <unsigned Capacity, unsigned Slots = 2 * Capacity>
struct KeyIndex {
 static_assert(Capacity >= 2 && Capacity <= (1u << 30) && (Capacity & (Capacity - 1)) == 0, "Capacity は 2 のべき乗にする");
 static_assert((Slots & (Slots - 1)) == 0 && Slots > Capacity, "Slots は Capacity より大きい 2 のべき乗にする");
 static constexpr unsigned capacity = Capacity;

 // 場所ごとに (世代 | 番号) を持つ。世代は Capacity の倍数で、今の世代と違う場所は空き
 uint32_t table[Slots];
 uint32_t generation = Capacity;
 unsigned used = 0;

 KeyIndex() { std::memset(table, 0, sizeof table); }

 // 全部の番号を捨てる。表は消さずに世代を進める
 void clear() {
  used = 0;
  generation += Capacity;
  // 世代が 1 周したら、前の周の印と区別がつかないので表を消す
  if(!generation) {
   std::memset(table, 0, sizeof table);
   generation = Capacity;
  }
 }
 int size() const { return int(used); }
 bool full() const { return used == Capacity; }

 // key の番号を返す。
 // key_of(番号) は、その番号の節に書いた key を返す関数。
 // 初めての key なら次の番号を振って fresh を true にする (呼び出し側は、次の find までにその番号の節に key を書く)。
 // 初めての key で番号を使い切っていたら、-1 を返して fresh を false にする。
 template <class KeyOf>
 int find(uint64_t key, KeyOf&& key_of, bool& fresh) {
  unsigned i = unsigned(key >> shift());
  while((table[i] & ~(Capacity - 1)) == generation) {
   int id = int(table[i] & (Capacity - 1));
   if(key_of(id) == key) {
    fresh = false;
    return id;
   }
   i = (i + 1) & (Slots - 1);
  }
  if(full()) {
   fresh = false;
   return -1;
  }
  unsigned id = used++;
  table[i] = generation | id;
  fresh = true;
  return int(id);
 }

 private:
 static constexpr int shift() {
  int s = 64;
  for(unsigned n = Slots; n > 1; n >>= 1) --s;
  return s;
 }
};

}  // namespace ahc
