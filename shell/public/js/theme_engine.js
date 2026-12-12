/**
 * KiraOS v0.1.0-alpha — Theme & Performance Engine
 * Manages Light / Dark / Auto themes, 6 accent color palettes, and
 * Fast Graphics Mode (zero-blur composite for Intel HD / legacy GPUs).
 */
(function initKiraThemeEngine() {
  'use strict';

  const STORAGE = Object.freeze({
    mode: 'kira.theme.mode',
    accent: 'kira.theme.accent',
    fast: 'kira.theme.fastGraphics',
  });

  const ACCENTS = Object.freeze([
    { id: 'ocean', label: 'Ocean', hex: '#2563eb' },
    { id: 'emerald', label: 'Emerald', hex: '#059669' },
    { id: 'coral', label: 'Coral', hex: '#e11d48' },
    { id: 'violet', label: 'Violet', hex: '#7c3aed' },
    { id: 'amber', label: 'Amber', hex: '#d97706' },
    { id: 'mono', label: 'Slate', hex: '#475569' },
  ]);

  const MODES = Object.freeze(['light', 'dark', 'auto']);

  function safeGet(key, fallback) {
    try {
      const val = window.localStorage.getItem(key);
      return val !== null ? val : fallback;
    } catch (_) {
      return fallback;
    }
  }

  function safeSet(key, val) {
    try {
      window.localStorage.setItem(key, String(val));
    } catch (_) {
      /* ignore restricted storage */
    }
  }

  function resolveEffectiveTheme(mode) {
    if (mode === 'light' || mode === 'dark') return mode;
    if (window.matchMedia && window.matchMedia('(prefers-color-scheme: light)').matches) {
      return 'light';
    }
    return 'dark';
  }

  let currentMode = safeGet(STORAGE.mode, 'dark');
  if (!MODES.includes(currentMode)) currentMode = 'dark';

  let currentAccent = safeGet(STORAGE.accent, 'ocean');
  if (!ACCENTS.some((a) => a.id === currentAccent)) currentAccent = 'ocean';

  let fastGraphics = safeGet(STORAGE.fast, 'false') === 'true';

  function applyState() {
    const effective = resolveEffectiveTheme(currentMode);
    const root = document.documentElement;
    root.setAttribute('data-theme', effective);
    root.setAttribute('data-theme-pref', currentMode);
    root.setAttribute('data-accent', currentAccent);
    root.setAttribute('data-perf', fastGraphics ? 'fast' : 'balanced');

    const meta = document.querySelector('meta[name="color-scheme"]');
    if (meta) meta.setAttribute('content', effective === 'light' ? 'light' : 'dark');

    syncPopoverUi();
    window.dispatchEvent(new CustomEvent('kira:theme-change', {
      detail: { mode: currentMode, effective, accent: currentAccent, fastGraphics },
    }));
  }

  function setMode(mode) {
    if (!MODES.includes(mode)) return;
    currentMode = mode;
    safeSet(STORAGE.mode, mode);
    applyState();
  }

  function setAccent(accent) {
    if (!ACCENTS.some((a) => a.id === accent)) return;
    currentAccent = accent;
    safeSet(STORAGE.accent, accent);
    applyState();
  }

  function setFastGraphics(enabled) {
    fastGraphics = Boolean(enabled);
    safeSet(STORAGE.fast, fastGraphics ? 'true' : 'false');
    applyState();
  }

  function toggleMode() {
    const eff = resolveEffectiveTheme(currentMode);
    setMode(eff === 'light' ? 'dark' : 'light');
  }

  let popoverEl = null;
  let triggerBtn = null;

  function syncPopoverUi() {
    if (triggerBtn) {
      const eff = resolveEffectiveTheme(currentMode);
      const lbl = triggerBtn.querySelector('[data-theme-label]');
      if (lbl) lbl.textContent = eff === 'light' ? 'Light' : 'Dark';
    }
    if (!popoverEl) return;
    popoverEl.querySelectorAll('[data-mode-opt]').forEach((btn) => {
      btn.classList.toggle('is-active', btn.getAttribute('data-mode-opt') === currentMode);
    });
    popoverEl.querySelectorAll('[data-accent-opt]').forEach((btn) => {
      btn.classList.toggle('is-active', btn.getAttribute('data-accent-opt') === currentAccent);
    });
    const perfBtn = popoverEl.querySelector('[data-fast-toggle]');
    if (perfBtn) {
      perfBtn.classList.toggle('is-active', fastGraphics);
      perfBtn.textContent = fastGraphics ? 'ON' : 'OFF';
    }
  }

  let topbarObserver = null;

  function ensureTriggerInTopbar() {
    const topbarRight = document.getElementById('topbar-right');
    if (!topbarRight || !triggerBtn) return;
    if (!topbarRight.contains(triggerBtn)) {
      topbarRight.prepend(triggerBtn);
    }
  }

  function mountQuickSwitcher() {
    if (document.getElementById('kira-theme-trigger')) return;
    const topbarRight = document.getElementById('topbar-right');
    if (!topbarRight) return;

    triggerBtn = document.createElement('button');
    triggerBtn.id = 'kira-theme-trigger';
    triggerBtn.type = 'button';
    triggerBtn.className = 'kira-theme-trigger';
    triggerBtn.setAttribute('aria-label', 'Switch theme and accent color');
    triggerBtn.setAttribute('aria-haspopup', 'dialog');
    triggerBtn.setAttribute('aria-expanded', 'false');
    triggerBtn.innerHTML = '<span class="kira-theme-dot" aria-hidden="true"></span><span data-theme-label>Dark</span>';
    topbarRight.prepend(triggerBtn);

    popoverEl = document.createElement('div');
    popoverEl.id = 'kira-theme-popover';
    popoverEl.className = 'kira-theme-popover';
    popoverEl.setAttribute('role', 'dialog');
    popoverEl.setAttribute('aria-label', 'Appearance & Performance');

    const swatchesHtml = ACCENTS.map(
      (a) => `<button type="button" class="kira-swatch-btn" data-accent-opt="${a.id}" title="${a.label}" aria-label="${a.label} accent" style="background:${a.hex};color:${a.hex};"></button>`
    ).join('');

    popoverEl.innerHTML = `
      <p class="kira-theme-section-title">Appearance</p>
      <div class="kira-theme-modes">
        <button type="button" class="kira-theme-mode-btn" data-mode-opt="light">Light</button>
        <button type="button" class="kira-theme-mode-btn" data-mode-opt="dark">Dark</button>
        <button type="button" class="kira-theme-mode-btn" data-mode-opt="auto">Auto</button>
      </div>
      <p class="kira-theme-section-title">Accent Color</p>
      <div class="kira-theme-swatches">${swatchesHtml}</div>
      <div class="kira-perf-row">
        <div>
          <strong>Fast Graphics</strong>
          <span class="kira-perf-sub">Disable blur for Intel HD / legacy GPUs</span>
        </div>
        <button type="button" class="kira-perf-toggle" data-fast-toggle>OFF</button>
      </div>
    `;
    document.body.appendChild(popoverEl);

    triggerBtn.addEventListener('click', (ev) => {
      ev.stopPropagation();
      const open = popoverEl.classList.toggle('is-open');
      triggerBtn.setAttribute('aria-expanded', open ? 'true' : 'false');
    });

    popoverEl.addEventListener('click', (ev) => {
      const m = ev.target.closest('[data-mode-opt]');
      if (m) { setMode(m.getAttribute('data-mode-opt')); return; }
      const a = ev.target.closest('[data-accent-opt]');
      if (a) { setAccent(a.getAttribute('data-accent-opt')); return; }
      if (ev.target.closest('[data-fast-toggle]')) { setFastGraphics(!fastGraphics); }
    });

    document.addEventListener('click', (ev) => {
      if (!popoverEl.classList.contains('is-open')) return;
      if (!popoverEl.contains(ev.target) && !triggerBtn.contains(ev.target)) {
        popoverEl.classList.remove('is-open');
        triggerBtn.setAttribute('aria-expanded', 'false');
      }
    });

    document.addEventListener('keydown', (ev) => {
      if (ev.key === 'Escape' && popoverEl.classList.contains('is-open')) {
        popoverEl.classList.remove('is-open');
        triggerBtn.setAttribute('aria-expanded', 'false');
      }
    });

    if (!topbarObserver) {
      topbarObserver = new MutationObserver(() => ensureTriggerInTopbar());
      topbarObserver.observe(topbarRight, { childList: true });
    }
    setTimeout(ensureTriggerInTopbar, 300);
    setTimeout(ensureTriggerInTopbar, 1000);
    syncPopoverUi();
  }

  window.KiraTheme = Object.freeze({
    ACCENTS,
    MODES,
    getState: () => ({
      mode: currentMode,
      effective: resolveEffectiveTheme(currentMode),
      accent: currentAccent,
      fastGraphics,
    }),
    setMode,
    setAccent,
    setFastGraphics,
    toggleMode,
  });

  if (window.matchMedia) {
    window.matchMedia('(prefers-color-scheme: light)').addEventListener('change', () => {
      if (currentMode === 'auto') applyState();
    });
  }

  applyState();
  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', mountQuickSwitcher, { once: true });
  } else {
    mountQuickSwitcher();
  }
})();
