# aipl-lang-c

AIが読み書きしやすいことを優先した、C製の超小型言語処理系です。

人間向けの自然な構文ではなく、固定トークンを `;` で並べるスタック型言語です。
曖昧さを減らし、AIが短く正確に生成しやすい形式にしています。

## Example

```txt
i,10;i,20;i,3;mul;add;out;
```

出力:

```txt
70
```

## Build

```bash
cc -std=c11 -O2 -Wall -Wextra -o aipl src/aipl.c
```

## Run

```bash
./aipl examples/calc.aipl
./aipl examples/vars.aipl
```

## Language

区切りは `;` または改行です。空白は無視されます。
`#` から行末まではコメントです。

### Values

| token | meaning |
|---|---|
| `i,N` | 整数 `N` をスタックに積む |
| `s,name` | スタック先頭を変数 `name` に保存 |
| `g,name` | 変数 `name` をスタックに積む |

### Arithmetic / compare

| token | meaning |
|---|---|
| `add` | a + b |
| `sub` | a - b |
| `mul` | a * b |
| `div` | a / b |
| `mod` | a % b |
| `eq` | a == b |
| `lt` | a < b |
| `gt` | a > b |

### Stack / output

| token | meaning |
|---|---|
| `dup` | スタック先頭を複製 |
| `drop` | スタック先頭を破棄 |
| `swap` | 上2つを交換 |
| `out` | スタック先頭を出力 |
| `dump` | スタック全体を表示 |

## Design

この段階では、テトリスやゲーム固有命令は入れていません。
まずは「言語そのもの」の核として、以下だけを実装しています。

- 字句単位: `;` 区切りトークン
- 実行モデル: スタックVM
- 状態: スタック + 整数変数
- 演算: 四則演算 + 比較
- 出力: 数値出力

次に追加するなら、条件分岐・ラベル・ジャンプを入れると、より言語らしくなります。
