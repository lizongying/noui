import type { ReactNode } from 'react';
import clsx from 'clsx';
import Link from '@docusaurus/Link';
import useDocusaurusContext from '@docusaurus/useDocusaurusContext';
import Layout from '@theme/Layout';
import Heading from '@theme/Heading';
import HomepageFeatures from '@site/src/components/HomepageFeatures';
import ComponentGallery from '@site/src/components/ComponentGallery';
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

btn = cmp-button('点击我')
cmp-set-color(btn, 0x4A90E2FF)
cmp-set-lay(btn, LAY-ROW)

root = cmp-root()
cmp-add-child(root, btn)`;

function HomepageHeader() {
  const { siteConfig } = useDocusaurusContext();
  return (
    <header className={clsx('hero hero--primary', styles.heroBanner)}>
      <div className="container">
        <Heading as="h1" className="hero__title">
          {siteConfig.title}
        </Heading>
        <p className="hero__subtitle">{siteConfig.tagline}</p>
        <div className={styles.buttons}>
          <Link className="button button--secondary button--lg" to="/docs/intro">
            快速开始 · 5 分钟 ⏱️
          </Link>
          <Link className={clsx('button button--outline button--lg', styles.secondaryBtn)} to="/demo">
            WASM 在线演示 🖥️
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
  return (
    <Layout
      title={`${siteConfig.title} — ${siteConfig.tagline}`}
      description="noui：用 Nolang 重写 GPUI 精神内核的声明式 UI 框架，86 个组件、SDL3 双渲染后端、WASM 在线演示。">
      <HomepageHeader />
      <main>
        <HomepageFeatures />

        <section className={clsx('container', styles.section)}>
          <SectionTitle id="install" title="安装" subtitle="安装 Nolang 编译器与系统依赖，构建 C shim 后即可运行。" />
          <div className={styles.row}>
            <CodeBlock title="Shell" code={INSTALL} />
            <CodeBlock title="Nolang · 第一个组件树" code={USAGE} />
          </div>
        </section>

        <section className={clsx('container', styles.section)}>
          <SectionTitle
            id="components"
            title="组件画廊"
            subtitle="全部 86 个组件，点击卡片查看构造函数与调用代码；完整 API 见组件目录。"
          />
          <ComponentGallery />
          <div className={styles.more}>
            <Link to="/docs/components/catalog">查看完整组件目录 →</Link>
          </div>
        </section>
      </main>
    </Layout>
  );
}
