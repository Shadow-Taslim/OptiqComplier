import { useEffect, useState } from 'react';
import CodeMirror from '@uiw/react-codemirror';
import { cpp } from '@codemirror/lang-cpp';
import { oneDark } from '@codemirror/theme-one-dark';
import { applyFontSize, DEFAULT_FONT_SIZE, MAX_FONT_SIZE, MIN_FONT_SIZE, type FontSize } from './fontSize';
import { applyTheme, type Theme } from './theme';

type AppProps = {
  initialTheme: Theme;
  initialFontSize: FontSize;
};

function BrandMark() {
  return (
    <span className="brand-mark" aria-hidden="true">
      <svg viewBox="0 0 28 28" fill="none">
        <path d="M14 2.75 24.5 8.5v11L14 25.25 3.5 19.5v-11L14 2.75Z" />
        <path d="m9 10 5-2.75L19 10v8l-5 2.75L9 18v-8Z" />
        <path d="M14 7.25v5.5m5-2.75-5 2.75m0 0-5-2.75m5 2.75v5.5" />
      </svg>
    </span>
  );
}

function ThemeIcon({ theme }: { theme: Theme }) {
  return theme === 'dark' ? (
    <svg viewBox="0 0 20 20" aria-hidden="true">
      <circle cx="10" cy="10" r="3.25" />
      <path d="M10 1.75v1.5m0 13.5v1.5m8.25-8.25h-1.5m-13.5 0h-1.5m14.08-5.83-1.06 1.06M5.23 14.77l-1.06 1.06m11.66 0-1.06-1.06M5.23 5.23 4.17 4.17" />
    </svg>
  ) : (
    <svg viewBox="0 0 20 20" aria-hidden="true">
      <path d="M16.9 12.1A7 7 0 0 1 7.9 3.1a7.5 7.5 0 1 0 9 9Z" />
    </svg>
  );
}

function App({ initialTheme, initialFontSize }: AppProps) {
  const [theme, setTheme] = useState<Theme>(initialTheme);
  const [fontSize, setFontSize] = useState<FontSize>(initialFontSize);
  const [source, setSource] = useState('');
  const nextTheme = theme === 'dark' ? 'light' : 'dark';

  useEffect(() => {
    applyTheme(theme);
    try {
      window.localStorage.setItem('optiq-studio-theme', theme);
    } catch {
      // The theme remains active for this session if storage is unavailable.
    }
  }, [theme]);

  useEffect(() => {
    applyFontSize(fontSize);
    try {
      window.localStorage.setItem('optiq-studio-font-size', String(fontSize));
    } catch {
      // The selected size remains active for this session if storage is unavailable.
    }
  }, [fontSize]);

  return (
    <div className="studio-shell">
      <header className="topbar">
        <div className="brand-lockup">
          <BrandMark />
          <span className="brand-name">OptiQ</span>
          <span className="brand-divider" />
          <span className="product-name">Studio</span>
        </div>

        <nav className="workspace-nav" aria-label="Workspace navigation">
          <span className="workspace-label" aria-current="page">
            <span className="workspace-pulse" />
            <span>C/C++ workspace</span>
          </span>
        </nav>

        <div className="topbar-actions">
          <span className="language-badge">C++ subset</span>
          <button
            className="compile-button"
            type="button"
            disabled
            title="Compiler API integration is not connected yet"
          >
            <svg viewBox="0 0 20 20" aria-hidden="true">
              <path d="m7 4.75 8 5.25-8 5.25V4.75Z" />
            </svg>
            <span>Compile</span>
          </button>
          <div className="font-size-controls" role="group" aria-label="Application font size">
            <button
              className="font-size-button"
              type="button"
              aria-label="Decrease font size"
              title="Decrease font size"
              disabled={fontSize <= MIN_FONT_SIZE}
              onClick={() => setFontSize((size) => Math.max(MIN_FONT_SIZE, size - 1))}
            >
              A−
            </button>
            <output className="font-size-value" aria-live="polite" aria-label={'Current font size: ' + fontSize + ' pixels'}>
              {fontSize}px
            </output>
            <button
              className="font-size-button"
              type="button"
              aria-label="Increase font size"
              title="Increase font size"
              disabled={fontSize >= MAX_FONT_SIZE}
              onClick={() => setFontSize((size) => Math.min(MAX_FONT_SIZE, size + 1))}
            >
              A+
            </button>
            <button
              className="font-size-reset"
              type="button"
              aria-label={'Reset font size to ' + DEFAULT_FONT_SIZE + ' pixels'}
              title="Reset font size to default"
              disabled={fontSize === DEFAULT_FONT_SIZE}
              onClick={() => setFontSize(DEFAULT_FONT_SIZE)}
            >
              Default
            </button>
          </div>
          <button
            className="theme-toggle"
            type="button"
            aria-label={'Switch to ' + nextTheme + ' theme'}
            aria-pressed={theme === 'dark'}
            title={'Switch to ' + nextTheme + ' theme'}
            onClick={() => setTheme((current) => current === 'dark' ? 'light' : 'dark')}
          >
            <ThemeIcon theme={theme} />
          </button>
        </div>
      </header>

      <main className="workbench">
        <section className="workbench-panel source-panel" aria-labelledby="source-heading">
          <div className="panel-heading source-heading">
            <div className="panel-title-wrap">
              <span className="panel-indicator source-indicator" />
              <h1 id="source-heading">Source</h1>
              <span className="file-chip">Untitled.cpp</span>
            </div>
            <span className="panel-meta">C++17</span>
          </div>
          <div className="editor-frame">
            <CodeMirror
              value={source}
              height="100%"
              theme={theme === 'dark' ? oneDark : 'light'}
              extensions={[cpp()]}
              onChange={setSource}
              basicSetup={{
                foldGutter: false,
                highlightActiveLineGutter: true,
                highlightActiveLine: true,
              }}
              className="source-editor"
              aria-label="C++ source editor"
            />
            {source.length === 0 && (
              <div className="editor-placeholder" aria-hidden="true">
                <span>Start with your C++ subset program</span>
                <span>Compile results will come from the existing OptiQ C/C++ compiler.</span>
              </div>
            )}
          </div>
        </section>

        <section className="workbench-panel output-panel" aria-labelledby="output-heading">
          <div className="panel-heading">
            <div className="panel-title-wrap">
              <span className="panel-indicator output-indicator" />
              <h2 id="output-heading">Compiler output</h2>
            </div>
            <span className="panel-meta">RESULT</span>
          </div>
          <div className="output-empty">
            <span className="empty-icon" aria-hidden="true">
              <svg viewBox="0 0 32 32" fill="none">
                <path d="M9 4.75h9l6 6v16.5H9V4.75Z" />
                <path d="M18 4.75v6h6m-11 5h8m-8 4h8m-8 4h5" />
              </svg>
            </span>
            <h3>No compiler result yet</h3>
            <p>Results will appear here when the compiler API is connected.</p>
          </div>
          <div className="output-footer">
            <span className="connection-dot" />
            <span>Compiler API not connected</span>
          </div>
        </section>
      </main>

      <footer className="statusbar">
        <span className="status-left">
          <span className="status-mark">O</span>
          OptiQ C/C++ subset
        </span>
        <span className="status-right">
          Theme and font size preferences are saved on this device
        </span>
      </footer>
    </div>
  );
}

export default App;