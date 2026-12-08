import { spawn } from 'node:child_process';
import { existsSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import path from 'node:path';
import express from 'express';

const app = express();
const port = Number(process.env.PORT) || 3001;
const maxSourceBytes = 256 * 1024;
const executionTimeoutMs = 10_000;
const maxOutputBytes = 1024 * 1024;
const modes = new Set([
  '--tokens', '--parse', '--ast', '--symbols', '--semantic', '--check', '--tac', '--optimize',
]);
const repoRoot = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const defaultCompilerBinary = process.platform === 'win32' ? 'optiq_cpp.exe' : 'optiq_cpp';
const compilerPath = process.env.OPTIQ_COMPILER
  ? path.resolve(process.env.OPTIQ_COMPILER)
  : path.join(repoRoot, 'build', 'cpp-frontend', defaultCompilerBinary);
const defaultMingwBin = 'C:\\Users\\USER\\AppData\\Local\\Microsoft\\WinGet\\Packages\\BrechtSanders.WinLibs.POSIX.UCRT_Microsoft.Winget.Source_8wekyb3d8bbwe\\mingw64\\bin';
const extraCompilerPath = (process.env.OPTIQ_COMPILER_PATH ?? (process.platform === 'win32' ? defaultMingwBin : ''))
  .split(path.delimiter)
  .filter(Boolean)
  .filter((entry) => existsSync(entry));

const compilerEnv = { ...process.env };
const inheritedPath = Object.entries(compilerEnv)
  .filter(([key]) => key.toUpperCase() === 'PATH')
  .map(([, value]) => value);
for (const key of Object.keys(compilerEnv)) {
  if (key.toUpperCase() === 'PATH') delete compilerEnv[key];
}
compilerEnv.PATH = [...extraCompilerPath, ...inheritedPath].filter(Boolean).join(path.delimiter);

app.use((req, res, next) => {
  res.set('Access-Control-Allow-Origin', '*');
  res.set('Access-Control-Allow-Methods', 'GET,POST,OPTIONS');
  res.set('Access-Control-Allow-Headers', 'Content-Type');
  if (req.method === 'OPTIONS') return res.sendStatus(204);
  next();
});

app.use(express.json({ limit: '300kb', strict: true }));

app.get('/api/health', (_req, res) => {
  res.json({ status: 'ok' });
});

app.post('/api/compile', (req, res) => {
  const { source, mode } = req.body ?? {};
  if (typeof source !== 'string' || typeof mode !== 'string') {
    return res.status(400).json({ exitCode: null, stdout: '', stderr: 'Expected string fields: source and mode.', status: 'invalid_request' });
  }
  if (Buffer.byteLength(source, 'utf8') > maxSourceBytes) {
    return res.status(413).json({ exitCode: null, stdout: '', stderr: `Source exceeds the ${maxSourceBytes}-byte limit.`, status: 'source_too_large' });
  }
  if (!modes.has(mode)) {
    return res.status(400).json({ exitCode: null, stdout: '', stderr: 'Unsupported compiler mode.', status: 'invalid_mode' });
  }

  const child = spawn(compilerPath, [mode], {
    shell: false,
    stdio: ['pipe', 'pipe', 'pipe'],
    windowsHide: true,
    env: compilerEnv,
  });
  let stdout = '';
  let stderr = '';
  let outputBytes = 0;
  let timedOut = false;
  let outputLimited = false;
  let responded = false;
  const timer = setTimeout(() => {
    timedOut = true;
    child.kill();
  }, executionTimeoutMs);

  const collect = (target, chunk) => {
    outputBytes += chunk.length;
    if (outputBytes > maxOutputBytes) {
      outputLimited = true;
      child.kill();
      return target;
    }
    return target + chunk.toString('utf8');
  };
  child.stdout.on('data', (chunk) => { stdout = collect(stdout, chunk); });
  child.stderr.on('data', (chunk) => { stderr = collect(stderr, chunk); });
  child.on('error', (error) => {
    clearTimeout(timer);
    if (responded) return;
    responded = true;
    res.status(503).json({ exitCode: null, stdout, stderr: error.message, status: 'compiler_unavailable' });
  });
  child.on('close', (code) => {
    clearTimeout(timer);
    if (responded) return;
    responded = true;
    const status = timedOut ? 'timeout' : outputLimited ? 'output_limit' : code === 0 ? 'success' : 'error';
    res.json({ exitCode: code, stdout, stderr, status });
  });
  child.stdin.on('error', () => {});
  child.stdin.end(source, 'utf8');
});

app.use((error, _req, res, _next) => {
  if (error?.type === 'entity.too.large') {
    return res.status(413).json({ exitCode: null, stdout: '', stderr: 'Request body is too large.', status: 'request_too_large' });
  }
  if (error instanceof SyntaxError) {
    return res.status(400).json({ exitCode: null, stdout: '', stderr: 'Request body must be valid JSON.', status: 'invalid_json' });
  }
  return res.status(500).json({ exitCode: null, stdout: '', stderr: 'Internal server error.', status: 'error' });
});

const frontendDist = existsSync(path.join(repoRoot, 'dist'))
  ? path.join(repoRoot, 'dist')
  : path.join(repoRoot, 'frontend', 'dist');
if (existsSync(frontendDist)) {
  app.use(express.static(frontendDist));
  app.get(/^\/(?!api\/).*/, (_req, res) => {
    res.sendFile(path.join(frontendDist, 'index.html'));
  });
}

app.listen(port, () => {
  console.log(`OptiQ compiler API listening on port ${port}`);
  console.log(`Compiler binary: ${compilerPath}`);
});
