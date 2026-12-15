# AhcLibrary

[![test](https://github.com/hashiryo/AhcLibrary/actions/workflows/test.yml/badge.svg)](https://github.com/hashiryo/AhcLibrary/actions/workflows/test.yml)

AtCoder Heuristic Contest（AHC）用の C++ のライブラリです。中身や名前は予告なく変わります。

- `ahc/core.hpp`：時間か試行回数で打ち切る `Budget`、`Timer`、乱数の `Xorshift64`、計測の出力の `report`

このリポジトリの最上位を include のパスに入れ、`#include "ahc/core.hpp"` と書いて使います。`LOCAL` を定義して組むと、環境変数 `AHC_STEPS=N` で時間の代わりに試行回数で打ち切り、`report` が標準エラーに `[DATA] 名前 = 値` を出します。提出するコードでは、どちらも効きません。

コードは生成 AI を使って書いています。短期 AHC の開催中にこのコードを使うときは、[生成 AI 利用に関するルール](https://info.atcoder.jp/entry/short-ahc-llm-rules-ja)に従い、コンテストの開始前に公開されていた版の URL を、提出するソースコードの該当部分に書いてください。

## テスト

```bash
./test/run.sh               # CXX（既定は c++）で組んで動かす
SANITIZE=1 ./test/run.sh    # AddressSanitizer と UndefinedBehaviorSanitizer を付ける
```
