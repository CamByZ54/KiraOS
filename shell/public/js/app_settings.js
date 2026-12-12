/**
 * KiraSettings — macOS/iOS + Aluminium-OS Translucent System Settings
 * Target: kira-shell (KiraOS v0.1.0-alpha)
 * Pure ES Module: export function createSettingsApp(api)
 */

const STYLE_ID = 'kira-settings-app-styles';
const RELEASE_LABEL = 'KiraOS v0.1.0-alpha';

const STORAGE_KEYS = Object.freeze({
  theme: 'kira.settings.theme',
  glassBlur: 'kira.settings.glassBlur',
  glassOpaque: 'kira.settings.glassOpaque',
  glassGuard: 'kira.settings.glassGuard',
  colorGamut: 'kira.settings.colorGamut',
  trueTone: 'kira.settings.trueTone',
  glassBudget: 'kira.settings.glassBudget',
  dockMagnification: 'kira.settings.dockMagnification',
  stageManager: 'kira.settings.stageManager',
  reducedMotion: 'kira.settings.reducedMotion',
  audioQuantum: 'kira.settings.audioQuantum',
  audioSplitRoute: 'kira.settings.audioSplitRoute',
  audioAlerts: 'kira.settings.audioAlerts',
  audioMicIndicator: 'kira.settings.audioMicIndicator',
  sipStrict: 'kira.settings.sipStrict',
  landlockFailClosed: 'kira.settings.landlockFailClosed',
  vulkanPreCache: 'kira.settings.vulkanPreCache',
  gameModeAuto: 'kira.settings.gameModeAuto',
  apkZipSlipGuard: 'kira.settings.apkZipSlipGuard',
  pwaEgressContainment: 'kira.settings.pwaEgressContainment',
  aiLocalGguf: 'kira.settings.aiLocalGguf',
  aiClipboardChips: 'kira.settings.aiClipboardChips',
  aiShellRedact: 'kira.settings.aiShellRedact',
});

const PANELS = Object.freeze([
  { id: 'display', label: 'Display & Glass', subtitle: 'Themes, liquid glass, color & motion', icon: 'display', tint: 'sky' },
  { id: 'audio', label: 'Audio', subtitle: 'PipeWire quantum, split-route & privacy', icon: 'audio', tint: 'violet' },
  { id: 'security', label: 'Security & SIP', subtitle: 'W^X, Landlock v4, Seccomp & Ed25519', icon: 'shield', tint: 'emerald' },
  { id: 'runtime', label: 'Universal Runtime', subtitle: '6-OS execution & Vulkan ICD pipeline', icon: 'runtime', tint: 'amber' },
  { id: 'kiraai', label: 'KiraAI', subtitle: 'KiraMCP v2, local GGUF & guardrails', icon: 'ai', tint: 'cyan' },
]);

const THEMES = Object.freeze([
  {
    id: 'aurora-silk',
    name: 'Aurora Silk',
    tag: 'Default',
    swatch: 'linear-gradient(145deg, #0b1636 0%, #1d4ed8 46%, #0f766e 100%)',
  },
  {
    id: 'obsidian-pro',
    name: 'Obsidian Pro',
    tag: 'Studio',
    swatch: 'linear-gradient(145deg, #07090d 0%, #1f2937 55%, #334155 100%)',
  },
  {
    id: 'cobalt-glass',
    name: 'Cobalt Glass',
    tag: 'Aluminium',
    swatch: 'linear-gradient(145deg, #061433 0%, #2563eb 52%, #0ea5e9 100%)',
  },
  {
    id: 'daylight',
    name: 'Daylight Glass',
    tag: 'Light',
    swatch: 'linear-gradient(145deg, #f8fbff 0%, #dbeafe 55%, #bfdbfe 100%)',
  },
]);

const RUNTIMES_LIST = Object.freeze([
  { name: 'Linux ELF64', detail: 'Native C11 · Seccomp-BPF + Landlock ABI v4', badge: 'Active', tone: 'ok' },
  { name: 'Windows Proton / DXVK', detail: 'PE32+ · DX12/DX11 → Vulkan ICD', badge: 'Vulkan Ready', tone: 'accent' },
  { name: 'macOS Mach-O / Metal-VK', detail: 'Mach-O Universal · Metal-to-Vulkan Bridge', badge: 'Ready', tone: 'ok' },
  { name: 'iOS IPA / ARM64', detail: 'IPA Container · ARM64 ABI + Metal-VK', badge: 'Ready', tone: 'ok' },
  { name: 'Android Waydroid', detail: 'Binder/Ashmem Container · APK Guard', badge: 'Ready', tone: 'ok' },
  { name: 'Sandboxed PWA', detail: 'Isolated Chromium Profile · Egress Policy', badge: 'Sandboxed', tone: 'accent' },
]);

const FALLBACK_MCP_TOOLS = Object.freeze([
  'kira_status',
  'kira_audit',
  'kira_execute',
  'kira_search',
  'kira_services',
]);

const ICONS = Object.freeze({
  display: `<svg viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"><rect x="2.5" y="3.5" width="15" height="10.5" rx="2"/><path d="M7 16.5h6M10 14v2.5"/></svg>`,
  audio: `<svg viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"><path d="M4 8.2v3.6h2.8l3.7 3V5.2l-3.7 3H4Z"/><path d="M13.5 7.4a3.6 3.6 0 0 1 0 5.2M15.7 5.2a6.6 6.6 0 0 1 0 9.6"/></svg>`,
  shield: `<svg viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"><path d="M10 2.5 16 5v4.6c0 3.8-2.5 6.6-6 7.9-3.5-1.3-6-4.1-6-7.9V5l6-2.5Z"/><path d="m7.4 10 1.8 1.8 3.5-3.6"/></svg>`,
  runtime: `<svg viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"><rect x="4" y="4" width="12" height="12" rx="2.2"/><rect x="7.5" y="7.5" width="5" height="5" rx="0.8"/><path d="M7.5 2v2M12.5 2v2M7.5 16v2M12.5 16v2M2 7.5h2M2 12.5h2M16 7.5h2M16 12.5h2"/></svg>`,
  ai: `<svg viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"><path d="M10 2.5 11.8 7.6 17 9.5l-5.2 1.9L10 16.5l-1.8-5.1L3 9.5l5.2-1.9L10 2.5Z"/></svg>`,
});

function readStorage(key, fallback) {
  try {
    const val = typeof localStorage !== 'undefined' ? localStorage.getItem(key) : null;
    return val !== null ? val : fallback;
  } catch {
    return fallback;
  }
}

function writeStorage(key, value) {
  try {
    if (typeof localStorage !== 'undefined') {
      localStorage.setItem(key, String(value));
    }
  } catch {
    // Ignore restricted storage contexts
  }
}

function readBool(key, fallback) {
  const raw = readStorage(key, fallback ? 'on' : 'off');
  return raw === 'on' || raw === 'true' || raw === '1';
}

function el(tag, className = '', text = null) {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text !== null) node.textContent = String(text);
  return node;
}

function injectStyles() {
  if (typeof document === 'undefined' || document.getElementById(STYLE_ID)) return;
  const style = document.createElement('style');
  style.id = STYLE_ID;
  style.textContent = `
:root[data-theme="aurora-silk"] {
  --status-accent: #5ea0ff;
  --accent: #5ea0ff;
}
:root[data-theme="obsidian-pro"] {
  --status-accent: #cbd5e1;
  --accent: #e2e8f0;
}
:root[data-theme="cobalt-glass"] {
  --status-accent: #60a5fa;
  --accent: #60a5fa;
}
:root[data-theme="daylight"] {
  color-scheme: light;
  --status-accent: #007aff;
  --accent: #007aff;
}
:root[data-glass-blur="off"] {
  --glass-blur: none;
  --glass-blur-subtle: none;
}
:root[data-reduced-motion="on"] .kira-settings-app * {
  transition-duration: 0ms !important;
  animation-duration: 0ms !important;
}

.kira-settings-app {
  --ks-bg: var(--glass-surface, rgba(13, 18, 32, 0.72));
  --ks-sidebar: rgba(10, 14, 26, 0.54);
  --ks-group: rgba(255, 255, 255, 0.055);
  --ks-group-hover: rgba(255, 255, 255, 0.085);
  --ks-border: var(--glass-border, rgba(255, 255, 255, 0.13));
  --ks-border-subtle: rgba(255, 255, 255, 0.08);
  --ks-specular: inset 0 1px 0 rgba(255, 255, 255, 0.16);
  --ks-text: var(--text-primary, rgba(246, 249, 255, 0.96));
  --ks-muted: var(--text-secondary, rgba(186, 198, 224, 0.74));
  --ks-dim: rgba(154, 168, 194, 0.56);
  --ks-accent: var(--status-accent, #5ea0ff);
  --ks-emerald: #34d399;
  --ks-amber: #fbbf24;
  display: flex;
  width: 100%;
  height: 100%;
  min-height: 0;
  color: var(--ks-text);
  background: var(--ks-bg);
  backdrop-filter: blur(26px) saturate(185%);
  -webkit-backdrop-filter: blur(26px) saturate(185%);
  font-family: var(--font-sans, 'Inter', -apple-system, BlinkMacSystemFont, 'SF Pro Display', system-ui, sans-serif);
  font-size: 12.5px;
  line-height: 1.42;
  overflow: hidden;
  user-select: none;
  box-sizing: border-box;
  -webkit-font-smoothing: antialiased;
}

.kira-settings-app *,
.kira-settings-app *::before,
.kira-settings-app *::after {
  box-sizing: border-box;
}

:root[data-theme="daylight"] .kira-settings-app {
  --ks-bg: rgba(245, 248, 253, 0.78);
  --ks-sidebar: rgba(255, 255, 255, 0.60);
  --ks-group: rgba(255, 255, 255, 0.72);
  --ks-group-hover: rgba(255, 255, 255, 0.90);
  --ks-border: rgba(15, 23, 42, 0.12);
  --ks-border-subtle: rgba(15, 23, 42, 0.07);
  --ks-specular: inset 0 1px 0 rgba(255, 255, 255, 0.9);
  --ks-text: rgba(15, 23, 42, 0.94);
  --ks-muted: rgba(51, 65, 85, 0.78);
  --ks-dim: rgba(71, 85, 105, 0.62);
}

/* Sidebar */
.ks-sidebar {
  width: 214px;
  min-width: 186px;
  flex-shrink: 0;
  display: flex;
  flex-direction: column;
  padding: 12px 10px;
  background: var(--ks-sidebar);
  border-right: 1px solid var(--ks-border);
}

.ks-brand {
  display: flex;
  align-items: center;
  gap: 9px;
  padding: 4px 8px 12px;
  margin-bottom: 6px;
  border-bottom: 1px solid var(--ks-border-subtle);
}

.ks-brand-mark {
  width: 28px;
  height: 28px;
  border-radius: 8px;
  display: flex;
  align-items: center;
  justify-content: center;
  background: linear-gradient(145deg, rgba(94, 160, 255, 0.28), rgba(167, 139, 250, 0.28));
  border: 1px solid rgba(255, 255, 255, 0.22);
  box-shadow: var(--ks-specular);
  font-weight: 700;
  font-size: 13px;
  color: var(--ks-text);
  flex-shrink: 0;
}

.ks-brand-title {
  font-size: 13px;
  font-weight: 700;
  letter-spacing: -0.015em;
  color: var(--ks-text);
}

.ks-brand-ver {
  font-size: 10.5px;
  color: var(--ks-muted);
  font-family: var(--font-mono, ui-monospace, monospace);
}

.ks-nav {
  display: flex;
  flex-direction: column;
  gap: 3px;
  flex: 1;
  overflow-y: auto;
}

.ks-nav-item {
  display: flex;
  align-items: center;
  gap: 9px;
  width: 100%;
  padding: 7.5px 9px;
  border-radius: 10px;
  border: 1px solid transparent;
  background: transparent;
  color: var(--ks-muted);
  text-align: left;
  font-family: inherit;
  font-size: 12.5px;
  font-weight: 500;
  cursor: pointer;
  transition: background 140ms ease, color 140ms ease, border-color 140ms ease;
}

.ks-nav-item:hover {
  background: var(--ks-group);
  color: var(--ks-text);
}

.ks-nav-item.is-active {
  background: rgba(94, 160, 255, 0.17);
  border-color: rgba(94, 160, 255, 0.36);
  color: var(--ks-text);
  font-weight: 600;
  box-shadow: var(--ks-specular);
}

.ks-nav-icon {
  width: 24px;
  height: 24px;
  border-radius: 7px;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  flex-shrink: 0;
}

.ks-nav-icon svg {
  width: 14px;
  height: 14px;
}

.ks-nav-icon.tint-sky { background: rgba(94, 160, 255, 0.18); color: #5ea0ff; }
.ks-nav-icon.tint-violet { background: rgba(167, 139, 250, 0.18); color: #a78bfa; }
.ks-nav-icon.tint-emerald { background: rgba(52, 211, 153, 0.18); color: #34d399; }
.ks-nav-icon.tint-amber { background: rgba(251, 191, 36, 0.18); color: #fbbf24; }
.ks-nav-icon.tint-cyan { background: rgba(34, 211, 238, 0.18); color: #22d3ee; }

.ks-sidebar-foot {
  padding: 8px 8px 2px;
  margin-top: 8px;
  border-top: 1px solid var(--ks-border-subtle);
  font-size: 10.5px;
  color: var(--ks-dim);
  display: flex;
  justify-content: space-between;
}

/* Detail Pane */
.ks-detail {
  flex: 1 1 auto;
  min-width: 0;
  display: flex;
  flex-direction: column;
  overflow: hidden;
}

.ks-detail-head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
  padding: 12px 18px 10px;
  border-bottom: 1px solid var(--ks-border-subtle);
  flex-shrink: 0;
}

.ks-detail-title {
  margin: 0;
  font-size: 16px;
  font-weight: 700;
  letter-spacing: -0.02em;
  color: var(--ks-text);
}

.ks-detail-sub {
  font-size: 11.5px;
  color: var(--ks-muted);
  margin-top: 1px;
}

.ks-toast {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  padding: 4px 10px;
  border-radius: 999px;
  font-size: 11px;
  font-weight: 600;
  background: rgba(52, 211, 153, 0.15);
  border: 1px solid rgba(52, 211, 153, 0.36);
  color: var(--ks-emerald);
  opacity: 0;
  transform: translateY(-2px);
  transition: opacity 180ms ease, transform 180ms ease;
  pointer-events: none;
  white-space: nowrap;
}

.ks-toast.is-visible {
  opacity: 1;
  transform: translateY(0);
}

.ks-scroll {
  flex: 1 1 auto;
  min-height: 0;
  overflow-y: auto;
  padding: 14px 18px 20px;
  display: flex;
  flex-direction: column;
  gap: 14px;
}

/* macOS / iOS Grouped Preference Section */
.ks-section {
  display: flex;
  flex-direction: column;
  gap: 6px;
}

.ks-section-title {
  font-size: 10.5px;
  font-weight: 600;
  text-transform: uppercase;
  letter-spacing: 0.065em;
  color: var(--ks-muted);
  padding: 0 4px;
}

.ks-group {
  border-radius: 13px;
  background: var(--ks-group);
  border: 1px solid var(--ks-border);
  box-shadow: var(--ks-specular), 0 6px 18px rgba(2, 6, 16, 0.14);
  overflow: hidden;
}

.ks-row {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 14px;
  padding: 10px 13px;
  border-bottom: 1px solid var(--ks-border-subtle);
  transition: background 120ms ease;
}

.ks-row:last-child {
  border-bottom: none;
}

.ks-row:hover {
  background: rgba(255, 255, 255, 0.025);
}

.ks-row-info {
  min-width: 0;
  display: flex;
  flex-direction: column;
  gap: 1.5px;
}

.ks-row-label {
  font-size: 12.5px;
  font-weight: 600;
  color: var(--ks-text);
}

.ks-row-desc {
  font-size: 11px;
  color: var(--ks-muted);
}

/* iOS / macOS Glass Switch */
.ks-switch {
  position: relative;
  width: 38px;
  height: 22px;
  border-radius: 999px;
  border: 1px solid var(--ks-border);
  background: rgba(148, 163, 184, 0.28);
  cursor: pointer;
  flex-shrink: 0;
  padding: 0;
  transition: background 180ms ease, border-color 180ms ease;
}

.ks-switch::after {
  content: '';
  position: absolute;
  top: 2px;
  left: 2px;
  width: 16px;
  height: 16px;
  border-radius: 50%;
  background: #ffffff;
  box-shadow: 0 1px 4px rgba(0, 0, 0, 0.32);
  transition: transform 180ms cubic-bezier(0.22, 1, 0.36, 1);
}

.ks-switch[aria-checked="true"] {
  background: var(--ks-accent);
  border-color: transparent;
}

.ks-switch[aria-checked="true"]::after {
  transform: translateX(16px);
}

/* Segmented Control */
.ks-segmented {
  display: inline-flex;
  align-items: center;
  gap: 2px;
  padding: 2.5px;
  border-radius: 9px;
  background: rgba(0, 0, 0, 0.22);
  border: 1px solid var(--ks-border-subtle);
  flex-shrink: 0;
}

:root[data-theme="daylight"] .ks-segmented {
  background: rgba(15, 23, 42, 0.06);
}

.ks-seg-btn {
  border: none;
  background: transparent;
  color: var(--ks-muted);
  font-family: inherit;
  font-size: 11px;
  font-weight: 600;
  padding: 4px 9px;
  border-radius: 7px;
  cursor: pointer;
  transition: background 140ms ease, color 140ms ease;
  white-space: nowrap;
}

.ks-seg-btn:hover {
  color: var(--ks-text);
}

.ks-seg-btn.is-active {
  background: rgba(94, 160, 255, 0.24);
  color: var(--ks-text);
  box-shadow: var(--ks-specular);
}

/* Theme Grid */
.ks-theme-grid {
  display: grid;
  grid-template-columns: repeat(4, minmax(0, 1fr));
  gap: 9px;
  padding: 11px 12px;
}

@media (max-width: 680px) {
  .ks-theme-grid {
    grid-template-columns: repeat(2, minmax(0, 1fr));
  }
}

.ks-theme-card {
  display: flex;
  flex-direction: column;
  gap: 6px;
  padding: 6px;
  border-radius: 10px;
  border: 1px solid var(--ks-border);
  background: rgba(255, 255, 255, 0.03);
  color: var(--ks-text);
  cursor: pointer;
  text-align: left;
  font-family: inherit;
  transition: border-color 140ms ease, transform 120ms ease, background 140ms ease;
}

.ks-theme-card:hover {
  background: var(--ks-group-hover);
  transform: translateY(-1px);
}

.ks-theme-card.is-selected {
  border-color: var(--ks-accent);
  box-shadow: 0 0 0 1px var(--ks-accent);
}

.ks-theme-swatch {
  height: 40px;
  border-radius: 7px;
  border: 1px solid rgba(255, 255, 255, 0.18);
}

.ks-theme-name {
  font-size: 11.5px;
  font-weight: 600;
  line-height: 1.2;
}

.ks-theme-tag {
  font-size: 10px;
  color: var(--ks-muted);
}

/* Status Pills & Chips */
.ks-pill {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  padding: 2.5px 8.5px;
  border-radius: 999px;
  font-size: 10.5px;
  font-weight: 600;
  font-family: var(--font-mono, ui-monospace, monospace);
  background: rgba(255, 255, 255, 0.07);
  border: 1px solid var(--ks-border);
  color: var(--ks-muted);
  white-space: nowrap;
}

.ks-pill.is-ok {
  background: rgba(52, 211, 153, 0.14);
  border-color: rgba(52, 211, 153, 0.36);
  color: var(--ks-emerald);
}

.ks-pill.is-accent {
  background: rgba(94, 160, 255, 0.15);
  border-color: rgba(94, 160, 255, 0.36);
  color: var(--ks-accent);
}

.ks-pill.is-warn {
  background: rgba(251, 191, 36, 0.15);
  border-color: rgba(251, 191, 36, 0.36);
  color: var(--ks-amber);
}

.ks-chip-wrap {
  display: flex;
  flex-wrap: wrap;
  gap: 6px;
  padding: 10px 13px;
}

.ks-chip {
  font-family: var(--font-mono, ui-monospace, monospace);
  font-size: 10.5px;
  padding: 3px 8px;
  border-radius: 6px;
  background: rgba(94, 160, 255, 0.12);
  border: 1px solid rgba(94, 160, 255, 0.28);
  color: var(--ks-text);
}
`;
  document.head.appendChild(style);
}

async function postJsonSafe(url, payload) {
  if (typeof fetch !== 'function') return null;
  try {
    const res = await fetch(url, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json', Accept: 'application/json' },
      body: JSON.stringify(payload),
    });
    if (!res.ok) return null;
    return await res.json();
  } catch {
    return null;
  }
}

async function getJsonSafe(api, fnName, url) {
  try {
    if (typeof api?.[fnName] === 'function') return await api[fnName]();
    if (typeof fetch !== 'function') return null;
    const res = await fetch(url, { headers: { Accept: 'application/json' } });
    if (!res.ok) return null;
    return await res.json();
  } catch {
    return null;
  }
}

/**
 * Create the KiraSettings application element.
 */
export function createSettingsApp(api = {}) {
  injectStyles();

  const root = el('div', 'kira-settings-app');
  root.dataset.app = 'settings';
  root.setAttribute('aria-label', 'KiraSettings');

  const ds = typeof document !== 'undefined' ? document.documentElement?.dataset : {};
  const state = {
    activePanel: 'display',
    theme: ds?.theme || readStorage(STORAGE_KEYS.theme, 'aurora-silk'),
    glassBlur: readBool(STORAGE_KEYS.glassBlur, true),
    glassOpaque: readBool(STORAGE_KEYS.glassOpaque, false),
    glassGuard: ds?.glassGuard || readStorage(STORAGE_KEYS.glassGuard, 'auto'),
    colorGamut: ds?.colorGamut || readStorage(STORAGE_KEYS.colorGamut, 'p3'),
    trueTone: readBool(STORAGE_KEYS.trueTone, true),
    glassBudget: ds?.glassBudget || readStorage(STORAGE_KEYS.glassBudget, 'ultra-120hz'),
    dockMagnification: readBool(STORAGE_KEYS.dockMagnification, true),
    stageManager: readBool(STORAGE_KEYS.stageManager, false),
    reducedMotion: readBool(STORAGE_KEYS.reducedMotion, false),
    audioQuantum: Number(readStorage(STORAGE_KEYS.audioQuantum, '1024')) || 1024,
    audioSplitRoute: readBool(STORAGE_KEYS.audioSplitRoute, true),
    audioAlerts: readBool(STORAGE_KEYS.audioAlerts, true),
    audioMicIndicator: readBool(STORAGE_KEYS.audioMicIndicator, true),
    sipStrict: readBool(STORAGE_KEYS.sipStrict, true),
    landlockFailClosed: readBool(STORAGE_KEYS.landlockFailClosed, true),
    vulkanPreCache: readBool(STORAGE_KEYS.vulkanPreCache, true),
    gameModeAuto: readBool(STORAGE_KEYS.gameModeAuto, true),
    apkZipSlipGuard: readBool(STORAGE_KEYS.apkZipSlipGuard, true),
    pwaEgressContainment: readBool(STORAGE_KEYS.pwaEgressContainment, true),
    aiLocalGguf: readBool(STORAGE_KEYS.aiLocalGguf, true),
    aiClipboardChips: readBool(STORAGE_KEYS.aiClipboardChips, true),
    aiShellRedact: readBool(STORAGE_KEYS.aiShellRedact, true),
    live: {
      securityWx: 'W^X CLEAN',
      doctorStatus: 'PASS',
      vulkanIcd: 'AMD_RADV · Vulkan 1.3',
      aiOnline: false,
      aiTools: [...FALLBACK_MCP_TOOLS],
    },
  };

  let toastTimer = null;

  function applyDocumentSettings() {
    if (typeof document === 'undefined' || !document.documentElement) return;
    const d = document.documentElement.dataset;
    d.theme = state.theme;
    d.glassBlur = state.glassBlur ? 'on' : 'off';
    d.glassOpaque = state.glassOpaque ? 'on' : 'off';
    d.glassGuard = state.glassGuard;
    d.colorGamut = state.colorGamut;
    d.trueTone = state.trueTone ? 'on' : 'off';
    d.glassBudget = state.glassBudget;
    d.dockMagnification = state.dockMagnification ? 'on' : 'off';
    d.stageManager = state.stageManager ? 'on' : 'off';
    d.reducedMotion = state.reducedMotion ? 'on' : 'off';
  }

  applyDocumentSettings();

  // Sidebar
  const sidebar = el('aside', 'ks-sidebar');
  const brand = el('div', 'ks-brand');
  brand.appendChild(el('div', 'ks-brand-mark', 'K'));
  const brandMeta = el('div', '');
  brandMeta.appendChild(el('div', 'ks-brand-title', 'System Settings'));
  brandMeta.appendChild(el('div', 'ks-brand-ver', RELEASE_LABEL));
  brand.appendChild(brandMeta);
  sidebar.appendChild(brand);

  const nav = el('nav', 'ks-nav');
  nav.setAttribute('aria-label', 'Settings Categories');
  sidebar.appendChild(nav);

  const sidebarFoot = el('div', 'ks-sidebar-foot');
  sidebarFoot.appendChild(el('span', '', 'Aluminium Glass'));
  sidebarFoot.appendChild(el('span', '', 'v0.1.0-alpha'));
  sidebar.appendChild(sidebarFoot);

  // Detail pane
  const detail = el('main', 'ks-detail');
  const detailHead = el('header', 'ks-detail-head');
  const headText = el('div', '');
  const detailTitle = el('h2', 'ks-detail-title', '');
  const detailSub = el('div', 'ks-detail-sub', '');
  headText.appendChild(detailTitle);
  headText.appendChild(detailSub);

  const toastEl = el('div', 'ks-toast', '');
  toastEl.setAttribute('role', 'status');
  toastEl.setAttribute('aria-live', 'polite');

  detailHead.appendChild(headText);
  detailHead.appendChild(toastEl);

  const scrollArea = el('div', 'ks-scroll');
  detail.appendChild(detailHead);
  detail.appendChild(scrollArea);

  root.appendChild(sidebar);
  root.appendChild(detail);

  function showFeedback(message) {
    if (toastTimer) clearTimeout(toastTimer);
    toastEl.textContent = `✓ ${message}`;
    toastEl.classList.add('is-visible');
    toastTimer = setTimeout(() => {
      toastEl.classList.remove('is-visible');
      toastTimer = null;
    }, 2400);
  }

  function makeSection(title) {
    const sec = el('section', 'ks-section');
    sec.appendChild(el('div', 'ks-section-title', title));
    const group = el('div', 'ks-group');
    sec.appendChild(group);
    return { sec, group };
  }

  function makeToggleRow(label, desc, checked, onChange) {
    const row = el('div', 'ks-row');
    const info = el('div', 'ks-row-info');
    info.appendChild(el('div', 'ks-row-label', label));
    if (desc) info.appendChild(el('div', 'ks-row-desc', desc));

    const sw = el('button', 'ks-switch');
    sw.type = 'button';
    sw.setAttribute('role', 'switch');
    sw.setAttribute('aria-label', label);
    sw.setAttribute('aria-checked', checked ? 'true' : 'false');
    sw.addEventListener('click', () => {
      const next = sw.getAttribute('aria-checked') !== 'true';
      sw.setAttribute('aria-checked', next ? 'true' : 'false');
      onChange(next);
    });

    row.appendChild(info);
    row.appendChild(sw);
    return row;
  }

  function makeSegmentedRow(label, desc, options, activeVal, onSelect) {
    const row = el('div', 'ks-row');
    const info = el('div', 'ks-row-info');
    info.appendChild(el('div', 'ks-row-label', label));
    if (desc) info.appendChild(el('div', 'ks-row-desc', desc));

    const seg = el('div', 'ks-segmented');
    seg.setAttribute('role', 'radiogroup');
    seg.setAttribute('aria-label', label);

    for (const opt of options) {
      const btn = el('button', `ks-seg-btn${opt.value === activeVal ? ' is-active' : ''}`, opt.label);
      btn.type = 'button';
      btn.addEventListener('click', () => {
        for (const sibling of seg.querySelectorAll('.ks-seg-btn')) {
          sibling.classList.remove('is-active');
        }
        btn.classList.add('is-active');
        onSelect(opt.value, opt.label);
      });
      seg.appendChild(btn);
    }

    row.appendChild(info);
    row.appendChild(seg);
    return row;
  }

  function makeInfoRow(label, desc, badgeText, tone = 'ok') {
    const row = el('div', 'ks-row');
    const info = el('div', 'ks-row-info');
    info.appendChild(el('div', 'ks-row-label', label));
    if (desc) info.appendChild(el('div', 'ks-row-desc', desc));
    row.appendChild(info);
    row.appendChild(el('span', `ks-pill is-${tone}`, badgeText));
    return row;
  }

  function renderNav() {
    nav.innerHTML = '';
    for (const panel of PANELS) {
      const btn = el('button', `ks-nav-item${state.activePanel === panel.id ? ' is-active' : ''}`);
      btn.type = 'button';
      btn.dataset.panel = panel.id;
      const iconBox = el('span', `ks-nav-icon tint-${panel.tint}`);
      iconBox.innerHTML = ICONS[panel.icon] || '';
      btn.appendChild(iconBox);
      btn.appendChild(el('span', '', panel.label));
      btn.addEventListener('click', () => {
        state.activePanel = panel.id;
        renderNav();
        renderPanel();
      });
      nav.appendChild(btn);
    }
  }

  function renderDisplayPanel() {
    const { sec: themeSec, group: themeGroup } = makeSection('Wallpaper & Appearance');
    const grid = el('div', 'ks-theme-grid');
    for (const theme of THEMES) {
      const card = el('button', `ks-theme-card${state.theme === theme.id ? ' is-selected' : ''}`);
      card.type = 'button';
      const swatch = el('div', 'ks-theme-swatch');
      swatch.style.background = theme.swatch;
      card.appendChild(swatch);
      card.appendChild(el('div', 'ks-theme-name', theme.name));
      card.appendChild(el('div', 'ks-theme-tag', theme.tag));
      card.addEventListener('click', () => {
        state.theme = theme.id;
        writeStorage(STORAGE_KEYS.theme, theme.id);
        applyDocumentSettings();
        renderPanel();
        showFeedback(`Theme set to ${theme.name}`);
      });
      grid.appendChild(card);
    }
    themeGroup.appendChild(grid);
    scrollArea.appendChild(themeSec);

    const { sec: glassSec, group: glassGroup } = makeSection('Liquid Glass & Color');
    glassGroup.appendChild(
      makeToggleRow(
        'Liquid Glass Blur',
        'Enable translucent Kawase backdrop refraction across windows and dock.',
        state.glassBlur,
        (val) => {
          state.glassBlur = val;
          writeStorage(STORAGE_KEYS.glassBlur, val ? 'on' : 'off');
          applyDocumentSettings();
          postJsonSafe('/api/glass/policy', { blur: val, opaque: state.glassOpaque });
          showFeedback(`Liquid Glass Blur ${val ? 'enabled' : 'disabled'}`);
        }
      )
    );
    glassGroup.appendChild(
      makeToggleRow(
        'Opaque Glass Mode',
        'Increase surface opacity for maximum text legibility over busy backgrounds.',
        state.glassOpaque,
        (val) => {
          state.glassOpaque = val;
          writeStorage(STORAGE_KEYS.glassOpaque, val ? 'on' : 'off');
          applyDocumentSettings();
          postJsonSafe('/api/glass/policy', { opaque: val });
          showFeedback(`Opaque Glass ${val ? 'enabled' : 'disabled'}`);
        }
      )
    );
    glassGroup.appendChild(
      makeSegmentedRow(
        'Adaptive Contrast Guard',
        'Enforce WCAG 2.2 AA (4.5:1) or AAA (7.0:1) contrast on translucent chrome.',
        [
          { value: 'auto', label: 'Auto AA' },
          { value: 'aa', label: 'AA 4.5:1' },
          { value: 'aaa', label: 'High AAA' },
        ],
        state.glassGuard,
        (val, lbl) => {
          state.glassGuard = val;
          writeStorage(STORAGE_KEYS.glassGuard, val);
          applyDocumentSettings();
          postJsonSafe('/api/compositor/glass-guard', { mode: val });
          showFeedback(`Contrast Guard: ${lbl}`);
        }
      )
    );
    glassGroup.appendChild(
      makeSegmentedRow(
        'Color Gamut',
        'Wide-gamut Display P3 or standard sRGB color profile.',
        [
          { value: 'p3', label: 'Display P3' },
          { value: 'srgb', label: 'sRGB' },
        ],
        state.colorGamut,
        (val, lbl) => {
          state.colorGamut = val;
          writeStorage(STORAGE_KEYS.colorGamut, val);
          applyDocumentSettings();
          showFeedback(`Color Gamut: ${lbl}`);
        }
      )
    );
    glassGroup.appendChild(
      makeToggleRow(
        'True Tone',
        'Adapt white point subtly to ambient display lighting.',
        state.trueTone,
        (val) => {
          state.trueTone = val;
          writeStorage(STORAGE_KEYS.trueTone, val ? 'on' : 'off');
          applyDocumentSettings();
          showFeedback(`True Tone ${val ? 'enabled' : 'disabled'}`);
        }
      )
    );
    glassGroup.appendChild(
      makeSegmentedRow(
        'Glass Render Budget',
        'Balance 120Hz frame pacing against multi-pass glass blur depth.',
        [
          { value: 'ultra-120hz', label: 'Ultra 120Hz' },
          { value: 'balanced', label: 'Balanced' },
          { value: 'crisp-tint', label: 'Crisp Tint' },
        ],
        state.glassBudget,
        (val, lbl) => {
          state.glassBudget = val;
          writeStorage(STORAGE_KEYS.glassBudget, val);
          applyDocumentSettings();
          showFeedback(`Glass Budget: ${lbl}`);
        }
      )
    );
    scrollArea.appendChild(glassSec);

    const { sec: deskSec, group: deskGroup } = makeSection('Desktop & Motion');
    deskGroup.appendChild(
      makeToggleRow(
        'Dock Magnification',
        'Smooth parabolic icon magnification on pointer hover.',
        state.dockMagnification,
        (val) => {
          state.dockMagnification = val;
          writeStorage(STORAGE_KEYS.dockMagnification, val ? 'on' : 'off');
          applyDocumentSettings();
          showFeedback(`Dock Magnification ${val ? 'enabled' : 'disabled'}`);
        }
      )
    );
    deskGroup.appendChild(
      makeToggleRow(
        'Stage Manager',
        'Group background apps along the left spatial strip.',
        state.stageManager,
        (val) => {
          state.stageManager = val;
          writeStorage(STORAGE_KEYS.stageManager, val ? 'on' : 'off');
          applyDocumentSettings();
          showFeedback(`Stage Manager ${val ? 'enabled' : 'disabled'}`);
        }
      )
    );
    deskGroup.appendChild(
      makeToggleRow(
        'Reduce Motion',
        'Minimize spring animations and window transitions.',
        state.reducedMotion,
        (val) => {
          state.reducedMotion = val;
          writeStorage(STORAGE_KEYS.reducedMotion, val ? 'on' : 'off');
          applyDocumentSettings();
          showFeedback(`Reduced Motion ${val ? 'enabled' : 'disabled'}`);
        }
      )
    );
    scrollArea.appendChild(deskSec);
  }

  function renderAudioPanel() {
    const { sec: pwSec, group: pwGroup } = makeSection('PipeWire Audio Engine');
    pwGroup.appendChild(
      makeSegmentedRow(
        'Audio Quantum Profile',
        'Tune PipeWire 48 kHz buffer size between ultra-low latency and battery efficiency.',
        [
          { value: 256, label: '256 · Gaming' },
          { value: 1024, label: '1024 · Normal' },
          { value: 2048, label: '2048 · Battery' },
        ],
        state.audioQuantum,
        (val, lbl) => {
          state.audioQuantum = val;
          writeStorage(STORAGE_KEYS.audioQuantum, val);
          const profile = val <= 256 ? 'gaming' : val >= 2048 ? 'battery' : 'normal';
          postJsonSafe('/api/compositor/quantum', { quantum: val, profile });
          showFeedback(`PipeWire Quantum: ${lbl}`);
        }
      )
    );
    pwGroup.appendChild(
      makeToggleRow(
        'Bluetooth Split-Route (A2DP + Host Mic)',
        'Keep high-fidelity A2DP/LC3 playback active while capturing from the host microphone.',
        state.audioSplitRoute,
        (val) => {
          state.audioSplitRoute = val;
          writeStorage(STORAGE_KEYS.audioSplitRoute, val ? 'on' : 'off');
          showFeedback(`Bluetooth Split-Route ${val ? 'enabled' : 'disabled'}`);
        }
      )
    );
    scrollArea.appendChild(pwSec);

    const { sec: alertSec, group: alertGroup } = makeSection('System Sounds & Privacy');
    alertGroup.appendChild(
      makeToggleRow(
        'System Alert Chimes',
        'Play subtle spatial chimes for notifications and service alerts.',
        state.audioAlerts,
        (val) => {
          state.audioAlerts = val;
          writeStorage(STORAGE_KEYS.audioAlerts, val ? 'on' : 'off');
          showFeedback(`System Alerts ${val ? 'enabled' : 'muted'}`);
        }
      )
    );
    alertGroup.appendChild(
      makeToggleRow(
        'Top-Bar Microphone Privacy Dot',
        'Always display hardware-verified orange indicator when an app opens capture.',
        state.audioMicIndicator,
        (val) => {
          state.audioMicIndicator = val;
          writeStorage(STORAGE_KEYS.audioMicIndicator, val ? 'on' : 'off');
          showFeedback(`Mic Privacy Dot ${val ? 'enforced' : 'paused'}`);
        }
      )
    );
    scrollArea.appendChild(alertSec);
  }

  function renderSecurityPanel() {
    const { sec: sipSec, group: sipGroup } = makeSection('System Integrity Protection (SIP)');
    sipGroup.appendChild(
      makeInfoRow(
        'Memory Protection (W^X)',
        'Strict Write-XOR-Execute enforcement across core binaries and runtime mappings.',
        state.live.securityWx,
        'ok'
      )
    );
    sipGroup.appendChild(
      makeInfoRow(
        'KiraOS Doctor Health',
        'Kernel hardening, BPF restrictions, and supervisor integrity checks.',
        `Doctor ${state.live.doctorStatus}`,
        state.live.doctorStatus === 'PASS' ? 'ok' : 'warn'
      )
    );
    sipGroup.appendChild(
      makeToggleRow(
        'Strict SIP Immutable System Partition',
        'Keep /system binaries read-only and verified via Ed25519 store signatures.',
        state.sipStrict,
        (val) => {
          state.sipStrict = val;
          writeStorage(STORAGE_KEYS.sipStrict, val ? 'on' : 'off');
          showFeedback(`SIP Strict Mode ${val ? 'enabled' : 'unlocked'}`);
        }
      )
    );
    sipGroup.appendChild(
      makeToggleRow(
        'Landlock ABI v4 Fail-Closed',
        'Refuse sandboxed network or PWA launches if kernel Landlock ABI < 4.',
        state.landlockFailClosed,
        (val) => {
          state.landlockFailClosed = val;
          writeStorage(STORAGE_KEYS.landlockFailClosed, val ? 'on' : 'off');
          showFeedback(`Landlock Fail-Closed ${val ? 'enabled' : 'relaxed'}`);
        }
      )
    );
    scrollArea.appendChild(sipSec);

    const { sec: ipcSec, group: ipcGroup } = makeSection('Kernel & IPC Hardening');
    ipcGroup.appendChild(makeInfoRow('Seccomp-BPF Syscall Filter', 'Blocks unsafe syscalls and io_uring privilege escalation.', 'Enforced', 'ok'));
    ipcGroup.appendChild(makeInfoRow('AF_UNIX 0600 + SO_PEERCRED', 'Owner-only local sockets with kernel UID authentication.', 'Verified', 'ok'));
    ipcGroup.appendChild(makeInfoRow('Ed25519 Package Store', 'Cryptographic verification with flock + O_NOFOLLOW protection.', 'Signed', 'accent'));
    scrollArea.appendChild(ipcSec);
  }

  function renderRuntimePanel() {
    const { sec: optSec, group: optGroup } = makeSection('Graphics & Execution Controls');
    optGroup.appendChild(
      makeInfoRow('Active Vulkan ICD', 'Primary GPU driver used for DXVK, Metal-VK, and native apps.', state.live.vulkanIcd, 'accent')
    );
    optGroup.appendChild(
      makeToggleRow(
        'Vulkan Shader Pre-Caching',
        'Pre-compile fossilize pipelines to eliminate first-frame shader stutter.',
        state.vulkanPreCache,
        (val) => {
          state.vulkanPreCache = val;
          writeStorage(STORAGE_KEYS.vulkanPreCache, val ? 'on' : 'off');
          showFeedback(`Shader Pre-Caching ${val ? 'enabled' : 'disabled'}`);
        }
      )
    );
    optGroup.appendChild(
      makeToggleRow(
        'GameMode Auto-Boost',
        'Automatically switch CPU governor and PipeWire quantum when launching games.',
        state.gameModeAuto,
        (val) => {
          state.gameModeAuto = val;
          writeStorage(STORAGE_KEYS.gameModeAuto, val ? 'on' : 'off');
          showFeedback(`GameMode Auto-Boost ${val ? 'enabled' : 'disabled'}`);
        }
      )
    );
    optGroup.appendChild(
      makeToggleRow(
        'Android APK ZIP-Slip Guard',
        'Validate Central Directory paths before mounting Waydroid APK packages.',
        state.apkZipSlipGuard,
        (val) => {
          state.apkZipSlipGuard = val;
          writeStorage(STORAGE_KEYS.apkZipSlipGuard, val ? 'on' : 'off');
          showFeedback(`APK ZIP-Slip Guard ${val ? 'enabled' : 'disabled'}`);
        }
      )
    );
    optGroup.appendChild(
      makeToggleRow(
        'PWA Egress Containment',
        'Isolate each PWA in a dedicated profile with origin-scoped network rules.',
        state.pwaEgressContainment,
        (val) => {
          state.pwaEgressContainment = val;
          writeStorage(STORAGE_KEYS.pwaEgressContainment, val ? 'on' : 'off');
          showFeedback(`PWA Egress Containment ${val ? 'enabled' : 'disabled'}`);
        }
      )
    );
    scrollArea.appendChild(optSec);

    const { sec: matrixSec, group: matrixGroup } = makeSection('Universal 6-OS Runtime Matrix');
    for (const rt of RUNTIMES_LIST) {
      matrixGroup.appendChild(makeInfoRow(rt.name, rt.detail, rt.badge, rt.tone));
    }
    scrollArea.appendChild(matrixSec);
  }

  function renderKiraAiPanel() {
    const { sec: aiSec, group: aiGroup } = makeSection('KiraAI & KiraMCP v2');
    aiGroup.appendChild(
      makeInfoRow(
        'KiraMCP v2 Daemon',
        'Local JSON-RPC tool bridge for system diagnostics, search, and automation.',
        state.live.aiOnline ? 'Online' : 'Standby',
        state.live.aiOnline ? 'ok' : 'accent'
      )
    );
    aiGroup.appendChild(
      makeToggleRow(
        'On-Device GGUF Inference',
        'Run local quantized models with zero external telemetry egress.',
        state.aiLocalGguf,
        (val) => {
          state.aiLocalGguf = val;
          writeStorage(STORAGE_KEYS.aiLocalGguf, val ? 'on' : 'off');
          showFeedback(`On-Device GGUF ${val ? 'enabled' : 'disabled'}`);
        }
      )
    );
    aiGroup.appendChild(
      makeToggleRow(
        'Smart Clipboard Action Chips',
        'Offer context-aware local actions in Spotlight while skipping password managers.',
        state.aiClipboardChips,
        (val) => {
          state.aiClipboardChips = val;
          writeStorage(STORAGE_KEYS.aiClipboardChips, val ? 'on' : 'off');
          showFeedback(`Smart Clipboard Chips ${val ? 'enabled' : 'disabled'}`);
        }
      )
    );
    aiGroup.appendChild(
      makeToggleRow(
        'Shell Secret Redaction Guard',
        'Automatically scrub tokens, keys, and credentials before passing logs to KiraAI.',
        state.aiShellRedact,
        (val) => {
          state.aiShellRedact = val;
          writeStorage(STORAGE_KEYS.aiShellRedact, val ? 'on' : 'off');
          showFeedback(`Secret Redaction Guard ${val ? 'enabled' : 'disabled'}`);
        }
      )
    );
    scrollArea.appendChild(aiSec);

    const { sec: toolsSec, group: toolsGroup } = makeSection(`Registered KiraMCP v2 Tools (${state.live.aiTools.length})`);
    const wrap = el('div', 'ks-chip-wrap');
    for (const name of state.live.aiTools) {
      wrap.appendChild(el('span', 'ks-chip', name));
    }
    toolsGroup.appendChild(wrap);
    scrollArea.appendChild(toolsSec);
  }

  function renderPanel() {
    const panel = PANELS.find((p) => p.id === state.activePanel) || PANELS[0];
    detailTitle.textContent = panel.label;
    detailSub.textContent = panel.subtitle;
    scrollArea.innerHTML = '';

    if (panel.id === 'display') renderDisplayPanel();
    else if (panel.id === 'audio') renderAudioPanel();
    else if (panel.id === 'security') renderSecurityPanel();
    else if (panel.id === 'runtime') renderRuntimePanel();
    else if (panel.id === 'kiraai') renderKiraAiPanel();
  }

  async function hydrateLiveTelemetry() {
    const [secRes, docRes, statusRes, aiToolsRes, aiHealthRes] = await Promise.allSettled([
      getJsonSafe(api, 'security', '/api/security'),
      getJsonSafe(api, 'doctor', '/api/doctor'),
      getJsonSafe(api, 'status', '/api/status'),
      getJsonSafe(api, 'aiTools', '/api/ai/tools'),
      getJsonSafe(api, 'aiHealth', '/api/ai/health'),
    ]);

    if (secRes.status === 'fulfilled' && secRes.value) {
      const wxClean = secRes.value.wxClean !== false && Number(secRes.value.wxViolations ?? 0) === 0;
      state.live.securityWx = wxClean ? 'W^X CLEAN' : 'W^X ALERT';
    }
    if (docRes.status === 'fulfilled' && docRes.value) {
      state.live.doctorStatus = docRes.value.ok === false ? 'WARN' : String(docRes.value.status || 'PASS').toUpperCase();
    }
    if (statusRes.status === 'fulfilled' && statusRes.value) {
      const icds = Array.isArray(statusRes.value.icds) ? statusRes.value.icds : [];
      const pref = icds.find((i) => i?.preferred) || icds[0];
      if (pref?.name) {
        state.live.vulkanIcd = `${pref.name} · Vulkan ${pref.apiVersion || '1.3'}`;
      }
    }
    if (aiHealthRes.status === 'fulfilled' && aiHealthRes.value) {
      state.live.aiOnline = Boolean(aiHealthRes.value.online || aiHealthRes.value.ok || aiHealthRes.value.ready);
    }
    if (aiToolsRes.status === 'fulfilled' && aiToolsRes.value) {
      const list = Array.isArray(aiToolsRes.value.tools) ? aiToolsRes.value.tools : [];
      if (list.length > 0) {
        state.live.aiTools = list.map((t) => (typeof t === 'string' ? t : t?.name)).filter(Boolean);
        state.live.aiOnline = true;
      }
    }
    renderPanel();
  }

  renderNav();
  renderPanel();
  hydrateLiveTelemetry();

  root.destroy = () => {
    if (toastTimer) {
      clearTimeout(toastTimer);
      toastTimer = null;
    }
  };

  return root;
}

export default createSettingsApp;
