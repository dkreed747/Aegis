import prettier from 'eslint-config-prettier';
import reactHooks from 'eslint-plugin-react-hooks';
import reactRefresh from 'eslint-plugin-react-refresh';
import tseslint from 'typescript-eslint';

export default tseslint.config(
  { ignores: ['dist', 'coverage', 'test-results', 'playwright-report'] },
  {
    files: ['**/*.{ts,tsx}'],
    extends: [
      tseslint.configs.recommendedTypeChecked,
      reactHooks.configs.flat.recommended,
      reactRefresh.configs.vite,
    ],
    languageOptions: {
      parserOptions: {
        projectService: {
          allowDefaultProject: ['vite.config.ts', 'playwright.config.ts'],
        },
        tsconfigRootDir: import.meta.dirname,
      },
    },
    rules: {
      'no-restricted-imports': [
        'error',
        {
          paths: [
            {
              name: '@phosphor-icons/react',
              message: 'Import icons from @/components/common/Icon instead.',
            },
            {
              name: 'maplibre-gl',
              message:
                'Import maplibre-gl only under components/map/ (use the MapLibreMap wrapper).',
            },
            {
              name: 'three',
              message: 'Import three only under components/world/ (use the WorldScene wrapper).',
            },
          ],
          patterns: [
            {
              group: ['maplibre-gl/*'],
              message:
                'Import maplibre-gl only under components/map/ (use the MapLibreMap wrapper).',
            },
            {
              group: ['three/**'],
              message: 'Import three only under components/world/ (use the WorldScene wrapper).',
            },
          ],
        },
      ],
    },
  },
  {
    files: ['src/components/world/**'],
    rules: {
      'no-restricted-imports': [
        'error',
        {
          paths: [
            {
              name: '@phosphor-icons/react',
              message: 'Import icons from @/components/common/Icon instead.',
            },
            {
              name: 'maplibre-gl',
              message:
                'Import maplibre-gl only under components/map/ (use the MapLibreMap wrapper).',
            },
          ],
          patterns: [
            {
              group: ['maplibre-gl/*'],
              message:
                'Import maplibre-gl only under components/map/ (use the MapLibreMap wrapper).',
            },
          ],
        },
      ],
    },
  },
  {
    files: ['src/components/common/Icon.tsx'],
    rules: {
      'no-restricted-imports': 'off',
    },
  },
  {
    files: ['src/components/map/**', 'tests/setup/**'],
    rules: {
      'no-restricted-imports': [
        'error',
        {
          paths: [
            {
              name: '@phosphor-icons/react',
              message: 'Import icons from @/components/common/Icon instead.',
            },
          ],
        },
      ],
    },
  },
  {
    files: ['**/*.{js,mjs}'],
    extends: [tseslint.configs.disableTypeChecked],
  },
  {
    // Typechecked by the tests/e2e project (npm run typecheck); the eslint
    // default project cannot resolve node types for root-level configs.
    files: ['playwright.config.ts'],
    extends: [tseslint.configs.disableTypeChecked],
  },
  prettier,
);
