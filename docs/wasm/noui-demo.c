/*
 * noui WASM 组件渲染演示（浏览器端）—— 覆盖全部 86 个组件
 *
 * 用 Zig 编译为 wasm32-freestanding，不依赖 libc / Emscripten 运行时：
 *   zig cc -target wasm32-freestanding -nostdlib -O2 \
 *     -Wl,--no-entry -Wl,--export-memory \
 *     -o static/wasm/noui-demo.wasm wasm/noui-demo.c
 *
 * 模块复刻 noui 的绘制 FFI 形态（标量参数 + 颜色 0xRRGGBBAA），
 * 由 JS 侧提供画布后端：clear / rect / text。几何单位是 px（f32）。
 *
 * 每个组件由 (shape, component id) 二元组驱动：
 *   - shape 0..20 决定视觉族（按钮 / 输入框 / 表格 / 弹层 …）
 *   - component id 0..85 用于按序选色，让同族组件也有区分
 */

/* ---- JS 导入：画布后端 ---- */
__attribute__((import_module("env"), import_name("noui_clear")))
void noui_clear(unsigned int color);

__attribute__((import_module("env"), import_name("noui_rect")))
void noui_rect(float x, float y, float w, float h, unsigned int color);

/* text 直接读 wasm 线性内存，支持任意缓冲区 */
__attribute__((import_module("env"), import_name("noui_text")))
void noui_text(float x, float y, float size, unsigned int color, int ptr, int len);

/* ---- noui 配色（与 main.no 一致） ---- */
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
static int g_component = 0;
static int g_shape = 0;
static int g_value = 50;
static int g_toggle = 0;
static int g_hover = 0;
static char g_text[128];
static int g_text_len = 0;
static char g_text2[160];
static int g_text2_len = 0;

__attribute__((export_name("text_buf")))
int text_buf(void) { return (int)(long)g_text; }
__attribute__((export_name("set_text_len")))
void set_text_len(int n) { g_text_len = n < 0 ? 0 : (n > 127 ? 127 : n); }

__attribute__((export_name("text2_buf")))
int text2_buf(void) { return (int)(long)g_text2; }
__attribute__((export_name("set_text2_len")))
void set_text2_len(int n) { g_text2_len = n < 0 ? 0 : (n > 159 ? 159 : n); }

__attribute__((export_name("set_component")))
void set_component(int id) { g_component = id; g_value = 50; g_toggle = 0; g_hover = 0; }
__attribute__((export_name("component")))
int component(void) { return g_component; }

__attribute__((export_name("set_shape")))
void set_shape(int s) { g_shape = s; }
__attribute__((export_name("shape")))
int shape(void) { return g_shape; }

__attribute__((export_name("set_value")))
void set_value(int v) { g_value = v; }
__attribute__((export_name("value")))
int value(void) { return g_value; }

__attribute__((export_name("toggle")))
int toggle(void) { return g_toggle; }
__attribute__((export_name("set_hover")))
void set_hover(int h) { g_hover = h; }

/* 点击主交互区（40..440 × 148..212）：按视觉族更新状态 */
__attribute__((export_name("click")))
int click(float x, float y) {
    if (x < 40.0f || x > 440.0f || y < 148.0f || y > 212.0f) return 0;
    int s = g_shape;
    if (s == 3 || s == 4 || s == 15) {          /* checkbox / switch / overlay */
        g_toggle = 1 - g_toggle;
    } else if (s == 6 || s == 20 || s == 17) {  /* slider / plot / picker */
        int pct = (int)((x - 40.0f) * 100.0f / 400.0f);
        g_value = pct < 0 ? 0 : (pct > 100 ? 100 : pct);
    } else if (s == 11) {                       /* tabs / pagination / rating */
        int step = (int)((x - 40.0f) / 56.0f) + 1;
        g_value = step < 1 ? 1 : (step > 7 ? 7 : step);
    } else {
        g_value = (g_value + 1) % 101;
    }
    return 1;
}

/* ---- 绘制原语 ---- */
static unsigned int pick(void) {
    unsigned int cols[6] = { C_BTN, C_ACCENT, C_WARN, C_DANGER, C_BTN_HV, C_MUTED };
    return cols[g_component % 6];
}
static void box(float x, float y, float w, float h, unsigned int c) { noui_rect(x,y,w,h,c); }
static void txt(float x, float y, float size, unsigned int c, char *buf, int len) {
    noui_text(x, y, size, c, (int)(long)buf, len);
}
static void label(float x, float y, float size, unsigned int c) { txt(x,y,size,c,g_text,g_text_len); }
static void label2(float x, float y, float size, unsigned int c) { txt(x,y,size,c,g_text2,g_text2_len); }

static void head(void) {
    noui_clear(C_BG);
    box(16,16,448,58,C_PANEL);
    label(32,26,15,C_TEXT);
    box(32,56,72,3,pick());
}
static void foot(void) {
    box(16,232,448,52,C_PANEL);
    label2(32,246,12,C_MUTED);
    box(32,270,40,3,C_ACCENT);
}

/* 0 label / text-node / marker / empty */
static void shape_label(void) {
    label(48,162,20,C_TEXT);
    box(48,196,160,2,pick());
}
/* 1 button */
static void shape_button(void) {
    box(140,150,200,60,g_hover ? C_BTN_HV : pick());
    label(178,170,16,0xffffffffu);
}
/* 2 badge / tag / kbd / link / breadcrumb / toolbar / status-bar */
static void shape_chip(void) {
    box(48,162,110,36,pick());
    label(64,172,13,0xffffffffu);
    box(172,162,110,36,C_TRACK);
    label(188,172,13,C_MUTED);
    box(296,162,110,36,C_PANEL);
}
/* 3 checkbox / radio */
static void shape_check(void) {
    box(140,162,28,28,C_TRACK);
    if (g_toggle) box(146,168,16,16,pick());
    label(180,168,15,C_TEXT);
}
/* 4 switch */
static void shape_switch(void) {
    box(150,162,56,26,g_toggle ? pick() : C_TRACK);
    box(g_toggle ? 176 : 152,164,22,22,0xffffffffu);
    label(218,168,15,C_TEXT);
}
/* 5 input / textarea / search / select / combobox / otp / number / searchable-list */
static void shape_field(void) {
    box(48,150,384,60,C_PANEL);
    box(48,150,384,60,C_TRACK);
    label(64,158,12,C_MUTED);
    label(64,178,15,C_TEXT);
    box(64,202,2,14,pick());
}
/* 6 slider / progress / skeleton / shimmer */
static void shape_bar(void) {
    box(48,172,384,12,C_TRACK);
    box(48,172,(float)(g_value*3)+12,12,pick());
    box(46+g_value*3,166,6,24,C_TEXT);
}
/* 7 chart */
static void shape_chart(void) {
    box(48,210,384,2,C_MUTED);
    box(48,148,2,64,C_MUTED);
    box(72,174,44,36,pick());
    box(136,160,44,50,C_ACCENT);
    box(200,182,44,28,C_WARN);
    box(264,154,44,56,C_DANGER);
    box(328,168,44,42,C_BTN_HV);
}
/* 8 table / grid */
static void shape_grid(void) {
    int r,c;
    for (r=0;r<3;r++) for (c=0;c<4;c++) {
        unsigned int bg = r==0 ? pick() : ((r&1)?C_PANEL:C_TRACK);
        box(48+(float)c*96,150+(float)r*20,94,18,bg);
    }
}
/* 9 icon / avatar / sprite */
static void shape_icon(void) {
    box(200,152,80,56,C_PANEL);
    box(216,164,48,32,pick());
    label(216,168,14,0xffffffffu);
}
/* 10 spinner */
static void shape_spinner(void) {
    box(224,158,32,32,C_TRACK);
    box(224,158,32,6,pick());
    box(250,158,6,32,C_ACCENT);
    box(224,184,32,6,C_MUTED);
}
/* 11 tabs / pagination / stepper / rating / carousel */
static void shape_cells(void) {
    int i;
    for (i=0;i<5;i++) {
        unsigned int bg = (i+1)==g_value ? pick() : C_TRACK;
        box(48+(float)i*76,162,68,36,bg);
        box(60+(float)i*76,172,44,4,(bg==C_TRACK)?C_MUTED:0xffffffffu);
    }
}
/* 12 alert / message / notification */
static void shape_banner(void) {
    box(48,150,6,60,pick());
    box(54,150,378,60,C_PANEL);
    label(72,160,15,C_TEXT);
    label(72,182,12,C_MUTED);
    box(400,164,16,16,C_TRACK);
}
/* 13 panel containers */
static void shape_panel(void) {
    box(48,148,384,64,C_PANEL);
    box(48,148,384,2,pick());
    box(48,210,384,2,pick());
    box(48,148,2,64,pick());
    box(430,148,2,64,pick());
    box(64,166,120,8,C_TRACK);
    box(64,184,200,8,C_TRACK);
}
/* 14 rows: list / tree / accordion / history / inspector / sidebar / menu … */
static void shape_rows(void) {
    int i;
    for (i=0;i<4;i++) {
        unsigned int bg = i==0 ? pick() : (i&1 ? C_PANEL : C_TRACK);
        box(48,148+(float)i*16,384,15,bg);
        box(56,152+(float)i*16,(float)(60+i*40),4,(i==0)?0xffffffffu:C_MUTED);
    }
}
/* 15 overlay: dialog / popover / tooltip / sheet / command / native-menu */
static void shape_overlay(void) {
    box(48,148,384,64,C_PANEL);
    box(48,148,384,3,pick());
    label(64,156,14,C_TEXT);
    box(64,178,260,6,C_TRACK);
    box(64,190,180,6,C_TRACK);
    box(360,186,56,20,g_toggle ? pick() : C_TRACK);
}
/* 16 code: editor / highlighter / diff */
static void shape_code(void) {
    int i;
    for (i=0;i<4;i++) {
        box(48,148+(float)i*16,384,15,C_PANEL);
        box(52,152+(float)i*16,14,4,C_MUTED);
        box(72,152+(float)i*16,(float)(80+(i%3)*70),5,(i==1)?pick():C_MUTED);
    }
}
/* 17 color-picker / date-picker */
static void shape_picker(void) {
    box(48,148,180,64,C_PANEL);
    int i;
    for (i=0;i<6;i++) box(56+(float)i*28,158,24,24,pick());
    box(244,148,188,64,C_PANEL);
    box(256,164,164,6,C_TRACK);
    box(256,180,120,6,C_TRACK);
}
/* 18 attachment / bubble / speech / clipboard / index-path */
static void shape_mini(void) {
    box(48,158,36,36,pick());
    box(96,162,220,7,C_TRACK);
    box(96,180,160,7,C_TRACK);
    box(348,158,84,36,C_PANEL);
}
/* 19 separator / dock-grab */
static void shape_sep(void) {
    label(48,168,16,C_TEXT);
    box(48,198,384,2,pick());
    label(48,206,10,C_MUTED);
}
/* 20 plot */
static void shape_plot(void) {
    box(48,210,384,2,C_MUTED);
    box(220,148,2,64,C_MUTED);
    int i;
    for (i=0;i<5;i++) box(64+(float)i*72,168-(float)((i*13)%40),8,8,pick());
}

typedef void (*shape_fn)(void);
static const shape_fn SHAPES[21] = {
    shape_label, shape_button, shape_chip, shape_check, shape_switch,
    shape_field, shape_bar, shape_chart, shape_grid, shape_icon,
    shape_spinner, shape_cells, shape_banner, shape_panel, shape_rows,
    shape_overlay, shape_code, shape_picker, shape_mini, shape_sep,
    shape_plot
};

__attribute__((export_name("render")))
void render(void) {
    head();
    int s = g_shape;
    if (s < 0 || s > 20) s = 0;
    SHAPES[s]();
    foot();
}
