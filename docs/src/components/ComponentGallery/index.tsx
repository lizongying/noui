import React, { useMemo, useState } from 'react';
import type { ReactNode } from 'react';
import clsx from 'clsx';
import componentsData from '@site/src/data/components.json';
import { useUI } from '@site/src/i18n/ui';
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

const components = componentsData as ComponentInfo[];

function Preview({ info }: { info: ComponentInfo }) {
  const k = info.id;
  const label = info.kind.replace('C-', '').replace(/-/g, ' ').toLowerCase();
  if (k === 'no-button' || k === 'no-tag' || k === 'no-badge' || k === 'no-kbd' || k === 'no-link')
    return <span className={clsx(styles.chip, styles[k])}>{label}</span>;
  if (k === 'no-checkbox' || k === 'no-radio')
    return (
      <span className={styles.rowLine}>
        <i className={clsx(styles.box, k === 'no-radio' && styles.round)} />
        <span className={styles.line} style={{ width: 60 }} />
      </span>
    );
  if (k === 'no-switch')
    return <span className={styles.switch}><i /></span>;
  if (k === 'no-input' || k === 'no-textarea' || k === 'no-search' || k === 'no-select' || k === 'no-combobox')
    return <span className={styles.input}>{label}</span>;
  if (k === 'no-slider' || k === 'no-progress' || k === 'no-shimmer' || k === 'no-skeleton')
    return <span className={styles.track}><i /></span>;
  if (k === 'no-chart' || k === 'no-plot')
    return (
      <span className={styles.chart}>
        <i style={{ height: '40%' }} /><i style={{ height: '70%' }} /><i style={{ height: '55%' }} /><i style={{ height: '90%' }} />
      </span>
    );
  if (k === 'no-table' || k === 'no-grid' || k === 'no-list' || k === 'no-virtual-list')
    return (
      <span className={styles.grid}>
        {Array.from({ length: 6 }, (_, i) => <i key={i} />)}
      </span>
    );
  if (k === 'no-avatar')
    return <span className={styles.avatar}>A</span>;
  if (k === 'no-spinner')
    return <span className={styles.spinner} />;
  if (k === 'no-separator')
    return <span className={styles.separator} />;
  if (k === 'no-icon')
    return <span className={styles.iconBox}>★</span>;
  if (k === 'no-rating')
    return <span className={styles.rating}>★★★☆☆</span>;
  return <span className={styles.defaultPreview}>{info.kind}</span>;
}

export default function ComponentGallery(): ReactNode {
  const ui = useUI();
  const CATEGORIES: { key: CategoryKey; label: string }[] = [
    { key: 'all', label: ui.catAll },
    { key: 'basic', label: ui.catBasic },
    { key: 'form', label: ui.catForm },
    { key: 'nav', label: ui.catNav },
    { key: 'overlay', label: ui.catOverlay },
    { key: 'data', label: ui.catData },
    { key: 'layout', label: ui.catLayout },
  ];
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
            <button className={styles.close} onClick={() => setSelected(null)} aria-label={ui.close}>×</button>
          </div>
          <p className={styles.desc}>{selected.desc}</p>
          <div className={styles.detailCode}>
            <div className={styles.codeLabel}>{ui.callLabel}</div>
            <pre><code>{`h = ${selected.call}\nno-set-color(h, 0x4A90E2FF)`}</code></pre>
          </div>
        </div>
      )}
    </div>
  );
}
