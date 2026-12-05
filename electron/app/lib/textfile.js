// Number list files, as scripts/seqtool.py reads them: numbers separated by
// spaces, commas, semicolons or line breaks; '#' starts a comment.
//   pulses: high and low pairs, in ticks of the time base
//   table:  one duty value per sample, 0 .. 2^bits

import { TYPE_PULSES } from './image.js';

const NUMBER = /^[+-]?(0x[0-9a-f]+|0b[01]+|0o[0-7]+|\d+)$/i;

export class TextError extends Error {}

function toInt(tok) {
  const neg = tok.startsWith('-');
  const body = tok.replace(/^[+-]/, '');
  const v = Number(body); // Number() reads 0x, 0b and 0o prefixes
  return neg ? -v : v;
}

export function parseNumbers(text) {
  const out = [];
  text.split(/\r?\n/).forEach((line, i) => {
    const code = line.split('#', 1)[0];
    for (const tok of code.split(/[\s,;]+/)) {
      if (!tok) continue;
      if (!NUMBER.test(tok)) throw new TextError(`line ${i + 1}: "${tok}" is not a whole number`);
      out.push(toInt(tok));
    }
  });
  return out;
}

export function toPairs(numbers) {
  if (numbers.length === 0 || numbers.length % 2) {
    throw new TextError('a pulse list needs pairs of high and low ticks');
  }
  const pairs = [];
  for (let i = 0; i < numbers.length; i += 2) pairs.push([numbers[i], numbers[i + 1]]);
  return pairs;
}

export function seqToText(seq) {
  if (seq.type === TYPE_PULSES) {
    const head = `# ${seq.name}: pulse list, high low in ticks of ${seq.tickNs} ns\n`;
    return head + seq.pulses.map(([h, l]) => `${h} ${l}`).join('\n') + '\n';
  }
  const head = `# ${seq.name}: table, ${seq.bits} bit duty (${2 ** seq.bits} = 100 %), ${seq.sampleHz} Hz\n`;
  return head + seq.samples.join('\n') + '\n';
}
