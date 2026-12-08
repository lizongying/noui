import type { SidebarsConfig } from '@docusaurus/plugin-content-docs';

const sidebars: SidebarsConfig = {
  docsSidebar: [
    'intro',
    'installation',
    'usage',
    {
      type: 'category',
      label: '组件',
      items: [
        'components/catalog',
        'components/basic',
        'components/form',
        'components/nav',
        'components/overlay',
        'components/data',
        'components/layout',
      ],
    },
    {
      type: 'category',
      label: '进阶',
      items: ['wasm', 'architecture', 'history'],
    },
  ],
};

export default sidebars;
