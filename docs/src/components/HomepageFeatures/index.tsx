import type { ReactNode } from 'react';
import clsx from 'clsx';
import Heading from '@theme/Heading';
import styles from './styles.module.css';

type FeatureItem = {
  title: string;
  glyph: string;
  description: ReactNode;
};

const FeatureList: FeatureItem[] = [
  {
    title: 'Nolang 内核',
    glyph: 'N',
    description: (
      <>
        用 Nolang 实现 GPUI 精神内核：声明式视图、组件树、Scene 指令池，
        全程无 GC、内存安全。
      </>
    ),
  },
  {
    title: '86 个组件',
    glyph: '86',
    description: (
      <>
        覆盖基础、表单、导航、覆盖层、数据展示与布局六大类，
        每个组件都有统一的 <code>cmp-*</code> 构造与属性 API。
      </>
    ),
  },
  {
    title: 'SDL3 双后端',
    glyph: 'GL',
    description: (
      <>
        C shim 摊平 SDL3：软件渲染器与 SDL_GPU 双管线，
        FFI 只传标量与字符串。
      </>
    ),
  },
  {
    title: '151 档测试',
    glyph: '✓',
    description: (
      <>
        无头全量测试（dummy 驱动 + 帧闸），CI 同路验证，
        90 个实现阶段全部可复现。
      </>
    ),
  },
];

function Feature({ title, glyph, description }: FeatureItem) {
  return (
    <div className={clsx('col col--3', styles.featureCol)}>
      <div className={styles.card}>
        <div className={styles.glyph}>{glyph}</div>
        <Heading as="h3">{title}</Heading>
        <p>{description}</p>
      </div>
    </div>
  );
}

export default function HomepageFeatures(): ReactNode {
  return (
    <section className={styles.features}>
      <div className="container">
        <div className="row">
          {FeatureList.map((props, idx) => (
            <Feature key={idx} {...props} />
          ))}
        </div>
      </div>
    </section>
  );
}
