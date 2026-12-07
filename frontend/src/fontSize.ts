export type FontSize = number;

export const DEFAULT_FONT_SIZE: FontSize = 14;
export const MIN_FONT_SIZE: FontSize = 12;
export const MAX_FONT_SIZE: FontSize = 20;

const storageKey = 'optiq-studio-font-size';

export function readInitialFontSize(): FontSize {
  try {
    const saved = window.localStorage.getItem(storageKey);
    if (saved !== null) {
      const parsed = Number(saved);
      if (Number.isFinite(parsed)) {
        return Math.min(MAX_FONT_SIZE, Math.max(MIN_FONT_SIZE, Math.round(parsed)));
      }
    }
  } catch {
    // Storage can be disabled by the browser; use the default size.
  }

  return DEFAULT_FONT_SIZE;
}

export function applyFontSize(size: FontSize): void {
  document.documentElement.style.fontSize = String(size) + 'px';
}