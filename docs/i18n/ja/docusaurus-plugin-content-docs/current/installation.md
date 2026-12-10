---
sidebar_position: 2
---

# インストール

## 1. Nolang コンパイラをインストール

```bash
curl -fsSL https://raw.githubusercontent.com/lizongying/nolang/main/install.sh | sh
```

確認：

```bash
no version
```

コンパイラは環境変数で明示指定することもできます：

```bash
NO=/path/to/no ./scripts/run-noui-tests.sh
```

noui はコンパイラバージョン `v0.4.51` に固定されています（`noui/package.noml` を参照）。

## 2. システム依存

### macOS

```bash
brew install llvm sdl3 sdl3_ttf
```

デフォルトのプレフィックスは `/opt/homebrew`（Apple Silicon）です。ヘッダが見つからない場合は確認してください：

```bash
ls /opt/homebrew/include/SDL3/SDL.h
ls /opt/homebrew/include/SDL3_ttf/SDL_ttf.h
```

### Linux / Windows

- CI は `zig` によるクロスコンパイルで SDL3 / SDL3_ttf / zlib をソースからビルドします。`noui/scripts/build-cross.sh` を参照。
- リリースには 6 プラットフォーム向け demo アセット（darwin / linux / windows × amd64 / arm64）と実行時 DLL が含まれます。

## 3. C shim をビルド

```bash
cd noui
./build-shims.sh
```

成果物は `noui/dist/` に置かれます：

- `libnoui-shim.a`（SDL_Render + TTF）
- `libnoui-gpu-shim.a`（SDL_GPU）

## 4. 全テストを実行

```bash
./scripts/run-noui-tests.sh            # 全 151 件
./scripts/run-noui-tests.sh tests/dv.no  # 単一ファイル
```

テストは dummy 映像 / 音声ドライバとフレームゲートを使うため、実際のウィンドウは不要です。

## 5. ウィンドウ demo を実行

```bash
./run.sh
```

480×320 のカウンタウィンドウが開きます。`-` / `+` で数字を操作し、ESC で終了します。

## 6. プロジェクトから noui を参照

GitHub Release から AST パッケージをダウンロードして依存を追加します：

```bash
no add noui:v0.1.10@github.com/lizongying/noui
```

ソースでモジュールをインポートします（`#` は Nolang のモジュールインポート接頭辞）：

```no
# noui/src/components
# noui/src/dv
# noui/src/app

hello = no-label('Hello, noui')
```
