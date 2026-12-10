---
sidebar_position: 1
---

# noui とは

noui は [Nolang](https://github.com/lizongying/nolang) エコシステムの GPUI 風宣言的 UI フレームワークです。カーネルは Nolang で実装し、C shim が SDL3（Metal / Vulkan）を抽象化します。FFI で渡すのはスカラと文字列だけです。

- **90 の実装ステージ**、**151 のヘッドレステスト**。全スイートを CI でも検証しています。
- **86 個のコンポーネント**。基本・フォーム・ナビゲーション・オーバーレイ・データ表示・レイアウトの 6 分類。
- **2 つの描画バックエンド**：ソフトウェアレンダラと SDL_GPU。ウィンドウ、入力、テキスト、画像、マルチウィンドウに対応。
- **宣言的ビュー層**：コンポーネントツリー → Scene コマンドプール → SDL3 描画。
- **WASM オンラインデモ**：ローカルツールチェーンなしでブラウザ内でコンポーネントを描画（[WASM デモ](/docs/wasm) を参照）。

## 最短インストール

```bash
curl -fsSL https://raw.githubusercontent.com/lizongying/nolang/main/install.sh | sh
brew install llvm sdl3 sdl3_ttf          # macOS
cd noui && ./build-shims.sh && ./run.sh
```

## Nolang 依存として導入

```bash
no add noui:v0.1.10@github.com/lizongying/noui
```

```no
# あなたの view.no
# noui/src/components
# noui/src/dv

btn = no-button('Hello noui')
```

## ディレクトリ構成

```
noui/
├── workspace.noml          # ワークスペースルート定義
├── noui/                   # 同名の Nolang パッケージ
│   ├── main.no             # デモ入口（カウンタウィンドウ）
│   ├── package.noml        # パッケージ定義（link-libs / コンパイラバージョン）
│   ├── src/                # カーネル / コンポーネント / 宣言的ビュー / shim
│   └── tests/              # 151 件のヘッドレステスト
├── docs/                   # このサイト（Docusaurus）
└── .github/                # CI：テスト / リリース / docs デプロイ
```
