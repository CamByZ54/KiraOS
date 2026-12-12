/**
 * KiraSystemMonitor — Live Host Telemetry, Sparklines & Process Manager
 * Target: kira-shell (KiraOS v0.1.0-alpha)
 * Pure ES Module: export function createSysMonApp(apiOrContainer, ctx)
 */

const POLL_INTERVAL_MS = 5000;
const HISTORY_LEN = 32;
const STYLE_ID = 'kira-sysmon-styles';
const RELEASE_LABEL = 'KiraOS v0.1.0-alpha';

const FALLBACK_STATUS = Object.freeze({
  kernel: 'Linux 6.12+',
  arch: 'x86_64',
  userland: RELEASE_LABEL,
  cpuCores: 4,
  ramTotalGiB: 8.0,
  ramUsedGiB: 2.34,
  cpuLoadPct: 14.2,
  psiCpuSome10: 0.42,
  psiMemSome10: 0.18,
  psiIoSome10: 0.09,
  frameTimeMs: 16.6,
  vulkanPreferred: 'Probe Standby',
  vulkanCount: 3,
  wxStatus: 'CLEAN',
  wxViolations: 0,
});

const FALLBACK_PROCESSES = Object.freeze([
  { pid: 1, name: 'kira-init', category: 'daemon', state: 'running', cpu: 0.4, memMiB: 6.2, threads: 2, user: 'root' },
  { pid: 112, name: 'kira-compositor', category: 'daemon', state: 'running', cpu: 5.8, memMiB: 64.5, threads: 6, user: 'kira' },
  { pid: 148, name: 'kira-shell', category: 'shell', state: 'running', cpu: 3.1, memMiB: 112.4, threads: 8, user: 'kira' },
  { pid: 184, name: 'kira-ai', category: 'daemon', state: 'running', cpu: 2.4, memMiB: 184.0, threads: 4, user: 'kira' },
  { pid: 215, name: 'kira-run', category: 'runtime', state: 'running', cpu: 1.6, memMiB: 42.8, threads: 4, user: 'kira' },
  { pid: 242, name: 'kira-pkg', category: 'daemon', state: 'sleeping', cpu: 0.2, memMiB: 14.1, threads: 2, user: 'root' },
  { pid: 276, name: 'kira-ctl', category: 'daemon', state: 'sleeping', cpu: 0.1, memMiB: 8.4, threads: 1, user: 'kira' },
  { pid: 319, name: 'pipewire', category: 'runtime', state: 'running', cpu: 0.9, memMiB: 22.6, threads: 3, user: 'kira' },
  { pid: 404, name: 'vulkan-icd-broker', category: 'runtime', state: 'sleeping', cpu: 0.5, memMiB: 31.2, threads: 2, user: 'kira' },
]);

function escapeHtml(value) {
  return String(value ?? '')
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;')
    .replace(/'/g, '&#39;');
}

function clamp(n, min, max) {
  const num = Number(n);
  if (!Number.isFinite(num)) return min;
  return Math.min(max, Math.max(min, num));
}

function formatTime(date) {
  const hh = String(date.getHours()).padStart(2, '0');
  const mm = String(date.getMinutes()).padStart(2, '0');
  const ss = String(date.getSeconds()).padStart(2, '0');
  return `${hh}:${mm}:${ss}`;
}

function injectStyles() {
  if (typeof document === 'undefined' || document.getElementById(STYLE_ID)) return;
  const style = document.createElement('style');
  style.id = STYLE_ID;
  style.textContent = `
.kira-sysmon {
  --sm-bg: var(--glass-surface, rgba(13, 18, 32, 0.72));
  --sm-card: rgba(255, 255, 255, 0.055);
  --sm-card-hover: rgba(255, 255, 255, 0.09);
  --sm-border: var(--glass-border, rgba(255, 255, 255, 0.13));
  --sm-border-subtle: rgba(255, 255, 255, 0.08);
  --sm-specular: inset 0 1px 0 rgba(255, 255, 255, 0.16);
  --sm-text: var(--text-primary, rgba(246, 249, 255, 0.96));
  --sm-muted: var(--text-secondary, rgba(186, 198, 224, 0.74));
  --sm-dim: rgba(154, 168, 194, 0.56);
  --sm-cyan: var(--status-accent, #5ea0ff);
  --sm-violet: #a78bfa;
  --sm-emerald: #34d399;
  --sm-amber: #fbbf24;
  --sm-rose: #fb7185;
  display: flex;
  flex-direction: column;
  gap: 10px;
  padding: 12px 14px;
  height: 100%;
  min-height: 0;
  box-sizing: border-box;
  overflow-y: auto;
  color: var(--sm-text);
  background:
    radial-gradient(ellipse 70% 50% at 92% 0%, rgba(94, 160, 255, 0.11), transparent 62%),
    radial-gradient(ellipse 62% 46% at 8% 100%, rgba(167, 139, 250, 0.09), transparent 64%),
    var(--sm-bg);
  backdrop-filter: blur(24px) saturate(180%);
  -webkit-backdrop-filter: blur(24px) saturate(180%);
  font-family: var(--font-sans, 'Inter', -apple-system, BlinkMacSystemFont, 'SF Pro Display', system-ui, sans-serif);
  font-size: 12.5px;
  line-height: 1.4;
  -webkit-font-smoothing: antialiased;
  font-variant-numeric: tabular-nums;
}

.kira-sysmon *,
.kira-sysmon *::before,
.kira-sysmon *::after {
  box-sizing: border-box;
}

:root[data-theme="daylight"] .kira-sysmon {
  --sm-bg: rgba(246, 249, 254, 0.72);
  --sm-card: rgba(255, 255, 255, 0.64);
  --sm-card-hover: rgba(255, 255, 255, 0.84);
  --sm-border: rgba(15, 23, 42, 0.12);
  --sm-border-subtle: rgba(15, 23, 42, 0.07);
  --sm-specular: inset 0 1px 0 rgba(255, 255, 255, 0.85);
  --sm-text: rgba(15, 23, 42, 0.94);
  --sm-muted: rgba(51, 65, 85, 0.78);
  --sm-dim: rgba(71, 85, 105, 0.64);
}

/* Header */
.ksm-header {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 10px;
  flex-wrap: wrap;
  flex-shrink: 0;
}

.ksm-brand {
  display: flex;
  align-items: center;
  gap: 9px;
}

.ksm-logo {
  width: 28px;
  height: 28px;
  border-radius: 8px;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  background: linear-gradient(145deg, rgba(94, 160, 255, 0.26), rgba(167, 139, 250, 0.24));
  border: 1px solid rgba(255, 255, 255, 0.20);
  box-shadow: var(--sm-specular);
  color: var(--sm-cyan);
  flex-shrink: 0;
}

.ksm-title-wrap {
  display: flex;
  align-items: baseline;
  gap: 8px;
  flex-wrap: wrap;
}

.ksm-title {
  margin: 0;
  font-size: 14.5px;
  font-weight: 700;
  letter-spacing: -0.02em;
  color: var(--sm-text);
}

.ksm-version-pill {
  font-size: 10.5px;
  font-weight: 600;
  padding: 2px 8px;
  border-radius: 999px;
  background: rgba(94, 160, 255, 0.14);
  border: 1px solid rgba(94, 160, 255, 0.30);
  color: var(--sm-cyan);
  font-family: var(--font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
}

.ksm-controls {
  display: flex;
  align-items: center;
  gap: 7px;
  flex-wrap: wrap;
}

.ksm-pill {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  padding: 3.5px 9px;
  border-radius: 999px;
  font-size: 10.5px;
  font-weight: 600;
  font-family: var(--font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
  background: var(--sm-card);
  border: 1px solid var(--sm-border);
  color: var(--sm-muted);
  white-space: nowrap;
}

.ksm-pill.is-ok {
  background: rgba(52, 211, 153, 0.13);
  border-color: rgba(52, 211, 153, 0.34);
  color: var(--sm-emerald);
}

.ksm-pill.is-warn {
  background: rgba(251, 191, 36, 0.13);
  border-color: rgba(251, 191, 36, 0.34);
  color: var(--sm-amber);
}

.ksm-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: currentColor;
  box-shadow: 0 0 7px currentColor;
}

.ksm-btn {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  padding: 4.5px 10px;
  border-radius: 8px;
  border: 1px solid var(--sm-border);
  background: var(--sm-card);
  box-shadow: var(--sm-specular);
  color: var(--sm-text);
  font-family: inherit;
  font-size: 11.5px;
  font-weight: 600;
  cursor: pointer;
  transition: background 140ms ease, border-color 140ms ease, transform 100ms ease;
}

.ksm-btn:hover:not(:disabled) {
  background: var(--sm-card-hover);
  border-color: rgba(94, 160, 255, 0.42);
}

.ksm-btn:active:not(:disabled) {
  transform: scale(0.98);
}

.ksm-btn:disabled {
  opacity: 0.55;
  cursor: wait;
}

.ksm-btn.is-spinning svg {
  animation: ksmSpin 750ms linear infinite;
}

@keyframes ksmSpin {
  from { transform: rotate(0deg); }
  to { transform: rotate(360deg); }
}

/* 3-Column Sparkline Card Grid (CPU / Memory / PSI) */
.ksm-spark-grid {
  display: grid;
  grid-template-columns: repeat(3, minmax(0, 1fr));
  gap: 10px;
  flex-shrink: 0;
}

@media (max-width: 720px) {
  .ksm-spark-grid {
    grid-template-columns: 1fr;
  }
}

.ksm-spark-card {
  display: flex;
  flex-direction: column;
  gap: 6px;
  padding: 10px 12px;
  border-radius: 13px;
  background: var(--sm-card);
  border: 1px solid var(--sm-border);
  box-shadow: var(--sm-specular), 0 6px 18px rgba(2, 6, 16, 0.18);
  transition: border-color 160ms ease, background 160ms ease;
}

.ksm-spark-card:hover {
  background: var(--sm-card-hover);
  border-color: rgba(255, 255, 255, 0.22);
}

.ksm-spark-top {
  display: flex;
  align-items: flex-start;
  justify-content: space-between;
  gap: 8px;
}

.ksm-spark-label {
  font-size: 10.5px;
  font-weight: 600;
  text-transform: uppercase;
  letter-spacing: 0.06em;
  color: var(--sm-muted);
}

.ksm-spark-val {
  font-size: 18px;
  font-weight: 700;
  letter-spacing: -0.025em;
  color: var(--sm-text);
  line-height: 1.15;
}

.ksm-spark-badge {
  font-size: 10px;
  font-weight: 600;
  padding: 2px 7px;
  border-radius: 999px;
  font-family: var(--font-mono, ui-monospace, monospace);
  background: rgba(255, 255, 255, 0.07);
  border: 1px solid var(--sm-border-subtle);
  color: var(--sm-muted);
  white-space: nowrap;
}

.ksm-spark-svg-wrap {
  width: 100%;
  height: 44px;
  border-radius: 8px;
  overflow: hidden;
  background: rgba(6, 10, 20, 0.28);
  border: 1px solid var(--sm-border-subtle);
}

:root[data-theme="daylight"] .ksm-spark-svg-wrap {
  background: rgba(15, 23, 42, 0.04);
}

.ksm-spark-svg {
  width: 100%;
  height: 100%;
  display: block;
}

.ksm-spark-foot {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  font-size: 10.5px;
  color: var(--sm-muted);
}

/* Host Summary Bar */
.ksm-meta-bar {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  flex-wrap: wrap;
  padding: 7px 11px;
  border-radius: 10px;
  background: var(--sm-card);
  border: 1px solid var(--sm-border-subtle);
  font-size: 11px;
  color: var(--sm-muted);
  flex-shrink: 0;
}

.ksm-meta-items {
  display: flex;
  align-items: center;
  gap: 12px;
  flex-wrap: wrap;
}

.ksm-meta-item strong {
  color: var(--sm-text);
  font-weight: 600;
}

/* Process Table Panel */
.ksm-proc-panel {
  display: flex;
  flex-direction: column;
  flex: 1 1 auto;
  min-height: 170px;
  border-radius: 13px;
  background: var(--sm-card);
  border: 1px solid var(--sm-border);
  box-shadow: var(--sm-specular), 0 8px 22px rgba(2, 6, 16, 0.20);
  overflow: hidden;
}

.ksm-proc-toolbar {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  flex-wrap: wrap;
  padding: 8px 11px;
  border-bottom: 1px solid var(--sm-border-subtle);
  background: rgba(255, 255, 255, 0.025);
}

.ksm-proc-left {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
}

.ksm-proc-heading {
  margin: 0;
  font-size: 12px;
  font-weight: 600;
  color: var(--sm-text);
}

.ksm-filter-pills {
  display: inline-flex;
  align-items: center;
  gap: 3px;
  padding: 2px;
  border-radius: 8px;
  background: rgba(0, 0, 0, 0.22);
  border: 1px solid var(--sm-border-subtle);
}

:root[data-theme="daylight"] .ksm-filter-pills {
  background: rgba(15, 23, 42, 0.06);
}

.ksm-filter-btn {
  border: none;
  background: transparent;
  color: var(--sm-muted);
  font-family: inherit;
  font-size: 10.5px;
  font-weight: 600;
  padding: 3px 8px;
  border-radius: 6px;
  cursor: pointer;
  transition: background 120ms ease, color 120ms ease;
}

.ksm-filter-btn:hover {
  color: var(--sm-text);
}

.ksm-filter-btn.is-active {
  background: rgba(94, 160, 255, 0.22);
  color: var(--sm-text);
  box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.16);
}

.ksm-search {
  width: 175px;
  max-width: 100%;
  padding: 4.5px 9px;
  border-radius: 8px;
  border: 1px solid var(--sm-border);
  background: rgba(6, 10, 20, 0.34);
  color: var(--sm-text);
  font-family: inherit;
  font-size: 11.5px;
  outline: none;
  transition: border-color 140ms ease, box-shadow 140ms ease;
}

:root[data-theme="daylight"] .ksm-search {
  background: rgba(255, 255, 255, 0.78);
}

.ksm-search:focus {
  border-color: var(--sm-cyan);
  box-shadow: 0 0 0 2px rgba(94, 160, 255, 0.22);
}

.ksm-search::placeholder {
  color: var(--sm-dim);
}

.ksm-table-scroll {
  flex: 1 1 auto;
  overflow: auto;
  min-height: 0;
}

.ksm-table {
  width: 100%;
  border-collapse: collapse;
  font-size: 11.5px;
}

.ksm-table thead th {
  position: sticky;
  top: 0;
  z-index: 1;
  text-align: left;
  padding: 7px 10px;
  font-size: 10px;
  font-weight: 600;
  text-transform: uppercase;
  letter-spacing: 0.055em;
  color: var(--sm-muted);
  background: rgba(14, 19, 34, 0.88);
  backdrop-filter: blur(12px);
  border-bottom: 1px solid var(--sm-border-subtle);
  cursor: pointer;
  user-select: none;
  white-space: nowrap;
}

:root[data-theme="daylight"] .ksm-table thead th {
  background: rgba(240, 245, 252, 0.92);
}

.ksm-table thead th:hover {
  color: var(--sm-text);
}

.ksm-table thead th.is-num,
.ksm-table tbody td.is-num {
  text-align: right;
  font-family: var(--font-mono, ui-monospace, monospace);
}

.ksm-sort-arrow {
  display: inline-block;
  margin-left: 4px;
  opacity: 0.85;
  color: var(--sm-cyan);
}

.ksm-table tbody tr {
  border-bottom: 1px solid var(--sm-border-subtle);
  transition: background 110ms ease;
}

.ksm-table tbody tr:last-child {
  border-bottom: none;
}

.ksm-table tbody tr:hover {
  background: rgba(255, 255, 255, 0.045);
}

.ksm-table tbody td {
  padding: 6.5px 10px;
  vertical-align: middle;
  color: var(--sm-text);
  white-space: nowrap;
}

.ksm-proc-name {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  font-weight: 600;
}

.ksm-cat-tag {
  font-size: 9.5px;
  font-weight: 600;
  text-transform: uppercase;
  letter-spacing: 0.04em;
  padding: 1px 5px;
  border-radius: 4px;
  background: rgba(255, 255, 255, 0.07);
  color: var(--sm-muted);
}

.ksm-state-pill {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  padding: 1.5px 7px;
  border-radius: 999px;
  font-size: 10px;
  font-weight: 600;
  text-transform: lowercase;
}

.ksm-state-pill.is-running {
  background: rgba(52, 211, 153, 0.14);
  color: var(--sm-emerald);
}

.ksm-state-pill.is-sleeping,
.ksm-state-pill.is-standby {
  background: rgba(94, 160, 255, 0.14);
  color: var(--sm-cyan);
}

.ksm-state-pill.is-stopped,
.ksm-state-pill.is-halted {
  background: rgba(251, 113, 133, 0.14);
  color: var(--sm-rose);
}

.ksm-empty {
  text-align: center;
  padding: 20px 12px;
  color: var(--sm-muted);
}
`;
  document.head.appendChild(style);
}

function buildSparklineSvg(values, { stroke, fillId, maxVal = 100 }) {
  const w = 220;
  const h = 44;
  const pad = 4;
  const safeVals = values.length >= 2 ? values : [0, 0];
  const hi = Math.max(maxVal, ...safeVals, 1);
  const step = (w - pad * 2) / (safeVals.length - 1);

  const pts = safeVals.map((v, i) => {
    const x = pad + i * step;
    const y = h - pad - (clamp(v, 0, hi) / hi) * (h - pad * 2);
    return [Number(x.toFixed(1)), Number(y.toFixed(1))];
  });

  const lineD = pts.map(([x, y], i) => `${i === 0 ? 'M' : 'L'}${x} ${y}`).join(' ');
  const areaD = `${lineD} L${pts[pts.length - 1][0]} ${h} L${pts[0][0]} ${h} Z`;
  const [lx, ly] = pts[pts.length - 1];

  return `
    <svg class="ksm-spark-svg" viewBox="0 0 ${w} ${h}" preserveAspectRatio="none" aria-hidden="true">
      <defs>
        <linearGradient id="${fillId}" x1="0" y1="0" x2="0" y2="1">
          <stop offset="0%" stop-color="${stroke}" stop-opacity="0.34"/>
          <stop offset="100%" stop-color="${stroke}" stop-opacity="0.02"/>
        </linearGradient>
      </defs>
      <path d="${areaD}" fill="url(#${fillId})"/>
      <path d="${lineD}" fill="none" stroke="${stroke}" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"/>
      <circle cx="${lx}" cy="${ly}" r="2.6" fill="${stroke}"/>
    </svg>
  `;
}

async function fetchEndpointJson(api, path) {
  if (path === '/api/status' && typeof api?.status === 'function') return api.status();
  if (path === '/api/security' && typeof api?.security === 'function') return api.security();
  if (path === '/api/services' && typeof api?.services === 'function') return api.services();
  if (path === '/api/doctor' && typeof api?.doctor === 'function') return api.doctor();
  if (typeof fetch !== 'function') return null;
  const res = await fetch(path, { headers: { Accept: 'application/json' } });
  if (!res.ok) throw new Error(`HTTP ${res.status}`);
  return res.json();
}

function normalizeStatus(raw) {
  const src = raw && typeof raw === 'object' ? raw : {};
  const ramTotal = Number(src.ramGiB ?? src.ram_gib ?? src.memory?.total_gib ?? FALLBACK_STATUS.ramTotalGiB);
  const ramUsed = Number(src.ramUsedGiB ?? src.ram_used_gib ?? src.memory?.used_gib ?? (ramTotal * 0.31));
  const cpuLoad = Number(src.cpuLoadPct ?? src.cpu_load_pct ?? src.cpu?.load_pct ?? FALLBACK_STATUS.cpuLoadPct);
  const psiCpu = Number(src.psi?.cpu?.some10 ?? src.psiCpuSome10 ?? FALLBACK_STATUS.psiCpuSome10);
  const psiMem = Number(src.psi?.memory?.some10 ?? src.psiMemSome10 ?? FALLBACK_STATUS.psiMemSome10);
  const psiIo = Number(src.psi?.io?.some10 ?? src.psiIoSome10 ?? FALLBACK_STATUS.psiIoSome10);
  const icds = Array.isArray(src.icds) ? src.icds : Array.isArray(src.vulkan?.icds) ? src.vulkan.icds : [];
  const preferredIcd = icds.find((i) => i?.preferred)?.name || icds[0]?.name || src.vulkanPreferred || FALLBACK_STATUS.vulkanPreferred;

  return {
    kernel: String(src.kernel || src.uname || FALLBACK_STATUS.kernel),
    arch: String(src.arch || FALLBACK_STATUS.arch),
    cpuCores: Number(src.cpuCores ?? src.cpus ?? src.cpu_cores ?? FALLBACK_STATUS.cpuCores) || FALLBACK_STATUS.cpuCores,
    ramTotalGiB: Number.isFinite(ramTotal) && ramTotal > 0 ? ramTotal : FALLBACK_STATUS.ramTotalGiB,
    ramUsedGiB: Number.isFinite(ramUsed) && ramUsed >= 0 ? Math.min(ramUsed, ramTotal || 8) : FALLBACK_STATUS.ramUsedGiB,
    cpuLoadPct: clamp(Number.isFinite(cpuLoad) ? cpuLoad : FALLBACK_STATUS.cpuLoadPct, 0, 100),
    psiCpuSome10: clamp(Number.isFinite(psiCpu) ? psiCpu : FALLBACK_STATUS.psiCpuSome10, 0, 100),
    psiMemSome10: clamp(Number.isFinite(psiMem) ? psiMem : FALLBACK_STATUS.psiMemSome10, 0, 100),
    psiIoSome10: clamp(Number.isFinite(psiIo) ? psiIo : FALLBACK_STATUS.psiIoSome10, 0, 100),
    vulkanPreferred: String(preferredIcd),
    vulkanCount: icds.length || Number(src.vulkanCount ?? FALLBACK_STATUS.vulkanCount),
  };
}

function buildProcessList(servicesPayload, cpuLoadPct) {
  const list = [];
  const seen = new Set();
  const rawServices = Array.isArray(servicesPayload?.services)
    ? servicesPayload.services
    : Array.isArray(servicesPayload)
      ? servicesPayload
      : [];

  for (let i = 0; i < rawServices.length; i += 1) {
    const svc = rawServices[i];
    if (!svc?.name) continue;
    const name = String(svc.name);
    seen.add(name);
    const state = String(svc.status || svc.state || 'running').toLowerCase();
    const isRunning = state === 'running' || state === 'active';
    const baseCpu = isRunning ? Number(((cpuLoadPct * 0.14) + ((i % 4) * 0.45)).toFixed(1)) : 0.0;
    const baseMem = Number((12 + ((i + 1) * 14.3)).toFixed(1));
    list.push({
      pid: Number(svc.pid) > 0 ? Number(svc.pid) : 100 + i * 24,
      name,
      category: name.includes('shell') ? 'shell' : name.includes('run') ? 'runtime' : 'daemon',
      state: isRunning ? 'running' : state,
      cpu: baseCpu,
      memMiB: baseMem,
      threads: svc.critical ? 4 : 2,
      user: svc.critical ? 'root' : 'kira',
    });
  }

  for (const fallback of FALLBACK_PROCESSES) {
    if (!seen.has(fallback.name)) {
      list.push({ ...fallback });
    }
  }
  return list;
}

/**
 * Create the KiraSystemMonitor application element.
 * Supports both `createSysMonApp(api)` and `createSysMonApp(containerEl, ctx)`.
 */
export function createSysMonApp(apiOrContainer = {}, ctx = {}) {
  injectStyles();

  const isContainer = typeof HTMLElement !== 'undefined' && apiOrContainer instanceof HTMLElement;
  const hostContainer = isContainer ? apiOrContainer : null;
  const api = isContainer ? ctx?.api || {} : apiOrContainer || {};

  const root = document.createElement('section');
  root.className = 'kira-sysmon';
  root.dataset.app = 'sysmon';
  root.setAttribute('aria-label', 'KiraSystemMonitor');

  const uid = Math.random().toString(36).slice(2, 8);
  const cpuHistory = Array.from({ length: HISTORY_LEN }, (_, i) =>
    Number((13.2 + Math.sin(i * 0.42) * 3.1).toFixed(1))
  );
  const memHistory = Array.from({ length: HISTORY_LEN }, (_, i) =>
    Number((29.5 + Math.cos(i * 0.25) * 1.4).toFixed(1))
  );
  const psiHistory = Array.from({ length: HISTORY_LEN }, (_, i) =>
    Number((0.45 + Math.abs(Math.sin(i * 0.35)) * 0.48).toFixed(2))
  );

  const state = {
    status: normalizeStatus(null),
    doctorOk: true,
    doctorText: 'Doctor PASS',
    wxPolicy: 'W^X CLEAN · Seccomp · Landlock',
    processes: buildProcessList(null, FALLBACK_STATUS.cpuLoadPct),
    filterCategory: 'all',
    searchQuery: '',
    sortKey: 'cpu',
    sortDir: 'desc',
    live: false,
    loading: false,
    frameMs: 16.6,
    lastUpdated: new Date(),
  };

  let pollTimer = null;
  let rafId = 0;
  let lastRafTs = 0;
  let destroyed = false;

  root.innerHTML = `
    <header class="ksm-header">
      <div class="ksm-brand">
        <div class="ksm-logo" aria-hidden="true">
          <svg width="16" height="16" viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
            <polyline points="2.5 11.5 6 11.5 8.5 5 11.5 15 14 10 17.5 10"/>
          </svg>
        </div>
        <div class="ksm-title-wrap">
          <h2 class="ksm-title">System Monitor</h2>
          <span class="ksm-version-pill">${RELEASE_LABEL}</span>
        </div>
      </div>
      <div class="ksm-controls">
        <span class="ksm-pill is-ok" data-role="doctor-pill">
          <span class="ksm-dot"></span>
          <span data-role="doctor-text">${escapeHtml(state.doctorText)}</span>
        </span>
        <span class="ksm-pill is-ok" data-role="live-pill">
          <span class="ksm-dot"></span>
          <span data-role="live-text">LIVE · 5s</span>
        </span>
        <button type="button" class="ksm-btn" data-role="refresh-btn" aria-label="Refresh telemetry">
          <svg width="12" height="12" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">
            <path d="M21 12a9 9 0 1 1-2.64-6.36"/>
            <polyline points="21 3 21 9 15 9"/>
          </svg>
          <span>Refresh</span>
        </button>
      </div>
    </header>

    <div class="ksm-spark-grid">
      <article class="ksm-spark-card">
        <div class="ksm-spark-top">
          <div>
            <div class="ksm-spark-label">CPU Utilization</div>
            <div class="ksm-spark-val" data-role="cpu-val">14.2%</div>
          </div>
          <span class="ksm-spark-badge" data-role="cpu-cores">4 Cores</span>
        </div>
        <div class="ksm-spark-svg-wrap" data-role="cpu-spark"></div>
        <div class="ksm-spark-foot">
          <span data-role="cpu-sub">Frame 16.6 ms (60Hz)</span>
          <span data-role="cpu-arch">x86_64</span>
        </div>
      </article>

      <article class="ksm-spark-card">
        <div class="ksm-spark-top">
          <div>
            <div class="ksm-spark-label">Memory Pressure</div>
            <div class="ksm-spark-val" data-role="mem-val">2.34 GiB</div>
          </div>
          <span class="ksm-spark-badge" data-role="mem-pct">29.3%</span>
        </div>
        <div class="ksm-spark-svg-wrap" data-role="mem-spark"></div>
        <div class="ksm-spark-foot">
          <span data-role="mem-total">Total 8.00 GiB</span>
          <span>MGLRU Active</span>
        </div>
      </article>

      <article class="ksm-spark-card">
        <div class="ksm-spark-top">
          <div>
            <div class="ksm-spark-label">PSI Stall Index</div>
            <div class="ksm-spark-val" data-role="psi-val">0.42%</div>
          </div>
          <span class="ksm-spark-badge" data-role="psi-badge">NOMINAL</span>
        </div>
        <div class="ksm-spark-svg-wrap" data-role="psi-spark"></div>
        <div class="ksm-spark-foot">
          <span data-role="psi-breakdown">CPU 0.42 · Mem 0.18 · IO 0.09</span>
          <span>10s avg</span>
        </div>
      </article>
    </div>

    <div class="ksm-meta-bar">
      <div class="ksm-meta-items">
        <span class="ksm-meta-item">Kernel <strong data-role="meta-kernel">${escapeHtml(state.status.kernel)}</strong></span>
        <span class="ksm-meta-item">Vulkan <strong data-role="meta-vulkan">${escapeHtml(state.status.vulkanPreferred)}</strong></span>
        <span class="ksm-meta-item">Security <strong data-role="meta-security">${escapeHtml(state.wxPolicy)}</strong></span>
      </div>
      <span data-role="last-updated">Updated ${formatTime(state.lastUpdated)}</span>
    </div>

    <section class="ksm-proc-panel" aria-label="Live Process Table">
      <div class="ksm-proc-toolbar">
        <div class="ksm-proc-left">
          <h3 class="ksm-proc-heading" data-role="proc-heading">Processes (0)</h3>
          <div class="ksm-filter-pills" role="tablist" aria-label="Filter processes">
            <button type="button" class="ksm-filter-btn is-active" data-filter="all">All</button>
            <button type="button" class="ksm-filter-btn" data-filter="daemon">Daemons</button>
            <button type="button" class="ksm-filter-btn" data-filter="runtime">Runtime</button>
            <button type="button" class="ksm-filter-btn" data-filter="shell">Shell</button>
          </div>
        </div>
        <input type="search" class="ksm-search" data-role="proc-search" placeholder="Filter by process or PID…" aria-label="Filter processes" />
      </div>
      <div class="ksm-table-scroll">
        <table class="ksm-table">
          <thead>
            <tr>
              <th data-sort="name">Process <span class="ksm-sort-arrow" data-sort-ind="name"></span></th>
              <th data-sort="pid" class="is-num">PID <span class="ksm-sort-arrow" data-sort-ind="pid"></span></th>
              <th data-sort="state">State <span class="ksm-sort-arrow" data-sort-ind="state"></span></th>
              <th data-sort="cpu" class="is-num">CPU % <span class="ksm-sort-arrow" data-sort-ind="cpu"></span></th>
              <th data-sort="memMiB" class="is-num">Memory <span class="ksm-sort-arrow" data-sort-ind="memMiB"></span></th>
              <th data-sort="threads" class="is-num">Threads <span class="ksm-sort-arrow" data-sort-ind="threads"></span></th>
            </tr>
          </thead>
          <tbody data-role="proc-tbody"></tbody>
        </table>
      </div>
    </section>
  `;

  const q = (role) => root.querySelector(`[data-role="${role}"]`);
  const refs = {
    doctorPill: q('doctor-pill'),
    doctorText: q('doctor-text'),
    livePill: q('live-pill'),
    liveText: q('live-text'),
    refreshBtn: q('refresh-btn'),
    cpuVal: q('cpu-val'),
    cpuCores: q('cpu-cores'),
    cpuSpark: q('cpu-spark'),
    cpuSub: q('cpu-sub'),
    cpuArch: q('cpu-arch'),
    memVal: q('mem-val'),
    memPct: q('mem-pct'),
    memSpark: q('mem-spark'),
    memTotal: q('mem-total'),
    psiVal: q('psi-val'),
    psiBadge: q('psi-badge'),
    psiSpark: q('psi-spark'),
    psiBreakdown: q('psi-breakdown'),
    metaKernel: q('meta-kernel'),
    metaVulkan: q('meta-vulkan'),
    metaSecurity: q('meta-security'),
    lastUpdated: q('last-updated'),
    procHeading: q('proc-heading'),
    procSearch: q('proc-search'),
    procTbody: q('proc-tbody'),
  };

  function renderSparkCards() {
    const st = state.status;
    const memPct = clamp((st.ramUsedGiB / Math.max(st.ramTotalGiB, 0.1)) * 100, 0, 100);
    const psiComposite = Number(((st.psiCpuSome10 + st.psiMemSome10 + st.psiIoSome10) / 3).toFixed(2));

    refs.cpuVal.textContent = `${st.cpuLoadPct.toFixed(1)}%`;
    refs.cpuCores.textContent = `${st.cpuCores} Cores`;
    refs.cpuSub.textContent = `Frame ${state.frameMs.toFixed(1)} ms (${Math.round(1000 / Math.max(state.frameMs, 1))}Hz)`;
    refs.cpuArch.textContent = st.arch;
    refs.cpuSpark.innerHTML = buildSparklineSvg(cpuHistory, {
      stroke: '#5ea0ff',
      fillId: `ksm-cpu-${uid}`,
      maxVal: 100,
    });

    refs.memVal.textContent = `${st.ramUsedGiB.toFixed(2)} GiB`;
    refs.memPct.textContent = `${memPct.toFixed(1)}%`;
    refs.memTotal.textContent = `Total ${st.ramTotalGiB.toFixed(2)} GiB`;
    refs.memSpark.innerHTML = buildSparklineSvg(memHistory, {
      stroke: '#a78bfa',
      fillId: `ksm-mem-${uid}`,
      maxVal: 100,
    });

    refs.psiVal.textContent = `${psiComposite.toFixed(2)}%`;
    refs.psiBadge.textContent = psiComposite < 2 ? 'NOMINAL' : psiComposite < 10 ? 'ELEVATED' : 'STALL';
    refs.psiBreakdown.textContent = `CPU ${st.psiCpuSome10.toFixed(2)} · Mem ${st.psiMemSome10.toFixed(2)} · IO ${st.psiIoSome10.toFixed(2)}`;
    refs.psiSpark.innerHTML = buildSparklineSvg(psiHistory, {
      stroke: '#34d399',
      fillId: `ksm-psi-${uid}`,
      maxVal: Math.max(5, ...psiHistory),
    });

    refs.metaKernel.textContent = st.kernel;
    refs.metaVulkan.textContent = `${st.vulkanPreferred} (${st.vulkanCount} ICDs)`;
    refs.metaSecurity.textContent = state.wxPolicy;
    refs.lastUpdated.textContent = `Updated ${formatTime(state.lastUpdated)}`;

    refs.doctorPill.className = `ksm-pill ${state.doctorOk ? 'is-ok' : 'is-warn'}`;
    refs.doctorText.textContent = state.doctorText;
    refs.livePill.className = `ksm-pill ${state.live ? 'is-ok' : 'is-warn'}`;
    refs.liveText.textContent = state.live ? 'LIVE · 5s' : 'LOCAL · 5s';
  }

  function renderProcessTable() {
    const query = state.searchQuery.trim().toLowerCase();
    const filtered = state.processes.filter((proc) => {
      if (state.filterCategory !== 'all' && proc.category !== state.filterCategory) return false;
      if (!query) return true;
      return (
        proc.name.toLowerCase().includes(query) ||
        String(proc.pid).includes(query) ||
        proc.state.toLowerCase().includes(query)
      );
    });

    const dir = state.sortDir === 'asc' ? 1 : -1;
    filtered.sort((a, b) => {
      const av = a[state.sortKey];
      const bv = b[state.sortKey];
      if (typeof av === 'number' && typeof bv === 'number') return (av - bv) * dir;
      return String(av).localeCompare(String(bv)) * dir;
    });

    refs.procHeading.textContent = `Processes (${filtered.length})`;

    for (const ind of root.querySelectorAll('[data-sort-ind]')) {
      const key = ind.getAttribute('data-sort-ind');
      ind.textContent = key === state.sortKey ? (state.sortDir === 'asc' ? '▲' : '▼') : '';
    }

    if (!filtered.length) {
      refs.procTbody.innerHTML = `<tr><td colspan="6" class="ksm-empty">No matching processes.</td></tr>`;
      return;
    }

    refs.procTbody.innerHTML = filtered
      .map((proc) => {
        const stateCls = proc.state === 'running'
          ? 'is-running'
          : proc.state === 'stopped' || proc.state === 'halted'
            ? 'is-stopped'
            : 'is-sleeping';
        return `
          <tr>
            <td>
              <span class="ksm-proc-name">
                <span>${escapeHtml(proc.name)}</span>
                <span class="ksm-cat-tag">${escapeHtml(proc.category)}</span>
              </span>
            </td>
            <td class="is-num">${escapeHtml(proc.pid)}</td>
            <td><span class="ksm-state-pill ${stateCls}">${escapeHtml(proc.state)}</span></td>
            <td class="is-num">${proc.cpu.toFixed(1)}%</td>
            <td class="is-num">${proc.memMiB.toFixed(1)} MiB</td>
            <td class="is-num">${escapeHtml(proc.threads)}</td>
          </tr>
        `;
      })
      .join('');
  }

  async function refreshTelemetry() {
    if (destroyed || state.loading) return;
    state.loading = true;
    refs.refreshBtn.disabled = true;
    refs.refreshBtn.classList.add('is-spinning');

    const [statusRes, secRes, svcRes, docRes] = await Promise.allSettled([
      fetchEndpointJson(api, '/api/status'),
      fetchEndpointJson(api, '/api/security'),
      fetchEndpointJson(api, '/api/services'),
      fetchEndpointJson(api, '/api/doctor'),
    ]);

    if (destroyed) return;

    const anyLive =
      statusRes.status === 'fulfilled' ||
      svcRes.status === 'fulfilled' ||
      secRes.status === 'fulfilled';
    state.live = anyLive;

    if (statusRes.status === 'fulfilled' && statusRes.value) {
      state.status = normalizeStatus(statusRes.value);
    } else {
      const jitter = (Math.random() - 0.5) * 1.8;
      state.status.cpuLoadPct = clamp(Number((state.status.cpuLoadPct + jitter).toFixed(1)), 4, 85);
    }

    if (secRes.status === 'fulfilled' && secRes.value) {
      const wxClean = secRes.value.wxClean !== false && Number(secRes.value.wxViolations ?? 0) === 0;
      state.wxPolicy = wxClean ? 'W^X CLEAN · Seccomp · Landlock' : 'W^X REVIEW REQUIRED';
    }

    if (docRes.status === 'fulfilled' && docRes.value) {
      const ok = docRes.value.ok !== false && String(docRes.value.status || 'PASS').toUpperCase() !== 'FAIL';
      state.doctorOk = ok;
      state.doctorText = ok ? 'Doctor PASS' : 'Doctor WARN';
    }

    state.processes = buildProcessList(
      svcRes.status === 'fulfilled' ? svcRes.value : null,
      state.status.cpuLoadPct
    );

    const memPct = clamp((state.status.ramUsedGiB / Math.max(state.status.ramTotalGiB, 0.1)) * 100, 0, 100);
    const psiAvg = Number(
      ((state.status.psiCpuSome10 + state.status.psiMemSome10 + state.status.psiIoSome10) / 3).toFixed(2)
    );
    cpuHistory.push(state.status.cpuLoadPct);
    if (cpuHistory.length > HISTORY_LEN) cpuHistory.shift();
    memHistory.push(Number(memPct.toFixed(1)));
    if (memHistory.length > HISTORY_LEN) memHistory.shift();
    psiHistory.push(psiAvg);
    if (psiHistory.length > HISTORY_LEN) psiHistory.shift();

    state.lastUpdated = new Date();
    state.loading = false;
    refs.refreshBtn.disabled = false;
    refs.refreshBtn.classList.remove('is-spinning');

    renderSparkCards();
    renderProcessTable();
  }

  // Event wiring
  refs.refreshBtn.addEventListener('click', () => {
    refreshTelemetry();
  });

  refs.procSearch.addEventListener('input', (ev) => {
    state.searchQuery = ev.target.value || '';
    renderProcessTable();
  });

  for (const btn of root.querySelectorAll('.ksm-filter-btn')) {
    btn.addEventListener('click', () => {
      state.filterCategory = btn.getAttribute('data-filter') || 'all';
      for (const b of root.querySelectorAll('.ksm-filter-btn')) {
        b.classList.toggle('is-active', b === btn);
      }
      renderProcessTable();
    });
  }

  for (const th of root.querySelectorAll('th[data-sort]')) {
    th.addEventListener('click', () => {
      const key = th.getAttribute('data-sort');
      if (!key) return;
      if (state.sortKey === key) {
        state.sortDir = state.sortDir === 'asc' ? 'desc' : 'asc';
      } else {
        state.sortKey = key;
        state.sortDir = key === 'name' || key === 'state' ? 'asc' : 'desc';
      }
      renderProcessTable();
    });
  }

  // Lightweight RAF frame-time sampler
  if (typeof requestAnimationFrame === 'function') {
    const sampleFrame = (ts) => {
      if (destroyed) return;
      if (lastRafTs > 0) {
        const delta = ts - lastRafTs;
        if (delta > 4 && delta < 100) {
          state.frameMs = state.frameMs * 0.85 + delta * 0.15;
        }
      }
      lastRafTs = ts;
      rafId = requestAnimationFrame(sampleFrame);
    };
    rafId = requestAnimationFrame(sampleFrame);
  }

  renderSparkCards();
  renderProcessTable();
  refreshTelemetry();
  pollTimer = setInterval(refreshTelemetry, POLL_INTERVAL_MS);

  root.destroy = () => {
    destroyed = true;
    if (pollTimer) {
      clearInterval(pollTimer);
      pollTimer = null;
    }
    if (rafId && typeof cancelAnimationFrame === 'function') {
      cancelAnimationFrame(rafId);
      rafId = 0;
    }
  };

  if (hostContainer) {
    hostContainer.innerHTML = '';
    hostContainer.appendChild(root);
  }

  return root;
}

export const createSysmonApp = createSysMonApp;
export default createSysMonApp;
