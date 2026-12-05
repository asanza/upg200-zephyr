import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

import {
  crc32, encodeImage, decodeImage, ImageError, TYPE_PULSES, TYPE_TABLE,
} from '../app/lib/image.js';
import { parseNumbers, toPairs, seqToText, TextError } from '../app/lib/textfile.js';

const fixture = (name) => new Uint8Array(readFileSync(new URL(`fixtures/${name}`, import.meta.url)));
const text = (name) => readFileSync(new URL(`fixtures/${name}`, import.meta.url), 'utf8');

test('crc32 matches zlib', () => {
  assert.equal(crc32(new TextEncoder().encode('123456789')), 0xcbf43926);
  assert.equal(crc32(new Uint8Array(0)), 0);
});

test('table image is byte for byte what seqtool.py builds', () => {
  const samples = parseNumbers(text('triangle.txt'));
  const img = encodeImage({ name: 'triangle', type: TYPE_TABLE, bits: 8, sampleHz: 25600, samples });
  assert.deepEqual(img, fixture('triangle.bin'));
});

test('pulse image is byte for byte what seqtool.py builds', () => {
  const pulses = toPairs(parseNumbers(text('burst.txt')));
  const img = encodeImage({ name: 'burst', type: TYPE_PULSES, tickNs: 10000, pulses });
  assert.deepEqual(img, fixture('burst.bin'));
});

test('decodes an image the device served (seq read)', () => {
  const seq = decodeImage(fixture('sine50-device.bin'));
  assert.equal(seq.name, 'sine 50 Hz');
  assert.equal(seq.type, TYPE_TABLE);
  assert.equal(seq.bits, 10);
  assert.equal(seq.sampleHz, 12800);
  assert.equal(seq.samples.length, 256);
  assert.ok(seq.samples.every((v) => v <= 1024));
  // and encodes back to the same bytes
  assert.deepEqual(encodeImage(seq), fixture('sine50-device.bin'));
});

test('16 bit tables round trip', () => {
  const seq = { name: 'big', type: TYPE_TABLE, bits: 16, sampleHz: 1000, samples: [0, 1, 65535, 32768] };
  assert.deepEqual(decodeImage(encodeImage(seq)), seq);
});

test('rejects damaged images', () => {
  const img = fixture('burst.bin');
  const flip = Uint8Array.from(img);
  flip[40] ^= 1;
  assert.throws(() => decodeImage(flip), /CRC/);
  assert.throws(() => decodeImage(img.subarray(0, 40)), /cut short/);
  assert.throws(() => decodeImage(new Uint8Array(32).fill(0xff)), /not a sequence/);
  assert.throws(() => encodeImage({ name: 'this name is too long', type: TYPE_PULSES, tickNs: 1, pulses: [[1, 1]] }), ImageError);
});

test('number lists', () => {
  assert.deepEqual(parseNumbers('# c\n1, 2;3\t0x10 # x\n\n0b11 -4'), [1, 2, 3, 16, 3, -4]);
  assert.throws(() => parseNumbers('1\n2.5'), /line 2/);
  assert.throws(() => toPairs([1, 2, 3]), TextError);
  const seq = { name: 'p', type: TYPE_PULSES, tickNs: 1000, pulses: [[1, 2], [3, 4]] };
  assert.deepEqual(toPairs(parseNumbers(seqToText(seq))), seq.pulses);
});
