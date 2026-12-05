// The pulsegen device over a Shell: settings, output, sequences.

import { decodeImage, HEADER_SIZE } from './image.js';

export const MODES = ['pulse', 'pwm', 'seq'];
const WRITE_CHUNK = 256; // seq write, bytes per command (WRITE_MAX)

export function toBase64(bytes) {
  let s = '';
  for (const b of bytes) s += String.fromCharCode(b);
  return btoa(s);
}

export function fromBase64(text) {
  const s = atob(text);
  const out = new Uint8Array(s.length);
  for (let i = 0; i < s.length; i++) out[i] = s.charCodeAt(i);
  return out;
}

export class Device {
  constructor(shell) {
    this.shell = shell;
  }

  async json(command, opts) {
    return JSON.parse((await this.shell.run(command, opts)).result);
  }

  // Echo off makes answers one line each and halves upload traffic.
  setEcho(on) {
    return this.json(`dev echo ${on ? 1 : 0}`);
  }

  status() {
    return this.json('dev get');
  }

  // keys: mode arm inv on off count freq duty level seq repeat
  set(key, value) {
    return this.json(`dev set ${key} ${Math.round(value)}`);
  }

  start() {
    return this.json('dev start');
  }

  stop() {
    return this.json('dev stop');
  }

  list() {
    return this.json('seq list');
  }

  // A catalog entry (built-in or stored) as a decoded sequence.
  async read(index, onProgress = () => {}) {
    let image = null;
    let offset = 0;
    for (;;) {
      const { result } = await this.shell.run(`seq read ${index} ${offset}`);
      const [total, b64 = ''] = result.split(' ');
      const size = Number(total);
      if (!image) image = new Uint8Array(size);
      else if (image.length !== size) throw new Error('the sequence changed while reading it');
      const chunk = fromBase64(b64);
      if (chunk.length === 0 && offset < size) throw new Error('read made no progress');
      image.set(chunk, offset);
      offset += chunk.length;
      onProgress(offset, size);
      if (offset >= size) break;
    }
    return { image, seq: decodeImage(image) };
  }

  // Store an image; the device checks it on commit.
  async upload(image, onProgress = () => {}) {
    if (image.length < HEADER_SIZE) throw new Error('image too short');
    await this.shell.run('seq erase', { timeoutMs: 10000 });
    for (let off = 0; off < image.length; off += WRITE_CHUNK) {
      let chunk = image.subarray(off, off + WRITE_CHUNK);
      if (chunk.length % 2) {
        // flash is written in 16 bit units; 0xff is what erased flash reads
        const padded = new Uint8Array(chunk.length + 1).fill(0xff);
        padded.set(chunk);
        chunk = padded;
      }
      await this.shell.run(`seq write ${off} ${toBase64(chunk)}`);
      onProgress(Math.min(off + WRITE_CHUNK, image.length), image.length);
    }
    await this.shell.run('seq commit', { timeoutMs: 5000 });
  }

  erase() {
    return this.shell.run('seq erase', { timeoutMs: 10000 });
  }
}
