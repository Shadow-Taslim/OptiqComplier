import { StrictMode } from 'react';
import { createRoot } from 'react-dom/client';
import App from './App';
import { applyFontSize, readInitialFontSize } from './fontSize';
import { applyTheme, readInitialTheme } from './theme';
import './styles.css';

const theme = readInitialTheme();
const fontSize = readInitialFontSize();
applyTheme(theme);
applyFontSize(fontSize);

createRoot(document.getElementById('root')!).render(
  <StrictMode>
    <App initialTheme={theme} initialFontSize={fontSize} />
  </StrictMode>,
);