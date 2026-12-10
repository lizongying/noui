---
sidebar_position: 2
---

# 설치

## 1. Nolang 컴파일러 설치

```bash
curl -fsSL https://raw.githubusercontent.com/lizongying/nolang/main/install.sh | sh
```

확인:

```bash
no version
```

환경 변수로 컴파일러를 명시할 수도 있습니다:

```bash
NO=/path/to/no ./scripts/run-noui-tests.sh
```

noui는 컴파일러 버전 `v0.4.51`로 고정되어 있습니다(`noui/package.noml` 참조).

## 2. 시스템 의존성

### macOS

```bash
brew install llvm sdl3 sdl3_ttf
```

기본 접두사는 `/opt/homebrew`(Apple Silicon)입니다. 헤더를 찾을 수 없다면 확인하세요:

```bash
ls /opt/homebrew/include/SDL3/SDL.h
ls /opt/homebrew/include/SDL3_ttf/SDL_ttf.h
```

### Linux / Windows

- CI는 `zig` 교차 컴파일로 SDL3 / SDL3_ttf / zlib을 소스에서 빌드합니다. `noui/scripts/build-cross.sh` 참조.
- 릴리스에는 6개 플랫폼용 데모 자산(darwin / linux / windows × amd64 / arm64)과 런타임 DLL이 포함됩니다.

## 3. C shim 빌드

```bash
cd noui
./build-shims.sh
```

결과물은 `noui/dist/`에 생성됩니다:

- `libnoui-shim.a` (SDL_Render + TTF)
- `libnoui-gpu-shim.a` (SDL_GPU)

## 4. 전체 테스트 실행

```bash
./scripts/run-noui-tests.sh            # 전체 151개
./scripts/run-noui-tests.sh tests/dv.no  # 단일 파일
```

테스트는 dummy 비디오 / 오디오 드라이버와 프레임 게이트를 사용하므로 실제 창이 필요 없습니다.

## 5. 창 데모 실행

```bash
./run.sh
```

480×320 카운터 창이 열립니다. `-` / `+`로 숫자를 조작하고 ESC로 종료합니다.

## 6. 프로젝트에서 noui 참조

GitHub Release에서 AST 패키지를 다운로드하고 의존성을 추가합니다:

```bash
no add noui:v0.1.10@github.com/lizongying/noui
```

소스에서 모듈을 임포트합니다(`#`는 Nolang 모듈 임포트 접두사):

```no
# noui/src/components
# noui/src/dv
# noui/src/app

hello = no-label('Hello, noui')
```
