import type { ReactNode } from 'react';
import clsx from 'clsx';
import Link from '@docusaurus/Link';
import useDocusaurusContext from '@docusaurus/useDocusaurusContext';
import Layout from '@theme/Layout';
import Heading from '@theme/Heading';
import HomepageFeatures from '@site/src/components/HomepageFeatures';
import ComponentGallery from '@site/src/components/ComponentGallery';
import { useUI } from '@site/src/i18n/ui';
import styles from './index.module.css';

const INSTALL = `curl -fsSL https://raw.githubusercontent.com/lizongying/nolang/main/install.sh | sh
# macOS 依赖
brew install llvm sdl3 sdl3_ttf

cd noui
./build-shims.sh
./scripts/run-noui-tests.sh`;

const USAGE = `# noui/src/my-view.no
# noui 包作为 Nolang 依赖导入后使用
# no add noui:v0.1.10@github.com/lizongying/noui

btn = no-button('__CLICK_ME__')
no-set-color(btn, 0x4A90E2FF)
no-set-lay(btn, LAY-ROW)

root = no-root()
no-add-child(root, btn)`;

function HomepageHeader() {
  const { siteConfig } = useDocusaurusContext();
  const ui = useUI();
  return (
    <header className={clsx('hero hero--primary', styles.heroBanner)}>
      <div className="container">
        <Heading as="h1" className="hero__title">
          {siteConfig.title}
        </Heading>
        <p className="hero__subtitle">{ui.heroDesc}</p>
        <div className={styles.buttons}>
          <Link className="button button--secondary button--lg" to="/docs/intro">
            {ui.quickStart}
          </Link>
          <Link className={clsx('button button--outline button--lg', styles.secondaryBtn)} to="/demo">
            {ui.wasmDemo}
          </Link>
        </div>
      </div>
    </header>
  );
}

function SectionTitle({ id, title, subtitle }: { id?: string; title: string; subtitle?: string }) {
  return (
    <div className={styles.sectionHead}>
      <Heading as="h2" id={id}>
        {title}
      </Heading>
      {subtitle && <p className={styles.sectionSub}>{subtitle}</p>}
    </div>
  );
}

function CodeBlock({ title, code }: { title: string; code: string }) {
  return (
    <div className={styles.codeCard}>
      <div className={styles.codeTitle}>{title}</div>
      <pre className={styles.code}>
        <code>{code}</code>
      </pre>
    </div>
  );
}

export default function Home(): ReactNode {
  const { siteConfig } = useDocusaurusContext();
  const ui = useUI();
  return (
    <Layout
      title={siteConfig.title}
      description={ui.heroDesc}>
      <HomepageHeader />
      <main>
        <HomepageFeatures />

        <section className={clsx('container', styles.section)}>
          <SectionTitle id="install" title={ui.installTitle} subtitle={ui.installSubtitle} />
          <div className={styles.row}>
            <CodeBlock title="Shell" code={INSTALL} />
            <CodeBlock title={ui.usageCodeTitle} code={USAGE.replace('__CLICK_ME__', ui.clickMe)} />
          </div>
        </section>

        <section className={clsx('container', styles.section)}>
          <SectionTitle
            id="components"
            title={ui.galleryTitle}
            subtitle={ui.gallerySubtitle}
          />
          <ComponentGallery />
          <div className={styles.more}>
            <Link to="/docs/components/catalog">{ui.viewCatalog}</Link>
          </div>
        </section>
      </main>
    </Layout>
  );
}
