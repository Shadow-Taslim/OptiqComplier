import { useEffect, useRef, useState } from 'react';
import type { ChangeEvent } from 'react';
import CodeMirror from '@uiw/react-codemirror';
import { cpp } from '@codemirror/lang-cpp';
import { oneDark } from '@codemirror/theme-one-dark';
import { applyFontSize, DEFAULT_FONT_SIZE, MAX_FONT_SIZE, MIN_FONT_SIZE, type FontSize } from './fontSize';
import { applyTheme, type Theme } from './theme';

type AppProps = { initialTheme: Theme; initialFontSize: FontSize };
type TabId = 'Tokens' | 'AST' | 'Symbol Table' | 'TAC' | 'Optimized TAC' | 'Output' | 'Run' | 'Errors';
type CompilerMode = '--tokens' | '--ast' | '--symbols' | '--tac' | '--optimize' | '--check' | '--semantic' | '--exe';
type CompilerResponse = { exitCode: number | null; stdout: string; stderr: string; status: string };

const apiBase = (() => {
  try {
    const fromQuery = new URLSearchParams(window.location.search).get('api');
    if (fromQuery !== null) {
      const value = fromQuery.replace(/\/+$/, '');
      if (value) window.localStorage.setItem('optiq-api-base', value);
      else window.localStorage.removeItem('optiq-api-base');
      return value;
    }
    return window.localStorage.getItem('optiq-api-base') ?? '';
  } catch { return ''; }
})();
const apiUrl = (path: string) => `${apiBase}${path}`;

const tabs: { id: TabId; mode: CompilerMode }[] = [
  { id: 'Tokens', mode: '--tokens' },
  { id: 'AST', mode: '--ast' },
  { id: 'Symbol Table', mode: '--symbols' },
  { id: 'TAC', mode: '--tac' },
  { id: 'Optimized TAC', mode: '--optimize' },
  { id: 'Output', mode: '--check' },
  { id: 'Run', mode: '--exe' },
  { id: 'Errors', mode: '--semantic' },
];
const phases = ['Lexer', 'Parser', 'Semantic', 'TAC', 'Optimize', 'Run'];
const phaseForMode: Record<CompilerMode, number> = {
  '--tokens': 0,
  '--ast': 1,
  '--symbols': 2,
  '--semantic': 2,
  '--check': 2,
  '--tac': 3,
  '--optimize': 4,
  '--exe': 5,
};
const exampleFiles = import.meta.glob<string>('../../examples/cpp-subset/*.cpp', {
  eager: true,
  query: '?raw',
  import: 'default',
});
const examples = Object.entries(exampleFiles)
  .sort(([left], [right]) => left.localeCompare(right))
  .map(([path, code]) => ({ name: path.split('/').pop() ?? 'example.cpp', code }));

function BrandMark() {
  return <span className="brand-mark" aria-hidden="true"><svg viewBox="0 0 28 28" fill="none"><path d="M14 2.75 24.5 8.5v11L14 25.25 3.5 19.5v-11L14 2.75Z" /><path d="m9 10 5-2.75L19 10v8l-5 2.75L9 18v-8Z" /><path d="M14 7.25v5.5m5-2.75-5 2.75m0 0-5-2.75m5 2.75v5.5" /></svg></span>;
}

function ThemeIcon({ theme }: { theme: Theme }) {
  return theme === 'dark'
    ? <svg viewBox="0 0 20 20" aria-hidden="true"><circle cx="10" cy="10" r="3.25" /><path d="M10 1.75v1.5m0 13.5v1.5m8.25-8.25h-1.5m-13.5 0h-1.5m14.08-5.83-1.06 1.06M5.23 14.77l-1.06 1.06m11.66 0-1.06-1.06M5.23 5.23 4.17 4.17" /></svg>
    : <svg viewBox="0 0 20 20" aria-hidden="true"><path d="M16.9 12.1A7 7 0 0 1 7.9 3.1a7.5 7.5 0 1 0 9 9Z" /></svg>;
}

function App({ initialTheme, initialFontSize }: AppProps) {
  const [theme, setTheme] = useState<Theme>(initialTheme);
  const [fontSize, setFontSize] = useState<FontSize>(initialFontSize);
  const [source, setSource] = useState('');
  const [programInput, setProgramInput] = useState('');
  const [fileName, setFileName] = useState('Untitled.cpp');
  const [activeTab, setActiveTab] = useState<TabId>('Output');
  const [results, setResults] = useState<Partial<Record<TabId, CompilerResponse>>>({});
  const [loadingTab, setLoadingTab] = useState<TabId | null>(null);
  const [apiConnected, setApiConnected] = useState(false);
  const requestId = useRef(0);
  const fileInput = useRef<HTMLInputElement>(null);
  const result = results[activeTab];
  const activeMode = tabs.find((tab) => tab.id === activeTab)?.mode ?? '--check';
  const nextTheme = theme === 'dark' ? 'light' : 'dark';

  useEffect(() => {
    fetch(apiUrl('/api/health'))
      .then(async (response) => {
        if (!response.ok) { setApiConnected(false); return; }
        const data = await response.json().catch(() => null) as { status?: string } | null;
        setApiConnected(data?.status === 'ok');
      })
      .catch(() => setApiConnected(false));
  }, []);

  useEffect(() => {
    applyTheme(theme);
    try { window.localStorage.setItem('optiq-studio-theme', theme); } catch { /* Session theme remains active. */ }
  }, [theme]);

  useEffect(() => {
    applyFontSize(fontSize);
    try { window.localStorage.setItem('optiq-studio-font-size', String(fontSize)); } catch { /* Session size remains active. */ }
  }, [fontSize]);

  async function runTab(tab: TabId) {
    const mode = tabs.find((item) => item.id === tab)?.mode ?? '--check';
    const isRun = tab === 'Run';
    const id = ++requestId.current;
    setLoadingTab(tab);
    try {
      const response = await fetch(apiUrl(isRun ? '/api/run' : '/api/compile'), {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(isRun ? { source, input: programInput } : { source, mode }),
      });
      const body = await response.text();
      let payload: CompilerResponse;
      try {
        payload = JSON.parse(body) as CompilerResponse;
      } catch {
        throw new Error(apiBase
          ? `No compiler API at ${apiBase}. Start the OptiQ server there (cd server; npm start), then reload.`
          : 'No compiler API connected. Start the OptiQ server (cd server; npm start), then open this page with ?api=http://localhost:3001');
      }
      setResults((current) => ({ ...current, [tab]: payload }));
      setApiConnected(true);
    } catch (error) {
      setResults((current) => ({
        ...current,
        [tab]: { exitCode: null, stdout: '', stderr: error instanceof Error ? error.message : 'Request failed.', status: 'request_error' },
      }));
      setApiConnected(false);
    } finally {
      if (requestId.current === id) setLoadingTab(null);
    }
  }

  function selectTab(tab: TabId) {
    setActiveTab(tab);
    if (tab === 'Run' && !source.trim()) return;
    void runTab(tab);
  }

  function compileSource() {
    setActiveTab('Output');
    void runTab('Output');
  }

  function runProgram() {
    setActiveTab('Run');
    void runTab('Run');
  }

  function openFile(event: ChangeEvent<HTMLInputElement>) {
    const file = event.currentTarget.files?.[0];
    if (!file) return;
    void file.text().then((text) => {
      setSource(text);
      setFileName(file.name.toLowerCase().endsWith('.cpp') ? file.name : `${file.name}.cpp`);
      setResults({});
    });
    event.currentTarget.value = '';
  }

  function loadExample(event: ChangeEvent<HTMLSelectElement>) {
    const example = examples.find((item) => item.name === event.currentTarget.value);
    if (!example) return;
    setSource(example.code);
    setFileName(example.name);
    setResults({});
    event.currentTarget.value = '';
  }

  function saveFile() {
    const url = URL.createObjectURL(new Blob([source], { type: 'text/x-c++src;charset=utf-8' }));
    const link = document.createElement('a');
    link.href = url;
    link.download = fileName.toLowerCase().endsWith('.cpp') ? fileName : `${fileName}.cpp`;
    link.click();
    URL.revokeObjectURL(url);
  }

  const statusText = loadingTab === activeTab
    ? (activeTab === 'Run' ? 'Running' : 'Compiling')
    : result?.status === 'success'
      ? 'Complete'
      : result?.status === 'compile_error'
        ? 'Compilation failed'
        : result
          ? (activeTab === 'Run' ? 'Program exited with error' : 'Compiler reported an error')
          : 'Ready';

  const combinedOutput = result
    ? [result.stdout, result.stderr].filter(Boolean).join(result.stdout && result.stderr ? '\n' : '')
    : '';

  return (
    <div className="studio-shell">
      <header className="topbar">
        <div className="brand-lockup"><BrandMark /><span className="brand-name">OptiQ</span><span className="brand-divider" /><span className="product-name">Studio</span></div>
        <div className="workspace-title"><span className="workspace-kicker">WORKSPACE</span><span className="workspace-name"><span className="workspace-pulse" />C++ workspace</span></div>
        <div className="topbar-actions">
          <span className="language-badge">C++ subset</span>
          <button className="compile-button compile-button--secondary" type="button" disabled={loadingTab !== null} onClick={compileSource} title="Compile and check semantics">
            <svg viewBox="0 0 20 20" aria-hidden="true"><path d="M16.25 5.75 8.5 13.5 4.25 9.25" fill="none" stroke="currentColor" strokeWidth="2.1" strokeLinecap="round" strokeLinejoin="round" /></svg><span>{loadingTab && loadingTab !== 'Run' ? 'Compiling…' : 'Compile'}</span>
          </button>
          <button className="compile-button" type="button" disabled={loadingTab !== null} onClick={runProgram} title="Compile executable and run with Program Input">
            <svg viewBox="0 0 20 20" aria-hidden="true"><path d="m7 4.75 8 5.25-8 5.25V4.75Z" /></svg><span>{loadingTab === 'Run' ? 'Running…' : 'Run'}</span>
          </button>
          <div className="font-size-controls" role="group" aria-label="Editor font size">
            <button className="font-size-button" type="button" aria-label="Decrease font size" title="Decrease font size" disabled={fontSize <= MIN_FONT_SIZE} onClick={() => setFontSize((size) => Math.max(MIN_FONT_SIZE, size - 1))}>A−</button>
            <output className="font-size-value" aria-live="polite">{fontSize}px</output>
            <button className="font-size-button" type="button" aria-label="Increase font size" title="Increase font size" disabled={fontSize >= MAX_FONT_SIZE} onClick={() => setFontSize((size) => Math.min(MAX_FONT_SIZE, size + 1))}>A+</button>
            <button className="font-size-reset" type="button" aria-label="Reset font size" title="Reset font size" disabled={fontSize === DEFAULT_FONT_SIZE} onClick={() => setFontSize(DEFAULT_FONT_SIZE)}>Reset</button>
          </div>
          <button className="theme-toggle" type="button" aria-label={`Switch to ${nextTheme} theme`} aria-pressed={theme === 'dark'} title={`Switch to ${nextTheme} theme`} onClick={() => setTheme((current) => current === 'dark' ? 'light' : 'dark')}><ThemeIcon theme={theme} /></button>
        </div>
      </header>

      <div className="phasebar" aria-label="Compiler phases">
        <div className="phase-track">{phases.map((phase, index) => {
          const current = loadingTab === activeTab && phaseForMode[activeMode] === index;
          const complete = result?.status === 'success' && phaseForMode[activeMode] >= index;
          return <div className={`phase-item${current ? ' is-current' : ''}${complete ? ' is-complete' : ''}`} key={phase}>
            <span className="phase-node">{complete ? '✓' : String(index + 1).padStart(2, '0')}</span><span>{phase}</span>
          </div>;
        })}</div>
        <div className={`compiler-status ${result?.status === 'success' ? 'is-success' : result ? 'is-error' : ''}`} aria-live="polite">
          <span className="status-dot" />{statusText}
        </div>
      </div>

      <main className="workbench">
        <section className="workbench-panel source-panel" aria-labelledby="source-heading">
          <div className="panel-heading source-heading">
            <div className="panel-title-wrap"><span className="panel-indicator source-indicator" /><h1 id="source-heading">Source</h1><span className="file-chip">{fileName}</span></div>
            <span className="panel-meta">C++17</span>
          </div>
          <div className="editor-toolbar">
            <div className="editor-file-actions">
              <input ref={fileInput} className="visually-hidden" type="file" accept=".cpp,.cc,.cxx,.h,.hpp,text/plain" onChange={openFile} aria-label="Choose a C++ source file" />
              <button type="button" className="editor-action" onClick={() => fileInput.current?.click()}><svg viewBox="0 0 16 16" aria-hidden="true"><path d="M2.2 8.2 8 2.4l5.8 5.8M8 2.8v10.8M3 13.6h10" /></svg>Open</button>
              <button type="button" className="editor-action" onClick={saveFile}><svg viewBox="0 0 16 16" aria-hidden="true"><path d="M2.5 2.5h9l2 2v9h-11zM5 2.5v4h6v-4M5 13.5V9h6v4.5" /></svg>Save</button>
              <select className="editor-action example-picker" aria-label="Load an example" value="" onChange={loadExample}>
                <option value="" disabled>Examples</option>
                {examples.map((example) => <option key={example.name} value={example.name}>{example.name}</option>)}
              </select>
            </div>
            <span className="editor-language"><span className="language-dot" />C++</span>
          </div>
          <div className="editor-frame">
            <CodeMirror value={source} height="100%" theme={theme === 'dark' ? oneDark : 'light'} extensions={[cpp()]} onChange={setSource}
              basicSetup={{ lineNumbers: true, foldGutter: false, highlightActiveLineGutter: true, highlightActiveLine: true }}
              className="source-editor" aria-label="C++ source editor" />
            {!source && <div className="editor-placeholder" aria-hidden="true"><span>Start with your C++ subset program</span><span>Use Open or Examples to load source.</span></div>}
          </div>
          <div className="editor-footer"><span><span className="footer-dot" />{source.length.toLocaleString()} characters</span><span>UTF-8&nbsp; · &nbsp;C++17</span></div>
        </section>

        <section className="workbench-panel output-panel" aria-labelledby="output-heading">
          <div className="panel-heading output-heading">
            <div className="panel-title-wrap"><span className="panel-indicator output-indicator" /><h2 id="output-heading">Compiler output</h2></div>
            <div className="api-indicator"><span className={`api-dot${apiConnected ? ' is-connected' : ''}`} />{apiConnected ? 'API connected' : 'API offline'}</div>
          </div>
          <div className="tab-strip" role="tablist" aria-label="Compiler output views">
            {tabs.map((tab) => <button key={tab.id} id={`tab-${tab.id.replaceAll(' ', '-')}`} type="button" role="tab" aria-selected={activeTab === tab.id} aria-controls="compiler-panel" className={`output-tab${activeTab === tab.id ? ' is-active' : ''}`} onClick={() => selectTab(tab.id)}>{tab.id}</button>)}
          </div>
          <div className="result-toolbar"><span className="result-mode">{activeTab === 'Run' ? '--exe + run' : activeMode}</span><span className="result-meta">{loadingTab === activeTab ? (activeTab === 'Run' ? 'Compiling and running…' : 'Running compiler…') : result ? `Exit code ${result.exitCode ?? 'unavailable'}` : 'Run a phase to see its output'}</span></div>
          {activeTab === 'Run' && (
            <div className="program-input-box">
              <div className="program-input-header">
                <label className="program-input-label" htmlFor="program-stdin">Program Input (stdin)</label>
                <div className="program-input-actions">
                  <span className="program-input-hint">Passed to std::cin · Ctrl+Enter to run</span>
                  {programInput && (
                    <button type="button" className="program-input-clear" onClick={() => setProgramInput('')}>Clear</button>
                  )}
                  <button type="button" className="program-run-inline" disabled={loadingTab !== null} onClick={runProgram}>
                    {loadingTab === 'Run' ? 'Running…' : 'Run'}
                  </button>
                </div>
              </div>
              <textarea
                id="program-stdin"
                className="program-input-textarea"
                rows={4}
                value={programInput}
                onChange={(event) => setProgramInput(event.currentTarget.value)}
                onKeyDown={(event) => {
                  if ((event.ctrlKey || event.metaKey) && event.key === 'Enter' && loadingTab === null) {
                    event.preventDefault();
                    runProgram();
                  }
                }}
                placeholder="Enter input values for std::cin (e.g. 21 or 10 20)"
                spellCheck={false}
              />
            </div>
          )}
          <div className="result-pane" id="compiler-panel" role="tabpanel" aria-labelledby={`tab-${activeTab.replaceAll(' ', '-')}`} aria-live="polite">
            {loadingTab === activeTab ? <div className="result-placeholder"><span className="loading-ring" /><strong>{activeTab === 'Run' ? 'Running program' : 'Compiling source'}</strong><span>{activeTab === 'Run' ? 'Building executable and feeding stdin…' : 'Waiting for the C++ frontend…'}</span></div>
              : result ? <pre className="compiler-result">{combinedOutput || (result.status === 'success' && activeTab === 'Run' ? '(program finished with no output)' : result.status)}</pre>
                : <div className="result-placeholder"><span className="result-glyph">&lt;/&gt;</span><strong>{activeTab}</strong><span>{activeTab === 'Run' ? 'Enter optional stdin input above and click Run.' : 'Select a view to run this compiler phase.'}</span></div>}
          </div>
          <div className="output-footer"><span className={`connection-dot${apiConnected ? ' is-connected' : ''}`} /><span>{apiConnected ? 'Connected to OptiQ C++ compiler' : apiBase ? `Waiting for compiler API at ${apiBase}` : 'Waiting for compiler API — start the server or add ?api=http://localhost:3001'}</span><span className="footer-spacer" />{result && <span>{result.status === 'success' ? 'SUCCESS' : result.status.toUpperCase()}</span>}</div>
        </section>
      </main>

      <footer className="statusbar"><span className="status-left"><span className="status-mark">O</span>OptiQ Studio<span className="status-separator">/</span>C++ subset</span><span className="status-right">{fileName} <span className="status-separator">·</span> {theme === 'dark' ? 'Dark' : 'Light'} theme</span></footer>
    </div>
  );
}

export default App;
