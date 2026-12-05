// Whether and how the device plays a sequence: the same checks as
// seq_prepare() in src/seq.c, plus what an image must satisfy to upload.
// Keep in step with the firmware constants below.

import { TYPE_PULSES, TYPE_TABLE, HEADER_SIZE, PARTITION_SIZE, dataSize } from './image.js';

export const TIMER_HZ = 72_000_000; // TIM3, and TIM6 for table samples
export const MIN_PERIOD_NS = 20_000; // SEQ_MIN_PERIOD_NS
export const MAX_PHASE_NS = 100e9; // SEQ_MAX_PHASE_NS
const MAX_PERIOD = 65535; // PULSE_MAX_PERIOD
const MAX_PRESCALER = 65536;
const MIN_SPLIT = 1024; // PULSE_MIN_SPLIT
export const TABLE_MIN_BITS = 6;
export const TABLE_MAX_BITS = 16;
export const TABLE_MAX_SAMPLES = 65535;

// as pulse_pair_min_period(): the shortest timer period the pair needs
function pairMinPeriod(high, low) {
  const total = high + low;
  if (total <= MAX_PERIOD) return total;
  return low > 0 && low < MIN_SPLIT ? low : MIN_SPLIT;
}

// as pulse_calc_divider(): the sample rate the timer produces, in mHz
export function dividerMhz(timerHz, freqHz) {
  if (freqHz <= 0 || freqHz > timerHz / 2) return null;
  const cycles = Math.floor((timerHz + Math.floor(freqHz / 2)) / freqHz);
  const pscMin = Math.ceil(cycles / MAX_PERIOD);
  let psc = pscMin;
  for (let p = pscMin; p <= 2 * pscMin && p <= MAX_PRESCALER; p++) {
    if (cycles % p === 0) {
      psc = p;
      break;
    }
  }
  const ticks = Math.min(Math.floor((cycles + Math.floor(psc / 2)) / psc), MAX_PERIOD);
  const div = psc * ticks;
  return Math.floor((timerHz * 1000 + Math.floor(div / 2)) / div);
}

function fail(reason, tooFast = false) {
  return { ok: false, reason, tooFast };
}

// repeat: passes per start, 0 = loop (a single pulse looped needs no ISR)
export function prepare(seq, repeat = 0) {
  if (seq.type === TYPE_PULSES) return preparePulses(seq, repeat);
  if (seq.type === TYPE_TABLE) return prepareTable(seq);
  return fail('unknown type');
}

function preparePulses(seq, repeat) {
  const { tickNs, pulses } = seq;
  if (!pulses.length) return fail('no pulses');
  if (!Number.isInteger(tickNs) || tickNs <= 0 || tickNs > 0xffffffff) {
    return fail('the time base must be a whole number of ns');
  }
  // a whole number of 72 MHz clocks (1 clock = 125/9 ns), at most the prescaler
  if (tickNs % 125 !== 0) return fail('the time base must be a multiple of 125 ns');
  if ((tickNs * 72) / 1000 > MAX_PRESCALER) return fail('the time base is longer than 910 µs');

  let passTicks = 0;
  let minTicks = Infinity;
  for (const [i, [high, low]] of pulses.entries()) {
    if (![high, low].every((v) => Number.isInteger(v) && v >= 0 && v <= 0xffffffff)) {
      return fail(`pulse ${i + 1}: ticks must be 0 .. 4294967295`);
    }
    if (high + low === 0) return fail(`pulse ${i + 1} has no length`);
    if (high * tickNs > MAX_PHASE_NS || low * tickNs > MAX_PHASE_NS) {
      return fail(`pulse ${i + 1}: a phase is longer than 100 s`);
    }
    minTicks = Math.min(minTicks, pairMinPeriod(high, low));
    passTicks += high + low;
  }

  const single = pulses.length === 1 && pulses[0][0] + pulses[0][1] <= MAX_PERIOD;
  const streams = repeat !== 0 || !single;
  if (streams && minTicks * tickNs < MIN_PERIOD_NS) {
    return fail(`a timer period is shorter than ${MIN_PERIOD_NS / 1000} µs`, true);
  }
  return { ok: true, passNs: passTicks * tickNs };
}

function prepareTable(seq) {
  const { bits, sampleHz, samples } = seq;
  if (!samples.length || samples.length > TABLE_MAX_SAMPLES) {
    return fail(`a table needs 1 to ${TABLE_MAX_SAMPLES} samples`);
  }
  if (!Number.isInteger(bits) || bits < TABLE_MIN_BITS || bits > TABLE_MAX_BITS) {
    return fail(`carrier bits must be ${TABLE_MIN_BITS} to ${TABLE_MAX_BITS}`);
  }
  const top = 2 ** bits;
  const max = bits <= 8 ? 255 : Math.min(top, 0xffff);
  const bad = samples.findIndex((v) => !Number.isInteger(v) || v < 0 || v > max);
  if (bad >= 0) return fail(`sample ${bad + 1}: duty must be 0 .. ${max}`);

  const carrierHz = TIMER_HZ / top;
  if (!Number.isInteger(sampleHz) || sampleHz <= 0) return fail('the sample rate must be a whole number of Hz');
  if (sampleHz > Math.floor(TIMER_HZ / top)) {
    return fail(`the sample rate is above the ${fmtHz(carrierHz)} carrier`, true);
  }
  const sampleMhz = dividerMhz(TIMER_HZ, sampleHz);
  if (sampleMhz === null) return fail('the sample rate is out of range', true);

  return {
    ok: true,
    carrierHz,
    sampleHz: sampleMhz / 1000,
    // integer mHz and ns like the device, so both show the same numbers
    outHz: Math.floor(sampleMhz / samples.length) / 1000,
    passNs: Math.floor((samples.length * 1e12) / sampleMhz),
  };
}

function fmtHz(hz) {
  return hz >= 1e6 ? `${hz / 1e6} MHz` : hz >= 1e3 ? `${hz / 1e3} kHz` : `${hz} Hz`;
}

export function imageSize(seq) {
  const n = seq.type === TYPE_PULSES ? seq.pulses.length : seq.samples.length;
  return HEADER_SIZE + dataSize(seq.type, seq.bits ?? 0, n);
}

// Whether the image fits the partition; null if it does.
export function sizeProblem(seq) {
  const size = imageSize(seq);
  return size > PARTITION_SIZE ? `${size} bytes, the device stores up to ${PARTITION_SIZE}` : null;
}
