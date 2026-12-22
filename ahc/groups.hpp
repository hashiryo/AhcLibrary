#pragma once

// 要素 0..n-1 を、グループ 0..k-1 のどれか 1 つに入れておく。
// 別のグループへ移すのも、グループの中からランダムに 1 つ選ぶのも O(1)。
// マスを色ごとに、荷物を箱ごとに、注文を機械ごとに分けて、焼きなましで移し替えるときに使う。

#include <vector>

#include "ahc/core.hpp"

namespace ahc {

struct Groups {
 std::vector<std::vector<int>> members;  // グループの中身 (順番に意味はない)
 std::vector<int> group, place;          // 要素の入っているグループ (まだなければ -1) と、その中の位置
 Groups(int n, int k) : members(k), group(n, -1), place(n) {}
 void move(int x, int to) {
  if(group[x] >= 0) {
   auto& from = members[group[x]];
   place[from.back()] = place[x];
   from[place[x]] = from.back();
   from.pop_back();
  }
  group[x] = to;
  place[x] = (int)members[to].size();
  members[to].push_back(x);
 }
 int size(int k) const { return (int)members[k].size(); }
 int pick(int k) const { return members[k][rng(size(k))]; }
};

}  // namespace ahc
