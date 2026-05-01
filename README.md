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
./aipl examples/if.aipl
./aipl examples/loop.aipl
./aipl examples/tetris.aipl
./aipl examples/tetris_unicode.aipl
```

## Language

区切りは `;` または改行です。前後の空白は無視されます。
`#` から行末まではコメントです。

### Values

| token | meaning |
|---|---|
| `i,N` | 整数 `N` をスタックに積む。`0x...` の16進数も可 |
| `s,name` | スタック先頭を変数 `name` に保存 |
| `g,name` | 変数 `name` をスタックに積む |
| `mset` | `addr value` をpopして、memory[addr] = value |
| `mget` | `addr` をpopして、memory[addr] をpush |

### Arithmetic / compare

| token | meaning |
|---|---|
| `add` | a + b |
| `sub` | a - b |
| `mul` | a * b |
| `div` | a / b |
| `mod` | a % b |
| `eq` | a == b |
| `ne` | a != b |
| `lt` | a < b |
| `le` | a <= b |
| `gt` | a > b |
| `ge` | a >= b |
| `and` | logical and |
| `or` | logical or |
| `not` | logical not |

### Control flow

| token | meaning |
|---|---|
| `lb,name` | ラベル定義 |
| `jmp,name` | 無条件ジャンプ |
| `jz,name` | スタック先頭が0ならジャンプ |
| `jnz,name` | スタック先頭が0以外ならジャンプ |

### Stack / output

| token | meaning |
|---|---|
| `dup` | スタック先頭を複製 |
| `drop` | スタック先頭を破棄 |
| `swap` | 上2つを交換 |
| `out` | スタック先頭を数値として出力 |
| `emit` | スタック先頭を1バイト文字として出力 |
| `uc` | スタック先頭をUnicodeコードポイントとしてUTF-8出力 |
| `nl` | 改行を出力 |
| `dump` | スタック全体を表示 |

## Design

この段階では、テトリスやゲーム固有命令は入れていません。
まずは「言語そのもの」の核として、以下だけを実装しています。

- 字句単位: `;` 区切りトークン
- 実行モデル: スタックVM
- 状態: スタック + 整数変数 + 汎用メモリ
- 演算: 四則演算 + 比較
- 出力: 数値出力 + 文字出力

条件分岐・ラベル・ジャンプまで実装済みなので、ループを含む汎用的な処理を書けます。

## Loop example

```txt
i,1;s,i;
i,0;s,sum;
lb,loop;
g,i;i,5;le;jz,end;
g,sum;g,i;add;s,sum;
g,i;i,1;add;s,i;
jmp,loop;
lb,end;
g,sum;out;
```

出力: `15`

## Generic memory / text output example

AIPL itself does not know anything about Tetris.
The VM only provides generic memory and character output.

```txt
i,100;i,65;mset;
i,100;mget;emit;nl;
```

This stores ASCII `A` in memory address `100`, reads it, and emits it.

## Tetris example written in AIPL

`examples/tetris.aipl` builds a 10x20 board in generic memory, writes block characters into cells, and renders the board with loops.
There are no Tetris-specific VM tokens such as `spawn`, `rotate`, `drop`, or `lineclear`.

```bash
./aipl examples/tetris.aipl
./aipl examples/tetris_unicode.aipl
```

Sample output:

```txt
+----------+
|..........|
|..........|
|....ss....|
|...ss.....|
...
|........I.|
|......L.I.|
|...T..L.I.|
|OOTTT.LLI.|
|OO........|
+----------+
```

## Unicode rendering example

`uc` is generic Unicode output, not a Tetris-specific feature.
It allows AIPL programs to render richer text UIs.

```txt
i,0x1F7E6;uc;nl;
```

Output:

```txt
🟦
```

`examples/tetris_unicode.aipl` uses only generic memory, branches, loops, and `uc` to render a clearer Tetris-like board:

```txt
⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜
⬜⬛⬛⬛⬛⬛⬛⬛⬛⬛⬛⬜
⬜⬛⬛⬛⬛🟩🟩⬛⬛⬛⬛⬜
⬜⬛⬛⬛🟩🟩⬛⬛⬛⬛⬛⬜
...
⬜🟨🟨🟪🟪🟪⬛🟧🟧🟦⬛⬜
⬜🟨🟨⬛⬛⬛⬛⬛⬛⬛⬛⬜
⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜⬜
```
