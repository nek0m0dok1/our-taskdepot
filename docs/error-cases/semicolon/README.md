
# セミコロン忘れによるコンパイルエラー

## 1. エラーの概要

C言語では、通常、文の末尾にセミコロン `;` が必要です。
セミコロンを忘れると、コンパイルエラーが発生します。

## 2. エラーが発生するコード

ファイル名：`missing_semicolon.c`

```c
#include <stdio.h>

int main(void) {
  printf("Hello, world!\n");
  return 0
}
```

## 3. コンパイルコマンド

```powershell
& .\.tools\llvm-mingw\bin\clang.exe -std=c23 -Wall -Wextra .\docs\error-cases\semicolon\missing_semicolon.c -o .\docs\error-cases\semicolon\missing_semicolon.exe
```

## 4. Clangのエラー出力

```text
missing_semicolon.c:5:11: error: expected ';' after return statement
    5 |   return 0
      |           ^
      |           ;
1 error generated.
```

## 5. エラーの解説

- `5:11`：5行目の11列目付近を示しています。
- `expected ';'`：セミコロンが必要という意味です。
- `after return statement`：return文の後にセミコロンが必要という意味です。
- `^`：エラーがある位置を示しています。

この例では、5行目の `return 0` の末尾にセミコロン `;` がないことが原因です。

## 6. 修正後のコード

ファイル名：`fixed_semicolon.c`

```c
#include <stdio.h>

int main(void) {
  printf("Hello, world!\n");
  return 0;
}
```

## 7. 修正後の確認結果

修正後のコードをClangでコンパイルし、実行できることを確認しました。

実行結果：

```text
Hello, world!
```

## 8. 初心者向けの対処方法

`expected ';'` というエラーが表示された場合は、エラーが示す行の文末にセミコロン `;` があるか確認しましょう。

また、エラーの位置だけでなく、その直前の行も確認すると原因を見つけやすくなります。
