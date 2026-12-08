import React, { useMemo, useState } from 'react';
import type { ReactNode } from 'react';
import clsx from 'clsx';
import componentsData from '@site/src/data/components.json';
import styles from './styles.module.css';

type ComponentInfo = {
  id: string;
  kind: string;
  category: string;
  num: number;
  params: string;
  call: string;
  desc: string;
  module: string;
};

type CategoryKey = 'all' | 'basic' | 'form' | 'nav' | 'overlay' | 'data' | 'layout';

const CATEGORIES: { key: CategoryKey; label: string }[] = [
  { key: 'all', label: '全部' },
  { key: 'basic', label: '基础' },
  { key: 'form', label: '表单' },
  { key: 'nav', label: '导航' },
  { key: 'overlay', label: '覆盖层' },
  { key: 'data', label: '数据展示' },
  { key: 'layout', label: '布局' },
];

const components = componentsData as ComponentInfo[];

function Preview({ info }: { info: ComponentInfo }) {
  const k = info.id;
  const label = info.kind.replace('C-', '').replace(/-/g, ' ').toLowerCase();
  if (k === 'cmp-button' || k === 'cmp-tag' || k === 'cmp-badge' || k === 'cmp-kbd' || k === 'cmp-link')
    return <span className={clsx(styles.chip, styles[k])}>{label}</span>;
  if (k === 'cmp-checkbox' || k === 'cmp-radio')
    return (
      <span className={styles.rowLine}>
        <i className={clsx(styles.box, k === 'cmp-radio' && styles.round)} />
        <span className={styles.line} style={{ width: 60 }} />
      </span>
    );
  if (k === 'cmp-switch')
    return <span className={styles.switch}><i /></span>;
  if (k === 'cmp-input' || k === 'cmp-textarea' || k === 'cmp-search' || k === 'cmp-select' || k === 'cmp-combobox')
    return <span className={styles.input}>{label}</span>;
  if (k === 'cmp-slider' || k === 'cmp-progress' || k === 'cmp-shimmer' || k === 'cmp-skeleton')
    return <span className={styles.track}><i /></span>;
  if (k === 'cmp-chart' || k === 'cmp-plot')
    return (
      <span className={styles.chart}>
        <i style={{ height: '40%' }} /><i style={{ height: '70%' }} /><i style={{ height: '55%' }} /><i style={{ height: '90%' }} />
      </span>
    );
  if (k === 'cmp-table' || k === 'cmp-grid' || k === 'cmp-list' || k === 'cmp-virtual-list')
    return (
      <span className={styles.grid}>
        {Array.from({ length: 6 }, (_, i) => <i key={i} />)}
      </span>
    );
  if (k === 'cmp-avatar')
    return <span className={styles.avatar}>A</span>;
  if (k === 'cmp-spinner')
    return <span className={styles.spinner} />;
  if (k === 'cmp-separator')
    return <span className={styles.separator} />;
  if (k === 'cmp-icon')
    return <span className={styles.iconBox}>★</span>;
  if (k === 'cmp-rating')
    return <span className={styles.rating}>★★★☆☆</span>;
  return <span className={styles.defaultPreview}>{info.kind}</span>;
}

export default function ComponentGallery(): ReactNode {
  const [category, setCategory] = useState<CategoryKey>('all');
  const [selected, setSelected] = useState<ComponentInfo | null>(null);

  const visible = useMemo(
    () => (category === 'all' ? components : components.filter((c) => c.category === category)),
    [category]
  );

  return (
    <div className={styles.wrap}>
      <div className={styles.filters}>
        {CATEGORIES.map((c) => (
          <button
            key={c.key}
            className={clsx(styles.filter, category === c.key && styles.filterActive)}
            onClick={() => setCategory(c.key)}>
            {c.label}
            <span className={styles.count}>
              {c.key === 'all' ? components.length : components.filter((x) => x.category === c.key).length}
            </span>
          </button>
        ))}
      </div>

      <div className={styles.gridWrap}>
        {visible.map((c) => (
          <button
            key={c.id}
            className={clsx(styles.card, selected?.id === c.id && styles.cardActive)}
            onClick={() => setSelected(c)}
            title={c.desc}>
            <div className={styles.preview}><Preview info={c} /></div>
            <div className={styles.name}>{c.id}</div>
            <code className={styles.kind}>{c.kind}</code>
          </button>
        ))}
      </div>

      {selected && (
        <div className={styles.detail}>
          <div className={styles.detailHead}>
            <div>
              <strong>{selected.id}</strong>
              <span className={styles.detailKind}>{selected.kind}</span>
            </div>
            <button className={styles.close} onClick={() => setSelected(null)} aria-label="关闭">×</button>
          </div>
          <p className={styles.desc}>{selected.desc}</p>
          <div className={styles.detailCode}>
            <div className={styles.codeLabel}>调用</div>
            <pre><code>{`h = ${selected.call}\ncmp-set-color(h, 0x4A90E2FF)`}</code></pre>
          </div>
        </div>
      )}
    </div>
  );
}
