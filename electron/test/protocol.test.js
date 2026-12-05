import { test } from 'node:test';
import assert from 'node:assert/strict';

import { Shell, ShellError } from '../app/lib/shell.js';
import { Device, toBase64 } from '../app/lib/device.js';
import { encodeImage, TYPE_PULSES } from '../app/lib/image.js';

// A fake device: answers commands as the firmware does with echo off,
// wrapped in the prompt and the escape codes it really sends.
function fake(handler) {
  const sent = [];
  const logs = [];
  let shell;
  const write = (data) => {
    sent.push(data);
    const cmd = data.replace(/\r$/, '');
    queueMicrotask(() => {
      for (const reply of [].concat(handler(cmd) ?? [])) shell.feed(reply);
    });
  };
  shell = new Shell(write, { onLine: (l) => logs.push(l), timeoutMs: 200 });
  return { shell, sent, logs };
}

test('parses ok, error and the lines in between', async () => {
  const { shell, logs } = fake((cmd) =>
    cmd === 'seq info'
      ? ['\r\npartition: 32768 bytes\r\n', 'plays as: 12 ms\r\nok\r\nuart:~$ ']
      : '\r\nerror -2 nothing stored\r\nuart:~$ ',
  );
  const r = await shell.run('seq info');
  assert.equal(r.result, '');
  assert.deepEqual(r.lines, ['partition: 32768 bytes', 'plays as: 12 ms']);
  await assert.rejects(shell.run('seq read 9 0'), (e) => e instanceof ShellError && e.errno === -2);
  assert.ok(logs.includes('partition: 32768 bytes'));
});

test('log lines with the prompt and escape codes are not answers', async () => {
  const { shell, logs } = fake(() => [
    'uart:~$ \x1b[8D\x1b[J[00:00:01.000,000] <inf> main: ok then\r\n',
    'uart:~$ ok {"a":1}\r\n',
  ]);
  const r = await shell.run('dev get');
  assert.equal(r.result, '{"a":1}');
  assert.ok(logs.some((l) => l.includes('<inf> main')));
});

test('unknown commands and silence fail instead of hanging', async () => {
  const { shell } = fake((cmd) => (cmd === 'old' ? '\r\nold: command not found\r\n' : null));
  await assert.rejects(shell.run('old'), /command not found/);
  await assert.rejects(shell.run('silent'), /no answer/);
  // the queue keeps working after a failure
  await assert.rejects(shell.run('old'), /command not found/);
});

test('commands run one at a time, in order', async () => {
  const order = [];
  const { shell } = fake((cmd) => {
    order.push(cmd);
    return `\r\nok ${cmd}\r\n`;
  });
  const results = await Promise.all(['a', 'b', 'c'].map((c) => shell.run(c)));
  assert.deepEqual(results.map((r) => r.result), ['a', 'b', 'c']);
  assert.deepEqual(order, ['a', 'b', 'c']);
});

test('upload erases, writes even chunks and commits; read reassembles', async () => {
  const flash = new Uint8Array(32768).fill(0xff);
  const { shell, sent } = fake((cmd) => {
    const [, op, a, b] = cmd.split(' ');
    if (op === 'write') {
      const bytes = Buffer.from(b, 'base64');
      if (bytes.length % 2 || Number(a) % 2) return '\r\nerror -22 bad\r\n';
      flash.set(bytes, Number(a));
    }
    if (op === 'read') {
      const size = 32 + 8 * 70;
      const off = Number(b);
      return `\r\nok ${size} ${toBase64(flash.subarray(off, Math.min(size, off + 192)))}\r\n`;
    }
    return '\r\nok\r\n';
  });
  const dev = new Device(shell);
  const pulses = Array.from({ length: 70 }, (_, i) => [i + 1, 2 * i + 1]);
  const image = encodeImage({ name: 'odd', type: TYPE_PULSES, tickNs: 1000, pulses });
  const progress = [];
  await dev.upload(image, (done, total) => progress.push([done, total]));

  assert.equal(sent[0], 'seq erase\r');
  assert.equal(sent.at(-1), 'seq commit\r');
  assert.deepEqual(flash.subarray(0, image.length), image);
  assert.deepEqual(progress.at(-1), [image.length, image.length]);

  const { seq } = await dev.read(0);
  assert.deepEqual(seq.pulses, pulses);
});
