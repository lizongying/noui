---
sidebar_position: 1
---

# noui 소개

noui는 [Nolang](https://github.com/lizongying/nolang) 생태계의 GPUI 스타일 선언적 UI 프레임워크입니다. 코어는 Nolang로 구현하고, C shim이 SDL3(Metal / Vulkan)를 추상화합니다. FFI는 스칼라와 문자열만 전달합니다.

- **90개 구현 단계**, **151개 헤드리스 테스트**. 전체 스위트를 CI에서도 검증합니다.
- **86개 컴포넌트**. 기본·폼·내비게이션·오버레이·데이터 표시·레이아웃 6개 분류.
- **2가지 렌더링 백엔드**: 소프트웨어 렌더러와 SDL_GPU. 창, 입력, 텍스트, 이미지, 멀티 윈도우 지원.
- **선언적 뷰 계층**: 컴포넌트 트리 → Scene 명령 풀 → SDL3 그리기.
- **WASM 온라인 데모**: 로컬 툴체인 없이 브라우저에서 컴포넌트를 렌더링([WASM 데모](/docs/wasm) 참조).

## 가장 빠른 설치

```bash
curl -fsSL https://raw.githubusercontent.com/lizongying/nolang/main/install.sh | sh
brew install llvm sdl3 sdl3_ttf          # macOS
cd noui && ./build-shims.sh && ./run.sh
```

## Nolang 의존성으로 추가

```bash
no add noui:v0.1.10@github.com/lizongying/noui
```

```no
# 당신의 view.no
# noui/src/components
# noui/src/dv

btn = no-button('Hello noui')
```

## 디렉터리 구조

```
noui/
├── workspace.noml          # 워크스페이스 루트 정의
├── noui/                   # 동일 이름의 Nolang 패키지
│   ├── main.no             # 데모 진입점(카운터 창)
│   ├── package.noml        # 패키지 매니페스트(link-libs / 컴파일러 버전)
│   ├── src/                # 코어 / 컴포넌트 / 선언적 뷰 / shim
│   └── tests/              # 151개 헤드리스 테스트
├── docs/                   # 이 사이트(Docusaurus)
└── .github/                # CI: 테스트 / 릴리스 / docs 배포
```
