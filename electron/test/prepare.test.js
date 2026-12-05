import { test } from 'node:test';
import assert from 'node:assert/strict';

import { prepare, dividerMhz, sizeProblem } from '../app/lib/prepare.js';
import { TYPE_PULSES, TYPE_TABLE } from '../app/lib/image.js';

const pulses = (tickNs, list) => ({ name: 't', type: TYPE_PULSES, tickNs, pulses: list });
const table = (bits, sampleHz, samples) => ({ name: 't', type: TYPE_TABLE, bits, sampleHz, samples });

// the same answers as tests/seq on the device code and `seq info`
test('plays as the device says', () => {
  const burst = prepare(pulses(10000, [[10, 10], [20, 10], [50, 100], [0, 1000]]));
  assert.ok(burst.ok);
  assert.equal(burst.passNs, 12_000_000);

  const tri = prepare(table(8, 25600, new Array(256).fill(0)));
  assert.ok(tri.ok);
  assert.equal(Math.round(tri.outHz * 1000), 99982); // "plays as: 99.982 Hz"

  const big = prepare(table(12, 16360, new Array(16360).fill(0)));
  assert.equal(Math.round(big.outHz * 1000), 999);
});

test('pulse limits', () => {
  assert.match(prepare(pulses(100, [[1, 1]])).reason, /multiple of 125 ns/);
  assert.match(prepare(pulses(1_000_000, [[1, 1]])).reason, /910/);
  assert.match(prepare(pulses(1000, [[0, 0]])).reason, /no length/);
  // a single short pulse looped needs no ISR; listed or counted it does
  assert.ok(prepare(pulses(1000, [[5, 5]])).ok);
  assert.ok(prepare(pulses(1000, [[5, 5], [5, 5]])).tooFast);
  assert.ok(prepare(pulses(1000, [[5, 5]]), 3).tooFast);
  assert.ok(prepare(pulses(1000, [[10, 10], [10, 10]])).ok);
  // a long pulse is split: a short low phase after it is a short period
  assert.ok(prepare(pulses(1000, [[100000, 5], [10, 10]])).tooFast);
});

test('table limits', () => {
  assert.match(prepare(table(5, 100, [1])).reason, /bits/);
  assert.match(prepare(table(8, 100, [256])).reason, /0 \.\. 255/);
  assert.match(prepare(table(10, 100, [1025])).reason, /0 \.\. 1024/);
  assert.ok(prepare(table(10, 70312, [1])).ok); // carrier 70312.5 Hz
  assert.ok(prepare(table(10, 70313, [1])).tooFast);
  assert.equal(sizeProblem(table(16, 100, new Array(16368).fill(0))), null);
  assert.match(sizeProblem(table(16, 100, new Array(16369).fill(0))), /32768/);
});

test('sample divider as pulse_calc_divider', () => {
  assert.equal(dividerMhz(72e6, 12800), 12_800_000);
  assert.equal(dividerMhz(72e6, 1), 1000);
  assert.equal(dividerMhz(72e6, 36e6 + 1), null);
});
