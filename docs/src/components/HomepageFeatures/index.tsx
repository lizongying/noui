import type { ReactNode } from 'react';
import clsx from 'clsx';
import Heading from '@theme/Heading';
import { useUI } from '@site/src/i18n/ui';
import styles from './styles.module.css';

type FeatureItem = {
  title: string;
  glyph: string;
  description: ReactNode;
};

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
  const ui = useUI();
  const FeatureList: FeatureItem[] = [
    { title: ui.feature1Title, glyph: 'N', description: <>{ui.feature1Desc}</> },
    { title: ui.feature2Title, glyph: '86', description: <>{ui.feature2Desc}</> },
    { title: ui.feature3Title, glyph: 'GL', description: <>{ui.feature3Desc}</> },
    { title: ui.feature4Title, glyph: '✓', description: <>{ui.feature4Desc}</> },
  ];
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
