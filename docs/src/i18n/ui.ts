import useDocusaurusContext from '@docusaurus/useDocusaurusContext';

export type Locale = 'zh-Hans' | 'en' | 'ja' | 'ko';

export type UIStrings = {
  heroDesc: string;
  quickStart: string;
  wasmDemo: string;
  feature1Title: string;
  feature1Desc: string;
  feature2Title: string;
  feature2Desc: string;
  feature3Title: string;
  feature3Desc: string;
  feature4Title: string;
  feature4Desc: string;
  installTitle: string;
  installSubtitle: string;
  usageCodeTitle: string;
  galleryTitle: string;
  gallerySubtitle: string;
  viewCatalog: string;
  catAll: string;
  catBasic: string;
  catForm: string;
  catNav: string;
  catOverlay: string;
  catData: string;
  catDataShort: string;
  catLayout: string;
  close: string;
  demoTitle: string;
  demoDesc: string;
  loading: string;
  running: string;
  failed: string;
  searchPlaceholder: string;
  clickMe: string;
  callLabel: string;
  demoHeading: string;
  demoIntro: string;
  statusLabel: string;
  currentLabel: string;
  valueLabel: string;
  pickTitle: string;
};

const dict: Record<Locale, UIStrings> = {
  'zh-Hans': {
    heroDesc: 'noui：用 Nolang 重写 GPUI 精神内核的声明式 UI 框架，86 个组件、SDL3 双渲染后端、WASM 在线演示。',
    quickStart: '快速开始 · 5 分钟 ⏱️',
    wasmDemo: 'WASM 在线演示 🖥️',
    feature1Title: 'Nolang 内核',
    feature1Desc: '用 Nolang 实现 GPUI 精神内核：声明式视图、组件树、Scene 指令池，全程无 GC、内存安全。',
    feature2Title: '86 个组件',
    feature2Desc: '覆盖基础、表单、导航、覆盖层、数据展示与布局六大类，每个组件都有统一的 no-* 构造与属性 API。',
    feature3Title: 'SDL3 双后端',
    feature3Desc: 'Nolang 平台层直连 SDL3（无 C shim）：软件渲染器与 SDL_GPU 双管线，#{cstruct} 按布局传结构体。',
    feature4Title: '151 档测试',
    feature4Desc: '无头全量测试（dummy 驱动 + 帧闸），CI 同路验证，90 个实现阶段全部可复现。',
    installTitle: '安装',
    installSubtitle: '安装 Nolang 编译器与 SDL3/SDL3_ttf 系统依赖后即可运行。',
    usageCodeTitle: 'Nolang · 第一个组件树',
    galleryTitle: '组件画廊',
    gallerySubtitle: '全部 86 个组件，点击卡片查看构造函数与调用代码；完整 API 见组件目录。',
    viewCatalog: '查看完整组件目录 →',
    catAll: '全部', catBasic: '基础', catForm: '表单', catNav: '导航',
    catOverlay: '覆盖层', catData: '数据展示', catDataShort: '数据', catLayout: '布局',
    close: '关闭',
    demoTitle: 'WASM 组件演示',
    demoDesc: '在浏览器中运行 noui 全部 86 个组件的 WASM 渲染演示。',
    loading: '加载中…', running: '运行中', failed: '加载失败',
    searchPlaceholder: '搜索组件名 / kind / 调用…',
    demoHeading: 'WASM 组件演示 · 全部 86 个组件',
    demoIntro: '浏览器直接加载 noui-demo.wasm —— Zig freestanding 编译，无 libc / 无 Emscripten 运行时。C 侧只发标量绘制指令，JS 画布后端实现 clear / rect / text，与 noui 的 FFI 边界同构。每个组件按其 shape（0–20）渲染对应视觉族。',
    statusLabel: '状态：',
    currentLabel: '当前：',
    valueLabel: '主数值',
    pickTitle: '选择组件',

    clickMe: '点击我',
    callLabel: '调用',
  },
  en: {
    heroDesc: 'noui: a declarative UI framework reimplementing GPUI in Nolang — 86 components, dual SDL3 backends, and a live WASM demo.',
    quickStart: 'Quick start · 5 min ⏱️',
    wasmDemo: 'Live WASM demo 🖥️',
    feature1Title: 'Nolang core',
    feature1Desc: 'GPUI ideas in Nolang: declarative views, component trees, scene command pools — GC-free and memory safe.',
    feature2Title: '86 components',
    feature2Desc: 'Six categories: basic, form, nav, overlay, data and layout. Every component has a uniform no-* constructor and property API.',
    feature3Title: 'Dual SDL3 backends',
    feature3Desc: 'Pure Nolang platform layer talks to SDL3 directly (no C shim): software renderer and SDL_GPU pipelines with #{cstruct} layouts.',
    feature4Title: '151 test cases',
    feature4Desc: 'Headless full-suite testing (dummy driver + frame gate), mirrored in CI; 90 implementation stages are reproducible.',
    installTitle: 'Installation',
    installSubtitle: 'Install the Nolang compiler and SDL3/SDL3_ttf system dependencies, then run.',
    usageCodeTitle: 'Nolang · your first component tree',
    galleryTitle: 'Component gallery',
    gallerySubtitle: 'All 86 components — click a card to see its constructor and call code. Full API in the catalog.',
    viewCatalog: 'View the full component catalog →',
    catAll: 'All', catBasic: 'Basic', catForm: 'Form', catNav: 'Navigation',
    catOverlay: 'Overlay', catData: 'Data display', catDataShort: 'Data', catLayout: 'Layout',
    close: 'Close',
    demoTitle: 'WASM component demo',
    demoDesc: 'Run all 86 noui components in the browser through the WASM renderer.',
    loading: 'Loading…', running: 'Running', failed: 'Load failed',
    searchPlaceholder: 'Search name / kind / call…',
    demoHeading: 'WASM component demo · all 86 components',
    demoIntro: 'The browser loads noui-demo.wasm directly — built with Zig freestanding, no libc and no Emscripten runtime. The C side emits scalar draw commands; the JS canvas backend implements clear / rect / text, mirroring noui FFI. Each component renders its visual family by shape (0–20).',
    statusLabel: 'Status:',
    currentLabel: 'Current:',
    valueLabel: 'Value',
    pickTitle: 'Pick a component',

    clickMe: 'Click me',
    callLabel: 'Call',
  },
  ja: {
    heroDesc: 'noui：Nolang で GPUI の思想を実装した宣言的 UI フレームワーク。86 コンポーネント、SDL3 デュアルバックエンド、WASM デモ付き。',
    quickStart: 'クイックスタート · 5 分 ⏱️',
    wasmDemo: 'WASM オンラインデモ 🖥️',
    feature1Title: 'Nolang コア',
    feature1Desc: '宣言的ビュー、コンポーネントツリー、Scene コマンドプールを Nolang で実装。GC なしでメモリ安全。',
    feature2Title: '86 個のコンポーネント',
    feature2Desc: '基本・フォーム・ナビ・オーバーレイ・データ・レイアウトの 6 分類。すべて統一された no-* API を持ちます。',
    feature3Title: 'SDL3 デュアルバックエンド',
    feature3Desc: 'Nolang プラットフォーム層が SDL3 へ直結（C shim なし）：ソフトウェアレンダラと SDL_GPU の 2 系統。',
    feature4Title: '151 件のテスト',
    feature4Desc: 'ヘッドレス全量テスト（dummy ドライバ＋フレームゲート）を CI でも検証。90 実装ステージを再現可能。',
    installTitle: 'インストール',
    installSubtitle: 'Nolang コンパイラと SDL3/SDL3_ttf 依存関係をインストールして実行します。',
    usageCodeTitle: 'Nolang · 最初のコンポーネントツリー',
    galleryTitle: 'コンポーネントギャラリー',
    gallerySubtitle: '全 86 コンポーネント。カードをクリックするとコンストラクタと呼び出しコードを表示します。',
    viewCatalog: 'コンポーネント一覧を見る →',
    catAll: 'すべて', catBasic: '基本', catForm: 'フォーム', catNav: 'ナビゲーション',
    catOverlay: 'オーバーレイ', catData: 'データ表示', catDataShort: 'データ', catLayout: 'レイアウト',
    close: '閉じる',
    demoTitle: 'WASM コンポーネントデモ',
    demoDesc: 'ブラウザで noui の全 86 コンポーネントを WASM レンダラで実行します。',
    loading: '読み込み中…', running: '動作中', failed: '読み込み失敗',
    searchPlaceholder: '名前 / kind / 呼び出しを検索…',
    demoHeading: 'WASM コンポーネントデモ · 全 86 個',
    demoIntro: 'ブラウザが noui-demo.wasm を直接読み込みます。Zig freestanding ビルドで libc / Emscripten ランタイムは不要。C 側はスカラ描画命令のみを送り、JS キャンバスが clear / rect / text を実装します。各コンポーネントは shape（0–20）で視覚ファミリを描画します。',
    statusLabel: '状態：',
    currentLabel: '現在：',
    valueLabel: '主値',
    pickTitle: 'コンポーネントを選択',

    clickMe: 'クリックして',
    callLabel: '呼び出し',
  },
  ko: {
    heroDesc: 'noui: Nolang로 GPUI의 철학을 구현한 선언적 UI 프레임워크. 86개 컴포넌트, SDL3 이중 백엔드, WASM 데모를 제공합니다.',
    quickStart: '빠른 시작 · 5분 ⏱️',
    wasmDemo: 'WASM 온라인 데모 🖥️',
    feature1Title: 'Nolang 코어',
    feature1Desc: '선언적 뷰, 컴포넌트 트리, Scene 명령 풀을 Nolang로 구현. GC 없이 메모리 안전.',
    feature2Title: '86개 컴포넌트',
    feature2Desc: '기본·폼·내비게이션·오버레이·데이터·레이아웃 6개 분류. 모두 동일한 no-* API를 사용합니다.',
    feature3Title: 'SDL3 이중 백엔드',
    feature3Desc: 'Nolang 플랫폼 계층이 SDL3에 직접 연결(C shim 없음): 소프트웨어 렌더러와 SDL_GPU 파이프라인.',
    feature4Title: '151개 테스트',
    feature4Desc: '헤드리스 전체 테스트(dummy 드라이버 + 프레임 게이트)를 CI에서도 검증. 90개 구현 단계 재현 가능.',
    installTitle: '설치',
    installSubtitle: 'Nolang 컴파일러와 SDL3/SDL3_ttf 의존성을 설치한 뒤 실행합니다.',
    usageCodeTitle: 'Nolang · 첫 번째 컴포넌트 트리',
    galleryTitle: '컴포넌트 갤러리',
    gallerySubtitle: '전체 86개 컴포넌트. 카드를 클릭하면 생성자와 호출 코드를 볼 수 있습니다.',
    viewCatalog: '전체 컴포넌트 목록 보기 →',
    catAll: '전체', catBasic: '기본', catForm: '폼', catNav: '내비게이션',
    catOverlay: '오버레이', catData: '데이터 표시', catDataShort: '데이터', catLayout: '레이아웃',
    close: '닫기',
    demoTitle: 'WASM 컴포넌트 데모',
    demoDesc: '브라우저에서 noui의 전체 86개 컴포넌트를 WASM 렌더러로 실행합니다.',
    loading: '불러오는 중…', running: '실행 중', failed: '불러오기 실패',
    searchPlaceholder: '이름 / kind / 호출 검색…',
    demoHeading: 'WASM 컴포넌트 데모 · 전체 86개',
    demoIntro: '브라우저가 noui-demo.wasm을 직접 불러옵니다. Zig freestanding 빌드로 libc / Emscripten 런타임이 필요 없습니다. C측은 스칼라 그리기 명령만 보내고 JS 캔버스가 clear / rect / text를 구현합니다. 각 컴포넌트는 shape(0–20)에 따라 시각 계열을 그립니다.',
    statusLabel: '상태:',
    currentLabel: '현재:',
    valueLabel: '주 값',
    pickTitle: '컴포넌트 선택',

    clickMe: '클릭하세요',
    callLabel: '호출',
  },
};

export function useUI(): UIStrings {
  const { i18n } = useDocusaurusContext();
  const locale = (i18n?.currentLocale ?? 'zh-Hans') as Locale;
  return dict[locale] ?? dict['zh-Hans'];
}
