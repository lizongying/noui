import React, { useCallback, useEffect, useRef, useState } from 'react';
import clsx from 'clsx';
import Layout from '@theme/Layout';
import Link from '@docusaurus/Link';
import useBaseUrl from '@docusaurus/useBaseUrl';
import Heading from '@theme/Heading';
import styles from './demo.module.css';

type WasmExports = {
  memory: WebAssembly.Memory;
  text_buf: () => number;
  set_text_len: (n: number) => void;
  set_component: (id: number) => void;
  component: () => number;
  set_value: (v: number) => void;
  value: () => number;
  toggle: () => number;
  set_hover: (h: number) => void;
  click: (x: number, y: number) => number;
  render: () => void;
};

const DEMOS = [
  { name: 'Button', cmp: 'cmp-button', call: "h = cmp-button('Click me')" },
  { name: 'Badge / Tag', cmp: 'cmp-badge', call: "h = cmp-badge('NEW')" },
  { name: 'Checkbox', cmp: 'cmp-checkbox', call: "h = cmp-checkbox('Enable notifications')" },
  { name: 'Switch', cmp: 'cmp-switch', call: "h = cmp-switch()\ncmp-set-value(h, 1)" },
  { name: 'Input', cmp: 'cmp-input', call: "h = cmp-input('请输入…')\ncmp-set-text(h, 'noui')" },
  { name: 'Slider', cmp: 'cmp-slider', call: "h = cmp-slider(0, 100)\ncmp-set-value(h, 42)" },
  { name: 'Progress', cmp: 'cmp-progress', call: "h = cmp-progress()\ncmp-set-value(h, 42)" },
  { name: 'Chart', cmp: 'cmp-chart', call: "h = cmp-chart()\nch-add-series(h, 5)" },
  { name: 'Table', cmp: 'cmp-table', call: 'h = cmp-table(3, 3)\ntbl-set-cell(h, 0, 0, "Name")' },
  { name: 'Alert', cmp: 'cmp-alert', call: "h = cmp-alert('注意：磁盘空间不足')" },
  { name: 'Rating', cmp: 'cmp-rating', call: 'h = cmp-rating(5)\ncmp-set-value(h, 4)' },
  { name: 'Spinner', cmp: 'cmp-spinner', call: 'h = cmp-spinner()' },
  { name: 'Skeleton', cmp: 'cmp-skeleton', call: 'h = cmp-skeleton()\nsk-set-lines(h, 3)' },
];

const W = 480;
const H = 300;
const rgba = (c: number) =>
  `rgba(${(c >>> 24) & 255},${(c >>> 16) & 255},${(c >>> 8) & 255},${((c & 255) / 255).toFixed(3)})`;

export default function Demo(): React.ReactElement {
  const canvasRef = useRef<HTMLCanvasElement>(null);
  const wasmRef = useRef<WasmExports | null>(null);
  const labelRef = useRef('');
  const [status, setStatus] = useState<'loading' | 'ready' | 'error'>('loading');
  const [error, setError] = useState('');
  const [active, setActive] = useState(0);
  const [value, setValue] = useState(50);
  const wasmUrl = useBaseUrl('/wasm/noui-demo.wasm');

  // Load the wasm once, wiring canvas draw callbacks as WASI-style imports.
  useEffect(() => {
    let cancelled = false;
    const canvas = canvasRef.current;
    if (!canvas) return;
    const ctx = canvas.getContext('2d');
    if (!ctx) return;
    const dpr = window.devicePixelRatio || 1;
    canvas.width = W * dpr;
    canvas.height = H * dpr;
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);

    fetch(wasmUrl)
      .then((r) => {
        if (!r.ok) throw new Error(`HTTP ${r.status} loading noui-demo.wasm`);
        return r.arrayBuffer();
      })
      .then((buf) =>
        WebAssembly.instantiate(buf, {
          env: {
            noui_clear: (color: number) => {
              ctx.fillStyle = rgba(color);
              ctx.fillRect(0, 0, W, H);
            },
            noui_rect: (x: number, y: number, w: number, h: number, color: number) => {
              ctx.fillStyle = rgba(color);
              ctx.fillRect(x, y, w, h);
            },
            noui_text: (x: number, y: number, size: number, color: number) => {
              const wasm = wasmRef.current;
              if (!wasm) return;
              const ptr = wasm.text_buf();
              const bytes = new Uint8Array(wasm.memory.buffer, ptr, 128);
              const text = new TextDecoder('utf-8').decode(bytes).replace(/\0+$/, '') || labelRef.current;
              ctx.fillStyle = rgba(color);
              ctx.font = `${size}px -apple-system, BlinkMacSystemFont, "Segoe UI", sans-serif`;
              ctx.textBaseline = 'top';
              ctx.fillText(text, x, y);
            },
          },
        })
      )
      .then((mod) => {
        if (cancelled) return;
        const ex = mod.instance.exports as unknown as WasmExports;
        wasmRef.current = ex;
        labelRef.current = DEMOS[0].name;
        ex.set_component(0);
        ex.render();
        setValue(ex.value());
        setStatus('ready');
      })
      .catch((e: unknown) => {
        if (cancelled) return;
        setStatus('error');
        setError(String(e));
      });
    return () => { cancelled = true; };
  }, []);

  const writeLabel = useCallback((wasm: WasmExports, text: string) => {
    labelRef.current = text;
    const ptr = wasm.text_buf();
    const bytes = new TextEncoder().encode(text);
    new Uint8Array(wasm.memory.buffer, ptr, 128).fill(0);
    new Uint8Array(wasm.memory.buffer, ptr, Math.min(bytes.length, 127)).set(bytes.subarray(0, 127));
    wasm.set_text_len(Math.min(bytes.length, 127));
  }, []);

  const selectDemo = (idx: number) => {
    const wasm = wasmRef.current;
    setActive(idx);
    if (!wasm) return;
    writeLabel(wasm, DEMOS[idx].name);
    wasm.set_component(idx);
    wasm.render();
    setValue(wasm.value());
  };

  const onCanvasClick = (e: React.MouseEvent<HTMLCanvasElement>) => {
    const wasm = wasmRef.current;
    if (!wasm) return;
    const rect = e.currentTarget.getBoundingClientRect();
    const x = ((e.clientX - rect.left) / rect.width) * W;
    const y = ((e.clientY - rect.top) / rect.height) * H;
    wasm.click(x, y);
    wasm.render();
    setValue(wasm.value());
  };

  const onSlider = (v: number) => {
    setValue(v);
    const wasm = wasmRef.current;
    if (wasm) { wasm.set_value(v); wasm.render(); }
  };

  return (
    <Layout title="WASM 组件演示" description="在浏览器中运行 noui 的 WASM 组件渲染器。">
      <div className={styles.page}>
        <header className={styles.header}>
          <Heading as="h1">WASM 组件演示</Heading>
          <p>
            浏览器直接加载 <code>noui-demo.wasm</code> —— Zig freestanding 编译，约 10 KB，
            无 libc / 无 Emscripten 运行时。C 侧只发标量绘制指令，JS 画布后端实现{' '}
            <code>clear / rect / text</code>，与 noui 的 FFI 边界同构。
          </p>
          <div className={styles.status}>
            状态：
            <span className={clsx(styles.badge, status === 'ready' && styles.ready, status === 'error' && styles.err)}>
              {status === 'loading' ? '加载中…' : status === 'ready' ? '运行中' : '加载失败'}
            </span>
            {error && <span className={styles.errorText}>{error}</span>}
          </div>
        </header>

        <div className={styles.grid}>
          <div className={styles.left}>
            <div className={styles.canvasFrame}>
              <canvas
                ref={canvasRef}
                onClick={onCanvasClick}
                className={styles.canvas}
                aria-label="noui wasm component renderer"
              />
            </div>
            <p className={styles.hint}>点击组件区域可交互：勾选、滑动、切换、评分。</p>
            <div className={styles.controls}>
              <label>
                主数值 <code>{value}</code>
                <input
                  type="range"
                  min={0}
                  max={100}
                  value={value}
                  onChange={(e) => onSlider(Number(e.target.value))}
                />
              </label>
            </div>
          </div>

          <div className={styles.right}>
            <Heading as="h2" className={styles.rightTitle}>选择组件</Heading>
            <div className={styles.list}>
              {DEMOS.map((d, idx) => (
                <button
                  key={d.cmp}
                  className={clsx(styles.item, active === idx && styles.itemActive)}
                  onClick={() => selectDemo(idx)}>
                  <span className={styles.itemName}>{d.name}</span>
                  <code className={styles.itemCmp}>{d.cmp}</code>
                </button>
              ))}
            </div>
            <div className={styles.codeBox}>
              <div className={styles.codeLabel}>Nolang 调用</div>
              <pre><code>{DEMOS[active].call}</code></pre>
            </div>
            <div className={styles.more}>
              <Link to="/docs/components/catalog">查看全部 86 个组件 →</Link>
            </div>
          </div>
        </div>

        <section className={styles.notes}>
          <Heading as="h2">为什么这样设计</Heading>
          <ul>
            <li>
              noui 本体依赖 SDL3 + C shim，浏览器没有原生窗口；WASM 演示复刻绘制 FFI，用 Canvas 2D 作后端。
            </li>
            <li>
              模块只导出标量函数与线性内存，<code>clear/rect/text</code> 三个导入回调即可驱动，二进制约 10 KB。
            </li>
            <li>
              真实应用请用本地 <code>./run.sh</code> 运行完整 480×320 demo（见 <Link to="/docs/installation">安装</Link>）。
            </li>
          </ul>
        </section>
      </div>
    </Layout>
  );
}
