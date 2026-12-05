// Waveform view of one pass of a sequence, on a canvas.
//   pulses: the output level over time
//   tables: duty over time; zoomed in far enough, the PWM carrier itself
// Wheel zooms around the pointer, drag pans, double click shows it all.

import { TYPE_PULSES } from './image.js';
import { TIMER_HZ } from './prepare.js';
import { fmtDuration, niceStep } from './format.js';

const PAD = { left: 52, right: 14, top: 14, bottom: 26 };
const CARRIER_MAX = 400; // carrier periods in view before drawing the PWM

export class WavePlot {
  constructor(canvas, tooltip) {
    this.canvas = canvas;
    this.tooltip = tooltip;
    this.model = null;
    this.message = '';
    this.view = [0, 1];
    this.hover = null;

    new ResizeObserver(() => this.draw()).observe(canvas);
    canvas.addEventListener('wheel', (e) => this.onWheel(e), { passive: false });
    canvas.addEventListener('pointerdown', (e) => this.onDown(e));
    canvas.addEventListener('pointermove', (e) => this.onMove(e));
    canvas.addEventListener('pointerup', (e) => this.onUp(e));
    canvas.addEventListener('pointerleave', () => this.setHover(null));
    canvas.addEventListener('dblclick', () => this.reset());
  }

  clear(message = '') {
    this.model = null;
    this.message = message;
    this.setHover(null);
    this.draw();
  }

  // keepView: stay at the same place (the same sequence, new parameters)
  show(seq, { inverted = false, keepView = false } = {}) {
    const m = { seq, inverted, pulses: seq.type === TYPE_PULSES };
    if (m.pulses) {
      const n = seq.pulses.length;
      m.starts = new Float64Array(n + 1);
      for (let i = 0; i < n; i++) {
        m.starts[i + 1] = m.starts[i] + (seq.pulses[i][0] + seq.pulses[i][1]) * seq.tickNs;
      }
      m.total = m.starts[n];
    } else {
      m.top = 2 ** seq.bits;
      m.ts = 1e9 / seq.sampleHz; // sample period
      m.tc = (m.top / TIMER_HZ) * 1e9; // carrier period
      m.total = seq.samples.length * m.ts;
    }
    const same = keepView && this.model && this.model.total === m.total;
    this.model = m;
    this.message = '';
    if (!same) this.reset(false);
    this.draw();
  }

  reset(redraw = true) {
    const t = this.model?.total || 1;
    this.view = [-t * 0.02, t * 1.02];
    if (redraw) this.draw();
  }

  // --- geometry

  get plotWidth() {
    return this.canvas.clientWidth - PAD.left - PAD.right;
  }

  xOf(t) {
    const [a, b] = this.view;
    return PAD.left + ((t - a) / (b - a)) * this.plotWidth;
  }

  tOf(x) {
    const [a, b] = this.view;
    return a + ((x - PAD.left) / this.plotWidth) * (b - a);
  }

  // --- interaction

  onWheel(e) {
    if (!this.model) return;
    e.preventDefault();
    const t = this.tOf(e.offsetX);
    const k = Math.exp(e.deltaY * 0.0015);
    const [a, b] = this.view;
    const minSpan = this.model.pulses ? 50 : this.model.tc * 2;
    const maxSpan = this.model.total * 1.5;
    const span = Math.min(Math.max((b - a) * k, minSpan), maxSpan);
    const f = (t - a) / (b - a);
    this.view = [t - f * span, t - f * span + span];
    this.draw();
    this.onMove(e);
  }

  onDown(e) {
    if (!this.model) return;
    this.drag = { x: e.offsetX, view: [...this.view] };
    this.canvas.setPointerCapture(e.pointerId);
    this.canvas.classList.add('dragging');
  }

  onUp(e) {
    this.drag = null;
    this.canvas.releasePointerCapture?.(e.pointerId);
    this.canvas.classList.remove('dragging');
  }

  onMove(e) {
    if (!this.model) return;
    if (this.drag) {
      const [a, b] = this.drag.view;
      const dt = ((e.offsetX - this.drag.x) / this.plotWidth) * (b - a);
      this.view = [a - dt, b - dt];
      this.draw();
    }
    this.setHover(e.offsetX >= PAD.left ? { x: e.offsetX, y: e.offsetY, t: this.tOf(e.offsetX) } : null);
  }

  setHover(h) {
    this.hover = h;
    const tip = this.tooltip;
    const info = h && this.describe(h.t);
    if (!info) {
      tip.hidden = true;
      if (this.model) this.draw();
      return;
    }
    tip.textContent = info;
    tip.hidden = false;
    const w = this.canvas.clientWidth;
    tip.style.left = `${Math.min(h.x + 14, w - tip.offsetWidth - 4)}px`;
    tip.style.top = `${Math.max(h.y - tip.offsetHeight - 10, 4)}px`;
    this.draw();
  }

  describe(t) {
    const m = this.model;
    if (!m || t < 0 || t >= m.total) return null;
    if (m.pulses) {
      const i = this.pulseAt(t);
      const [h, l] = m.seq.pulses[i];
      const tick = m.seq.tickNs;
      return `${fmtDuration(t, 5)}\npulse ${i + 1} of ${m.seq.pulses.length}\nhigh ${fmtDuration(h * tick)}  (${h})\nlow ${fmtDuration(l * tick)}  (${l})`;
    }
    const i = Math.min(Math.floor(t / m.ts), m.seq.samples.length - 1);
    const v = m.seq.samples[i];
    return `${fmtDuration(t, 5)}\nsample ${i + 1} of ${m.seq.samples.length}\nduty ${((v / m.top) * 100).toFixed(2)} %  (${v}/${m.top})`;
  }

  pulseAt(t) {
    const s = this.model.starts;
    let lo = 0;
    let hi = s.length - 2;
    while (lo < hi) {
      const mid = (lo + hi + 1) >> 1;
      if (s[mid] <= t) lo = mid;
      else hi = mid - 1;
    }
    return lo;
  }

  // --- drawing

  colors() {
    const cs = getComputedStyle(this.canvas);
    const v = (n) => cs.getPropertyValue(n).trim();
    return {
      grid: v('--plot-grid'), axis: v('--plot-axis'), text: v('--plot-text'),
      wave: v('--plot-wave'), fill: v('--plot-fill'), carrier: v('--plot-carrier'),
      hover: v('--plot-hover'), edge: v('--plot-edge'),
    };
  }

  draw() {
    const c = this.canvas;
    const dpr = window.devicePixelRatio || 1;
    const w = c.clientWidth;
    const h = c.clientHeight;
    if (!w || !h) return;
    if (c.width !== Math.round(w * dpr) || c.height !== Math.round(h * dpr)) {
      c.width = Math.round(w * dpr);
      c.height = Math.round(h * dpr);
    }
    const g = c.getContext('2d');
    g.setTransform(dpr, 0, 0, dpr, 0, 0);
    g.clearRect(0, 0, w, h);
    const col = this.colors();
    g.font = '11px system-ui, sans-serif';

    if (!this.model) {
      g.fillStyle = col.text;
      g.textAlign = 'center';
      g.fillText(this.message, w / 2, h / 2);
      return;
    }

    const m = this.model;
    const y0 = h - PAD.bottom; // value 0
    const y1 = PAD.top; // value 1
    const yOf = (v) => y0 - v * (y0 - y1);

    this.drawTimeAxis(g, col, w, h);
    this.drawValueAxis(g, col, yOf, m.pulses);

    // one pass: shade outside it
    g.fillStyle = col.edge;
    const xs = this.xOf(0);
    const xe = this.xOf(m.total);
    if (xs > PAD.left) g.fillRect(PAD.left, y1, xs - PAD.left, y0 - y1);
    if (xe < w - PAD.right) g.fillRect(xe, y1, w - PAD.right - xe, y0 - y1);

    g.save();
    g.beginPath();
    g.rect(PAD.left, y1 - 2, this.plotWidth, y0 - y1 + 4);
    g.clip();
    if (m.pulses) this.drawPulses(g, col, yOf);
    else this.drawTable(g, col, yOf);
    if (this.hover) {
      g.strokeStyle = col.hover;
      g.setLineDash([3, 3]);
      g.beginPath();
      g.moveTo(this.hover.x + 0.5, y1);
      g.lineTo(this.hover.x + 0.5, y0);
      g.stroke();
      g.setLineDash([]);
    }
    g.restore();
  }

  drawTimeAxis(g, col, w, h) {
    const [a, b] = this.view;
    const step = niceStep(b - a, Math.max(2, this.plotWidth / 90));
    g.textAlign = 'center';
    g.textBaseline = 'top';
    for (let t = Math.ceil(a / step) * step; t <= b; t += step) {
      const x = Math.round(this.xOf(t)) + 0.5;
      g.strokeStyle = col.grid;
      g.beginPath();
      g.moveTo(x, PAD.top);
      g.lineTo(x, h - PAD.bottom);
      g.stroke();
      g.fillStyle = col.text;
      g.fillText(fmtDuration(Math.abs(t) < step / 1e6 ? 0 : t, 4), x, h - PAD.bottom + 6);
    }
    g.strokeStyle = col.axis;
    g.beginPath();
    g.moveTo(PAD.left, h - PAD.bottom + 0.5);
    g.lineTo(w - PAD.right, h - PAD.bottom + 0.5);
    g.stroke();
  }

  drawValueAxis(g, col, yOf, pulses) {
    const m = this.model;
    const ticks = pulses ? [[0, 'low'], [1, 'high']] : [0, 0.25, 0.5, 0.75, 1].map((v) => [v, `${v * 100} %`]);
    g.textAlign = 'right';
    g.textBaseline = 'middle';
    for (const [v, label] of ticks) {
      const y = Math.round(yOf(v)) + 0.5;
      g.strokeStyle = col.grid;
      g.beginPath();
      g.moveTo(PAD.left, y);
      g.lineTo(this.canvas.clientWidth - PAD.right, y);
      g.stroke();
      g.fillStyle = col.text;
      g.fillText(label, PAD.left - 8, y);
    }
    if (m.inverted) {
      g.textAlign = 'left';
      g.textBaseline = 'top';
      g.fillText('inverted output', PAD.left + 6, PAD.top + 2);
    }
  }

  drawPulses(g, col, yOf) {
    const m = this.model;
    const [a, b] = this.view;
    const tick = m.seq.tickNs;
    const hi = yOf(m.inverted ? 0 : 1);
    const lo = yOf(m.inverted ? 1 : 0);
    const n = m.seq.pulses.length;
    let i = Math.max(0, this.pulseAt(Math.max(a, 0)));

    // hovered pulse
    if (this.hover && this.hover.t >= 0 && this.hover.t < m.total) {
      const k = this.pulseAt(this.hover.t);
      g.fillStyle = col.fill;
      g.fillRect(this.xOf(m.starts[k]), yOf(1), this.xOf(m.starts[k + 1]) - this.xOf(m.starts[k]), yOf(0) - yOf(1));
    }

    g.strokeStyle = col.wave;
    g.lineWidth = 1.5;
    g.beginPath();
    g.moveTo(this.xOf(m.starts[i]), lo);
    for (; i < n && m.starts[i] <= b; i++) {
      const [h] = m.seq.pulses[i];
      const xs = this.xOf(m.starts[i]);
      const xm = this.xOf(m.starts[i] + h * tick);
      const xe = this.xOf(m.starts[i + 1]);
      g.lineTo(xs, lo);
      if (h > 0) {
        g.lineTo(xs, hi);
        g.lineTo(xm, hi);
        g.lineTo(xm, lo);
      }
      g.lineTo(xe, lo);
    }
    g.stroke();
    g.lineWidth = 1;
  }

  drawTable(g, col, yOf) {
    const m = this.model;
    const [a, b] = this.view;
    const s = m.seq.samples;
    const n = s.length;
    const duty = (i) => {
      const d = s[i] / m.top;
      return m.inverted ? 1 - d : d;
    };

    // the PWM carrier, when few enough periods are in view
    if ((b - a) / m.tc <= CARRIER_MAX) {
      g.fillStyle = col.carrier;
      const k0 = Math.max(0, Math.floor(a / m.tc));
      for (let k = k0, t = k0 * m.tc; t < Math.min(b, m.total); k++, t = k * m.tc) {
        const i = Math.min(Math.floor(t / m.ts), n - 1);
        const d = s[i] / m.top;
        const x0 = this.xOf(t);
        const x1 = this.xOf(t + d * m.tc);
        const x2 = this.xOf(t + m.tc);
        // the timer output is high for the first d of the period
        if (m.inverted) g.fillRect(x1, yOf(1), x2 - x1, yOf(0) - yOf(1));
        else g.fillRect(x0, yOf(1), x1 - x0, yOf(0) - yOf(1));
      }
    }

    // duty, one step per sample; min/max per pixel when samples are denser
    g.strokeStyle = col.wave;
    g.lineWidth = 1.5;
    g.beginPath();
    const i0 = Math.max(0, Math.floor(a / m.ts));
    const i1 = Math.min(n, Math.ceil(b / m.ts) + 1);
    const perPx = (i1 - i0) / this.plotWidth;
    if (perPx <= 1) {
      for (let i = i0; i < i1; i++) {
        const y = yOf(duty(i));
        if (i === i0) g.moveTo(this.xOf(i * m.ts), y);
        else g.lineTo(this.xOf(i * m.ts), y);
        g.lineTo(this.xOf((i + 1) * m.ts), y);
      }
    } else {
      let i = i0;
      for (let x = Math.floor(this.xOf(i0 * m.ts)); i < i1; x++) {
        const end = Math.min(i1, Math.ceil(this.tOf(x + 1) / m.ts));
        let lo = Infinity;
        let hi = -Infinity;
        for (; i < Math.max(end, i + 1); i++) {
          const d = duty(i);
          lo = Math.min(lo, d);
          hi = Math.max(hi, d);
        }
        g.moveTo(x + 0.5, yOf(lo) + 0.75);
        g.lineTo(x + 0.5, yOf(hi) - 0.75);
      }
    }
    g.stroke();
    g.lineWidth = 1;

    if (this.hover && this.hover.t >= 0 && this.hover.t < m.total) {
      const i = Math.min(Math.floor(this.hover.t / m.ts), n - 1);
      g.fillStyle = col.hover;
      g.beginPath();
      g.arc(this.xOf((i + 0.5) * m.ts), yOf(duty(i)), 3.5, 0, Math.PI * 2);
      g.fill();
    }
  }
}
