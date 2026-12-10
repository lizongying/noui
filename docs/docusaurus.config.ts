import { themes as prismThemes } from 'prism-react-renderer';
import type { Config } from '@docusaurus/types';
import type * as Preset from '@docusaurus/preset-classic';

const config: Config = {
  title: 'noui',
  tagline: 'GPUI 精神内核的 Nolang 实现',
  favicon: 'favicon.svg',

  url: 'https://lizongying.github.io',
  baseUrl: '/noui/',

  organizationName: 'lizongying',
  projectName: 'noui',

  onBrokenLinks: 'warn',
  markdown: {
    hooks: {
      onBrokenMarkdownLinks: 'warn',
    },
  },

  i18n: {
    defaultLocale: 'zh-Hans',
    locales: ['zh-Hans', 'en', 'ja', 'ko'],
  },

  presets: [
    [
      'classic',
      {
        docs: {
          sidebarPath: './sidebars.ts',
          editUrl: 'https://github.com/lizongying/noui/tree/main/docs/',
        },
        blog: false,
        theme: {
          customCss: './src/css/custom.css',
        },
      } satisfies Preset.Options,
    ],
  ],

  themeConfig: {
    colorMode: {
      respectPrefersColorScheme: true,
    },
    navbar: {
      title: 'noui',
      items: [
        {
          type: 'docSidebar',
          sidebarId: 'docsSidebar',
          position: 'left',
          label: '文档',
        },
        { to: '/docs/components/catalog', position: 'left', label: '组件' },
        { to: '/demo', position: 'left', label: 'WASM 演示' },
        {
          type: 'localeDropdown',
          position: 'right',
        },
        {
          href: 'https://github.com/lizongying/noui',
          label: 'GitHub',
          position: 'right',
        },
      ],
    },
    footer: {
      style: 'dark',
      links: [
        {
          title: '文档',
          items: [
            { label: '快速开始', to: '/docs/intro' },
            { label: '安装', to: '/docs/installation' },
            { label: '组件目录', to: '/docs/components/catalog' },
            { label: 'WASM 演示', to: '/docs/wasm' },
          ],
        },
        {
          title: '更多',
          items: [
            { label: 'GitHub', href: 'https://github.com/lizongying/noui' },
            { label: '报告问题', href: 'https://github.com/lizongying/noui/issues' },
            { label: '更新日志', to: '/docs/history' },
          ],
        },
      ],
      copyright: `Copyright © ${new Date().getFullYear()} noui. Built with Docusaurus.`,
    },
    prism: {
      theme: prismThemes.github,
      darkTheme: prismThemes.dracula,
      additionalLanguages: ['bash', 'json', 'toml'],
    },
  } satisfies Preset.ThemeConfig,
};

export default config;
