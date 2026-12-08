import React, { useCallback, useEffect, useMemo, useRef, useState } from 'react';
import clsx from 'clsx';
import Layout from '@theme/Layout';
import Link from '@docusaurus/Link';
import useBaseUrl from '@docusaurus/useBaseUrl';
import Heading from '@theme/Heading';
import componentsData from '@site/src/data/components.json';
import styles from './demo.module.css';

type ComponentInfo = {
  id: string;
  kind: string;
  category: string;
  num: number;
  params: string;
  call: string;
  desc: string;
  module: string;
  shape: number;
};

type WasmExports = {
  memory: WebAssembly.Memory;
  text_buf: () => number;
  set_text_len: (n: number) => void;
  text2_buf: () => number;
  set_text2_len: (n: number) => void;
  set_component: (id: number) => void;
  component: () => number;
  set_shape: (s: number) => void;
  shape: () => number;
  set_value: (v: number) => void;
  value: () => number;
  toggle: () => number;
  set_hover: (h: number) => void;
  click: (x: number, y: number) => number;
  render: () => void;
};

const COMPONENTS = componentsData as ComponentInfo[];
const CATEGORIES: { key: string; label: string }[] = [
  { key: 'all', label: '全部' },
  { key: 'basic', label: '基础' },
  { key: 'form', label: '表单' },
  { key: 'nav', label: '导航' },
  { key: 'overlay', label: '覆盖层' },
  { key: 'data', label: '数据' },
  { key: 'layout', label: '布局' },
];

const W = 480;
const H = 300;
const rgba = (c: number) =>
  `rgba(${(c >>> 24) & 255},${(c >>> 16) & 255},${(c >>> 8) & 255},${((c & 255) / 255).toFixed(3)})`;

function writeMem(wasm: WasmExports, ptr: number, cap: number, text: string, setLen: (n: number) => void) {
  const bytes = new TextEncoder().encode(text);
  const n = Math.min(bytes.length, cap - 1);
  new Uint8Array(wasm.memory.buffer, ptr, cap).fill(0);
  new Uint8Array(wasm.memory.buffer, ptr, n).set(bytes.subarray(0, n));
  setLen(n);
}

export default function Demo(): React.ReactElement {
  const canvasRef = useRef<HTMLCanvasElement>(null);
  const wasmRef = useRef<WasmExports | null>(null);
  const [status, setStatus] = useState<'loading' | 'ready' | 'error'>('loading');
  const [error, setError] = useState('');
  const [active, setActive] = useState(0);
  const [value, setValue] = useState(50);
  const [category, setCategory] = useState('all');
  const [query, setQuery] = useState('');
  const wasmUrl = useBaseUrl('/wasm/noui-demo.wasm');

  const visible = useMemo(() => {
    const q = query.trim().toLowerCase();
    return COMPONENTS.filter(
      (c) =>
        (category === 'all' || c.category === category) &&
        (!q || c.id.includes(q) || c.kind.toLowerCase().includes(q) || c.call.includes(q))
    );
  }, [category, query]);

  const current = COMPONENTS[active];

  const applyComponent = useCallback((wasm: WasmExports, idx: number) => {
    const c = COMPONENTS[idx];
    writeMem(wasm, wasm.text_buf(), 128, c.kind.replace(/^C-/, ''), wasm.set_text_len);
    writeMem(wasm, wasm.text2_buf(), 160, `${c.id}(${c.params})`, wasm.set_text2_len);
    wasm.set_component(idx);
    wasm.set_shape(c.shape);
    wasm.render();
    setValue(wasm.value());
  }, []);

  // Load the wasm once, wiring canvas draw callbacks as FFI-style imports.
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
            noui_text: (x: number, y: number, size: number, color: number, ptr: number, len: number) => {
              const ex = wasmRef.current;
              if (!ex || len <= 0) return;
              const str = new TextDecoder('utf-8').decode(new Uint8Array(ex.memory.buffer, ptr, len));
              ctx.fillStyle = rgba(color);
              ctx.font = `${size}px -apple-system, BlinkMacSystemFont, "Segoe UI", sans-serif`;
              ctx.textBaseline = 'top';
              ctx.fillText(str, x, y);
            },
          },
        })
      )
      .then((mod) => {
        if (cancelled) return;
        const ex = mod.instance.exports as unknown as WasmExports;
        wasmRef.current = ex;
        applyComponent(ex, 0);
        setStatus('ready');
      })
      .catch((e: unknown) => {
        if (cancelled) return;
        setStatus('error');
        setError(String(e));
      });
    return () => { cancelled = true; };
  }, [wasmUrl, applyComponent]);

  const selectComponent = (idx: number) => {
    setActive(idx);
    const wasm = wasmRef.current;
    if (wasm) applyComponent(wasm, idx);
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
    <Layout title="WASM 组件演示" description="在浏览器中运行 noui 全部 86 个组件的 WASM 渲染演示。">
      <div className={styles.page}>
        <header className={styles.header}>
          <Heading as="h1">WASM 组件演示 · 全部 86 个组件</Heading>
          <p>
            浏览器直接加载 <code>noui-demo.wasm</code> —— Zig freestanding 编译，
            无 libc / 无 Emscripten 运行时。C 侧只发标量绘制指令，JS 画布后端实现{' '}
            <code>clear / rect / text</code>，与 noui 的 FFI 边界同构。
            每个组件按其 <code>shape</code>（0–20）渲染对应视觉族。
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
            <p className={styles.hint}>
              当前：<strong>{current.kind}</strong> · <code>{current.id}</code> — {current.desc}
            </p>
            <div className={styles.controls}>
              <label>
                主数值 <code>{value}</code>
                <input type="range" min={0} max={100} value={value} onChange={(e) => onSlider(Number(e.target.value))} />
              </label>
            </div>
          </div>

          <div className={styles.right}>
            <Heading as="h2" className={styles.rightTitle}>
              选择组件 <span className={styles.count}>{visible.length} / 86</span>
            </Heading>
            <div className={styles.filters}>
              {CATEGORIES.map((c) => (
                <button
                  key={c.key}
                  className={clsx(styles.filter, category === c.key && styles.filterActive)}
                  onClick={() => setCategory(c.key)}>
                  {c.label}
                </button>
              ))}
            </div>
            <input
              className={styles.search}
              type="search"
              placeholder="搜索组件名 / kind / 调用…"
              value={query}
              onChange={(e) => setQuery(e.target.value)}
            />
            <div className={styles.list}>
              {visible.map((c) => {
                const idx = COMPONENTS.indexOf(c);
                return (
                  <button
                    key={c.id}
                    className={clsx(styles.item, active === idx && styles.itemActive)}
                    onClick={() => selectComponent(idx)}
                    title={c.desc}>
                    <span className={styles.itemName}>{c.id}</span>
                    <code className={styles.itemCmp}>{c.kind}</code>
                  </button>
                );
              })}
              {visible.length === 0 && <p className={styles.empty}>没有匹配的组件</p>}
            </div>
            <div className={styles.codeBox}>
              <div className={styles.codeLabel}>Nolang 调用 · {current.kind}</div>
              <pre><code>{`h = ${current.call}\n; 参数: ${current.params}`}</code></pre>
            </div>
            <div className={styles.more}>
              <Link to="/docs/components/catalog">查看完整组件目录 →</Link>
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
              全部 86 个组件映射到 21 个视觉族（shape 0–20），由 <code>components.json</code> 数据驱动，新增组件只需加一行数据。
            </li>
            <li>
              模块只导出标量函数与线性内存，<code>clear/rect/text</code> 三个导入回调即可驱动，二进制约 27 KB。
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
