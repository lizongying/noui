/*
 * noui WASM 组件渲染演示（浏览器端）
 *
 * 用 Zig 编译为 wasm32-freestanding，不依赖 libc / Emscripten 运行时：
 *   zig cc -target wasm32-freestanding -nostdlib -O2 \
 *     -Wl,--no-entry -Wl,--export-memory -Wl,--export-all \
 *     -Wl,--allow-undefined -o static/wasm/noui-demo.wasm wasm/noui-demo.c
 *
 * 本模块复刻 noui 的绘制 FFI 形态（标量参数 + 颜色 0xRRGGBBAA），
 * 由 JS 侧提供画布后端：clear / rect / text。所有几何单位是 px（f32）。
 */

/* ---- JS 导入：画布后端 ---- */
__attribute__((import_module("env"), import_name("noui_clear")))
void noui_clear(unsigned int color);

__attribute__((import_module("env"), import_name("noui_rect")))
void noui_rect(float x, float y, float w, float h, unsigned int color);

__attribute__((import_module("env"), import_name("noui_text")))
void noui_text(float x, float y, float size, unsigned int color);

/* ---- noui 配色（与 main.no 常量一致） ---- */
#define C_BG      0x1e1e28ffu
#define C_PANEL   0x2a2a3affu
#define C_BTN     0x4a90e2ffu
#define C_BTN_HV  0x6aa5f5ffu
#define C_TEXT    0xe8e8f0ffu
#define C_ACCENT  0x50c878ffu
#define C_MUTED   0x9aa0b4ffu
#define C_TRACK   0x3a3a4affu
#define C_DANGER  0xe5484dffu
#define C_WARN    0xe8a33dffu

/* ---- 状态 ---- */
static int g_component = 0;   /* 当前组件 id */
static int g_value = 50;      /* 主数值（slider/progress/rating） */
static int g_toggle = 0;      /* 开关 / 勾选 */
static int g_hover = 0;       /* 指针命中 */
static char g_text[128];      /* JS 写入的显示文本（UTF-8） */
static int g_text_len = 0;

/* 导出文本缓冲区地址，JS 直接写 wasm memory */
__attribute__((export_name("text_buf")))
int text_buf(void) { return (int)(long)g_text; }

__attribute__((export_name("set_text_len")))
void set_text_len(int n) { g_text_len = n; if (n > 127) g_text_len = 127; if (g_text_len < 0) g_text_len = 0; }

__attribute__((export_name("set_component")))
void set_component(int id) { g_component = id; g_value = 50; g_toggle = 0; g_hover = 0; }

__attribute__((export_name("component")))
int component(void) { return g_component; }

__attribute__((export_name("set_value")))
void set_value(int v) { g_value = v; }

__attribute__((export_name("value")))
int value(void) { return g_value; }

__attribute__((export_name("toggle")))
int toggle(void) { return g_toggle; }

__attribute__((export_name("set_hover")))
void set_hover(int h) { g_hover = h; }

/* 点击命中：更新状态，返回 1 表示命中 */
__attribute__((export_name("click")))
int click(float x, float y) {
    /* 主交互区 x:40..440, y:150..210 */
    if (x >= 40.0f && x <= 440.0f && y >= 150.0f && y <= 210.0f) {
        if (g_component == 2 || g_component == 3 || g_component == 4) {
            g_toggle = 1 - g_toggle;
        } else if (g_component == 5 || g_component == 6 || g_component == 9) {
            int pct = (int)((x - 40.0f) * 100.0f / 400.0f);
            g_value = pct < 0 ? 0 : (pct > 100 ? 100 : pct);
        } else if (g_component == 10) {
            int star = (int)((x - 40.0f) / 40.0f) + 1;
            g_value = star < 1 ? 1 : (star > 5 ? 5 : star);
        } else {
            g_value = (g_value + 1) % 101;
        }
        return 1;
    }
    return 0;
}

/* ---- 绘制原语（基于 clear/rect/text） ---- */
static void panel(float x, float y, float w, float h) {
    noui_rect(x, y, w, h, C_PANEL);
}
static void bar(float x, float y, float w, float h, unsigned int col) {
    noui_rect(x, y, w, h, col);
}
static void label(float x, float y, float size, unsigned int col) {
    noui_text(x, y, size, col);
}

/* 公共标题区 */
static void head(void) {
    noui_clear(C_BG);
    panel(16.0f, 16.0f, 448.0f, 60.0f);
    label(32.0f, 36.0f, 16.0f, C_TEXT);
    bar(32.0f, 62.0f, 96.0f, 3.0f, C_ACCENT);
}

/* 状态脚注 */
static void foot(void) {
    panel(16.0f, 228.0f, 448.0f, 60.0f);
    label(32.0f, 246.0f, 12.0f, C_MUTED);
    label(32.0f, 264.0f, 12.0f, C_ACCENT);
}

__attribute__((export_name("render")))
void render(void) {
    head();
    int c = g_component;

    if (c == 0) {                      /* button */
        panel(40.0f, 150.0f, 400.0f, 60.0f);
        bar(40.0f, 150.0f, 400.0f, 60.0f, g_hover ? C_BTN_HV : C_BTN);
        label(196.0f, 170.0f, 16.0f, 0xffffffffu);
    } else if (c == 1) {               /* badge / tag */
        bar(40.0f, 160.0f, 150.0f, 40.0f, C_ACCENT);
        label(70.0f, 172.0f, 14.0f, 0xffffffffu);
        bar(210.0f, 160.0f, 150.0f, 40.0f, C_BTN);
        label(240.0f, 172.0f, 14.0f, 0xffffffffu);
    } else if (c == 2) {               /* checkbox */
        bar(40.0f, 160.0f, 28.0f, 28.0f, C_TRACK);
        if (g_toggle) bar(46.0f, 166.0f, 16.0f, 16.0f, C_ACCENT);
        label(82.0f, 166.0f, 15.0f, C_TEXT);
    } else if (c == 3) {               /* switch */
        bar(40.0f, 162.0f, 56.0f, 26.0f, g_toggle ? C_BTN : C_TRACK);
        bar(g_toggle ? 66.0f : 42.0f, 164.0f, 22.0f, 22.0f, 0xffffffffu);
        label(110.0f, 166.0f, 15.0f, C_TEXT);
    } else if (c == 4) {               /* input */
        bar(40.0f, 150.0f, 400.0f, 60.0f, C_PANEL);
        bar(40.0f, 150.0f, 400.0f, 60.0f, 0x3a3a4affu);
        label(56.0f, 170.0f, 15.0f, C_TEXT);
        bar(56.0f, 194.0f, 2.0f, 14.0f, C_BTN);
    } else if (c == 5 || c == 6) {     /* slider / progress */
        bar(40.0f, 174.0f, 400.0f, 12.0f, C_TRACK);
        bar(40.0f, 174.0f, (float)(g_value * 4), 12.0f, C_BTN);
        bar(38.0f + (float)(g_value * 4), 168.0f, 6.0f, 24.0f, C_TEXT);
    } else if (c == 7) {               /* chart */
        bar(40.0f, 210.0f, 400.0f, 2.0f, C_MUTED);
        bar(40.0f, 150.0f, 2.0f, 62.0f, C_MUTED);
        bar(70.0f, 174.0f, 36.0f, 36.0f, C_BTN);
        bar(130.0f, 162.0f, 36.0f, 48.0f, C_ACCENT);
        bar(190.0f, 182.0f, 36.0f, 28.0f, C_WARN);
        bar(250.0f, 154.0f, 36.0f, 56.0f, C_DANGER);
        bar(310.0f, 168.0f, 36.0f, 42.0f, C_BTN_HV);
    } else if (c == 8) {               /* table */
        int r, col;
        for (r = 0; r < 3; r++) {
            for (col = 0; col < 3; col++) {
                unsigned int bg = (r == 0) ? C_BTN : ((r & 1) ? C_PANEL : C_TRACK);
                bar(40.0f + (float)col * 134.0f, 150.0f + (float)r * 20.0f, 130.0f, 18.0f, bg);
            }
        }
    } else if (c == 9) {               /* alert */
        bar(40.0f, 150.0f, 6.0f, 60.0f, C_WARN);
        panel(46.0f, 150.0f, 394.0f, 60.0f);
        label(64.0f, 172.0f, 15.0f, C_TEXT);
        bar(410.0f, 168.0f, 16.0f, 16.0f, C_MUTED);
    } else if (c == 10) {              /* rating */
        label(40.0f, 168.0f, 28.0f, C_WARN);
        bar(40.0f, 202.0f, (float)(g_value * 40), 3.0f, C_WARN);
    } else if (c == 11) {              /* spinner */
        bar(220.0f, 160.0f, 40.0f, 40.0f, C_TRACK);
        bar(220.0f, 160.0f, 40.0f, 6.0f, C_BTN);
        bar(254.0f, 160.0f, 6.0f, 40.0f, C_ACCENT);
    } else if (c == 12) {              /* progress indeterminate */
        bar(40.0f, 172.0f, 400.0f, 16.0f, C_TRACK);
        bar(60.0f + (float)(g_value * 2), 172.0f, 120.0f, 16.0f, C_BTN_HV);
    } else {                           /* default leaf */
        panel(40.0f, 150.0f, 400.0f, 60.0f);
        label(56.0f, 172.0f, 15.0f, C_TEXT);
    }

    foot();
}
