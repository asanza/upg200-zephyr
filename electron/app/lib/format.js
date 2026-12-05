// Numbers with units, for display and for typed input ("1.5 ms", "2k").

function trim(v, digits) {
  return Number(v.toPrecision(digits)).toString();
}

export function fmtDuration(ns, digits = 6) {
  const a = Math.abs(ns);
  if (a >= 1e9) return `${trim(ns / 1e9, digits)} s`;
  if (a >= 1e6) return `${trim(ns / 1e6, digits)} ms`;
  if (a >= 1e3) return `${trim(ns / 1e3, digits)} µs`;
  return `${trim(ns, digits)} ns`;
}

export function fmtFreq(hz, digits = 6) {
  const a = Math.abs(hz);
  if (a >= 1e6) return `${trim(hz / 1e6, digits)} MHz`;
  if (a >= 1e3) return `${trim(hz / 1e3, digits)} kHz`;
  return `${trim(hz, digits)} Hz`;
}

export function fmtBytes(n) {
  return n >= 1024 ? `${trim(n / 1024, 3)} KiB` : `${n} B`;
}

const NUM = String.raw`([+-]?(?:\d+\.?\d*|\.\d+)(?:e[+-]?\d+)?)`;

const TIME_UNITS = { s: 1e9, ms: 1e6, us: 1e3, 'µs': 1e3, 'μs': 1e3, ns: 1 };

// "1.5 ms" -> 1500000 (ns); a bare number is in defaultUnit. NaN if invalid.
export function parseDuration(text, defaultUnit = 'ms') {
  const m = new RegExp(`^\\s*${NUM}\\s*(s|ms|us|µs|μs|ns)?\\s*$`, 'i').exec(text);
  if (!m) return NaN;
  const unit = (m[2] ?? defaultUnit).toLowerCase();
  return Number(m[1]) * TIME_UNITS[unit === 'μs' ? 'µs' : unit];
}

const FREQ_UNITS = { '': 1, k: 1e3, m: 1e6 };

// "2.5 kHz", "2.5k", "100" -> Hz. NaN if invalid.
export function parseFreq(text) {
  const m = new RegExp(`^\\s*${NUM}\\s*(k|m)?\\s*(hz)?\\s*$`, 'i').exec(text);
  if (!m) return NaN;
  return Number(m[1]) * FREQ_UNITS[(m[2] ?? '').toLowerCase()];
}

// "3.3", "3.3 V", "3300 mV" -> mV
export function parseVolts(text) {
  const m = new RegExp(`^\\s*${NUM}\\s*(v|mv)?\\s*$`, 'i').exec(text);
  if (!m) return NaN;
  return (m[2] ?? 'v').toLowerCase() === 'mv' ? Number(m[1]) : Number(m[1]) * 1000;
}

// 1, 2, 5 x 10^k step giving about `count` divisions over span
export function niceStep(span, count) {
  const raw = span / Math.max(count, 1);
  const p = 10 ** Math.floor(Math.log10(raw));
  const f = raw / p;
  return (f < 1.5 ? 1 : f < 3.5 ? 2 : f < 7.5 ? 5 : 10) * p;
}
