# AhcLibrary

[![test](https://github.com/hashiryo/AhcLibrary/actions/workflows/test.yml/badge.svg)](https://github.com/hashiryo/AhcLibrary/actions/workflows/test.yml)

AtCoder Heuristic Contest（AHC）用の C++ のライブラリです。中身や名前は予告なく変わります。

- `ahc/core.hpp`：時間か試行回数で打ち切る `Budget`、`Timer`、乱数の `Xorshift64`、計測の出力の `report`。開始からの時間の `timer` と、共通の乱数の `rng` も 1 つずつ用意してある
- `ahc/anneal.hpp`：焼きなましの骨組み。制限時間の間に温度を等比で下げる `Anneal`（`step` で進め、`accept` で受理を決める）と、最良の解を控える `Best`
- `ahc/beam.hpp`：ビームサーチの骨組みの `Beam`。候補を段（進み具合の番号）ごとに良い順にため、手の適用、評価の付け直し、たどった手の復元を受け持つ。段ごとに残す数は、残り時間に合わせて決まる（配り方は `front` で、段による差は `widen` で変えられる）。`key` を渡すと、同じ状態の候補は良いほうだけが残る。1 手で進む量が手によって違ってもよい
- `ahc/flat_beam.hpp`：状態を配列に詰めて持つビームサーチの `FlatBeam`。状態が小さく 1 手が軽い問題向け。点は整数、手は 0〜255 の番号で、たどった手を（親の番号, 手）の 4 バイトで残すので、`Beam` より速い。手によって進む段が違うなら `Beam` を使う
- `ahc/groups.hpp`：要素をグループのどれか 1 つに入れておく `Groups`。別のグループへ移すのも、グループからランダムに 1 つ選ぶのも O(1)
- `ahc/matching.hpp`：`n` 行を別々の列へ割り当てる `assignment`（ハンガリアン法）と、一般グラフの最大マッチング `maxMatching`、最大重みマッチング `maxWeightMatching`（花の収縮）
- `ahc/delaunay.hpp`：平面の点の Delaunay 三角形分割をする `delaunay`。点を 1 つずつ足す方法で O(n^2)、外接円の内外の判定は整数で正確に行う
- `ahc/dsu.hpp`：素集合（Union-Find）の `Dsu`。2 つの組をつなぐ `join` は、別々の組だったときだけ `true` を返す。写しを取って仮につないで試せる
- `ahc/vsum.hpp`：式の値の総和を、`-ffast-math` を付けなくてもベクトル化される順番で足す関数 `vsum`
- `ahc/b128.hpp`：128 ビットのビット集合（`unsigned __int128`）の個数、一番下のビット、n 番目のビット、ランダムなビット
- `ahc/aligned_choice.hpp`：少しずつ違う集合から同じ乱数で選ぶとき、選ぶ先がなるべく同じになる選び方（共通の乱数で候補を比べる先読み向け）
- `ahc/weights.hpp`：学習した重みを文字列にして提出コードに埋め込み、構造体に戻す。文字列は `tools/pack_weights.py` で作る
- `ahc/key_index.hpp`：64 ビットの key に 0 から順に番号を振る表。`clear` は世代を進めるだけで表を消さない（ターンごとに作り直す探索木の置換表など）
- `ahc/nn.hpp`：小さな全結合の NN の推論（AVX2 が無い環境でも同じ値を返す）と、人数が変わる集合を平均、重み付きの平均、最大でまとめる `SetPool`
- `ahc/paired_race.hpp`：候補を同じ乱数で試して比べ、1 位との差がはっきりした候補から外していく関数 `paired_race`。差がはっきりしなくても、時間がたつほど残す候補を減らすので、候補が数十個あっても使える
- `ahc/race.hpp`：共通の乱数で候補手を比べる逐次半減で、候補どうしの差の分散から、打ち切りと次に残す数を決める
- `ahc/particle_filter.hpp`：隠れたパラメータの事後分布を重み付きの粒子で持つフィルタ。有効粒子数が減ったら系統抽出でリサンプリングし、粒子を散らす
- `ahc/turn_time.hpp`：ターンごとの時間配分。残り時間を、そのターンの重み ÷ この先の重みの合計で配る（早く終えたターンの余りは後のターンに回る）
- `ahc/color_grid.hpp`：色を塗ったグリッドで、色どうしの接触数・隣接関係の違反数・色ごとのマス一覧を差分で持つ（`ColorGrid<N, MAXC>`）。外周 1 マスを色 0 の枠として持ち、隣の色への塗り替えと元に戻す（`paint`）、マスを外しても色が連結のままかの局所判定（`canRemove`）、全体の確認（`fullCheck`）がある

このリポジトリの最上位を include のパスに入れ、`#include "ahc/core.hpp"` と書いて使います。`LOCAL` を定義して組むと、環境変数 `AHC_STEPS=N` で時間の代わりに試行回数で打ち切り、`report` が標準エラーに `[DATA] 名前 = 値` を出します。提出するコードでは、どちらも効きません。

コードは生成 AI を使って書いています。短期 AHC の開催中にこのコードを使うときは、[生成 AI 利用に関するルール](https://info.atcoder.jp/entry/short-ahc-llm-rules-ja)に従い、コンテストの開始前に公開されていた版の URL を、提出するソースコードの該当部分に書いてください。

## テスト

```bash
./test/run.sh               # CXX（既定は c++）で組んで動かす
SANITIZE=1 ./test/run.sh    # AddressSanitizer と UndefinedBehaviorSanitizer を付ける
```

`tools/` の Python の道具のテスト（`test/*_test.py`）も、python3 があれば一緒に動きます。
