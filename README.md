# our-taskdepot

our-taskdepot は、C言語を学び始めた人が、コンパイルエラーを読んで自分で直せるようになるための Windows アプリです。

## どんなときに使う？

C言語の課題や練習問題でコードを書いたあと、英文のエラーメッセージだけでは原因が分からないときに使うことを想定しています。

公開版では、`.c` ファイルを開くか、入力欄にコードを書いたり貼り付けたりしてコンパイルできる予定です。エラーが出た場所、メッセージの意味、考えられる原因を日本語で確認できます。

## 入手方法

現在は開発中で、利用者向けの配布版はまだ公開していません。コンパイル処理は実装済みで、操作画面と日本語のエラー解説は開発予定です。

- 対応予定の環境は Windows 11（x64）です。
- 配布版の公開状況は [GitHub Releases](https://github.com/nek0m0dok1/our-taskdepot/releases) で確認できます。
- 配布 ZIP を入手したら、内容をまとめて展開して `taskdepot_gui.exe` を起動します。利用者向けの手順に、`git clone`、`setup.cmd`、Visual Studio のインストールは含まれません。

## 開発に参加する方へ

環境構築、ビルド、テストの手順は [開発ガイド](docs/development.md) にまとめています。

## ローカルでの起動方法

Windows 11（x64）で、初回は[開発ガイドの初回セットアップ](docs/development.md#初回セットアップ)に従って `setup.cmd` を実行します。セットアップで Debug ビルドが作成されます。

リポジトリのルートを開いた PowerShell で、次のコマンドを実行します。起動すると「C言語エラー解説ツール」のソースコード入力画面が表示されます。

```powershell
.\build\Debug\taskdepot_gui.exe
```

ソースを変更した場合は、CMake 4.2 以降が使える PowerShell で `cmake --build --preset default --target taskdepot_gui` を実行してから起動します。
