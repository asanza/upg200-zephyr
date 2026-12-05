// Sequence image, as in src/seq_image.h: a 32 byte header and the data,
// little endian.
//
//   0  magic "PSEQ"   4 version   5 type   6 bits   7 reserved
//   8  n             12 time base ns (pulses) or sample rate Hz (table)
//  16  name[12]      28 CRC-32 over bytes 0..27 and the data
//  32  data: pulses n x (u32 high, u32 low); table n x u8 (bits <= 8) or u16

export const MAGIC = 0x51455350;
export const VERSION = 1;
export const TYPE_PULSES = 1;
export const TYPE_TABLE = 2;
export const HEADER_SIZE = 32;
export const NAME_MAX = 12;
export const PARTITION_SIZE = 32768;

const CRC_TABLE = (() => {
  const t = new Uint32Array(256);
  for (let i = 0; i < 256; i++) {
    let c = i;
    for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
    t[i] = c >>> 0;
  }
  return t;
})();

// CRC-32 IEEE, as zlib.crc32 and Zephyr's crc32_ieee
export function crc32(bytes, crc = 0) {
  let c = ~crc >>> 0;
  for (let i = 0; i < bytes.length; i++) c = CRC_TABLE[(c ^ bytes[i]) & 0xff] ^ (c >>> 8);
  return ~c >>> 0;
}

export class ImageError extends Error {}

function checkName(name) {
  if (name.length === 0 || name.length > NAME_MAX || !/^[\x20-\x7e]+$/.test(name)) {
    throw new ImageError(`name must be 1 to ${NAME_MAX} printable ASCII characters`);
  }
}

// seq: {name, type, tickNs, pulses: [[high, low], ...]}
//   or {name, type, bits, sampleHz, samples: [duty, ...]}
export function encodeImage(seq) {
  checkName(seq.name);
  let data;
  let bits = 0;
  let param;
  let n;

  if (seq.type === TYPE_PULSES) {
    n = seq.pulses.length;
    param = seq.tickNs;
    data = new Uint8Array(n * 8);
    const dv = new DataView(data.buffer);
    seq.pulses.forEach(([high, low], i) => {
      dv.setUint32(i * 8, high, true);
      dv.setUint32(i * 8 + 4, low, true);
    });
  } else if (seq.type === TYPE_TABLE) {
    n = seq.samples.length;
    bits = seq.bits;
    param = seq.sampleHz;
    if (bits <= 8) {
      data = Uint8Array.from(seq.samples);
    } else {
      data = new Uint8Array(n * 2);
      const dv = new DataView(data.buffer);
      seq.samples.forEach((v, i) => dv.setUint16(i * 2, v, true));
    }
  } else {
    throw new ImageError('unknown sequence type');
  }

  const img = new Uint8Array(HEADER_SIZE + data.length);
  const dv = new DataView(img.buffer);
  dv.setUint32(0, MAGIC, true);
  img[4] = VERSION;
  img[5] = seq.type;
  img[6] = bits;
  dv.setUint32(8, n, true);
  dv.setUint32(12, param, true);
  for (let i = 0; i < seq.name.length; i++) img[16 + i] = seq.name.charCodeAt(i);
  img.set(data, HEADER_SIZE);
  const crc = crc32(img.subarray(HEADER_SIZE), crc32(img.subarray(0, 28)));
  dv.setUint32(28, crc, true);
  return img;
}

export function dataSize(type, bits, n) {
  if (type === TYPE_PULSES) return n * 8;
  if (type === TYPE_TABLE) return n * (bits <= 8 ? 1 : 2);
  return 0;
}

// The reverse of encodeImage; throws ImageError as the device would refuse it.
export function decodeImage(bytes) {
  const img = bytes instanceof Uint8Array ? bytes : new Uint8Array(bytes);
  if (img.length < HEADER_SIZE) throw new ImageError('shorter than the header');
  const dv = new DataView(img.buffer, img.byteOffset, img.byteLength);
  if (dv.getUint32(0, true) !== MAGIC) throw new ImageError('not a sequence image');

  const type = img[5];
  const bits = img[6];
  const n = dv.getUint32(8, true);
  const param = dv.getUint32(12, true);
  if (img[4] !== VERSION || n === 0 || (type !== TYPE_PULSES && type !== TYPE_TABLE)) {
    throw new ImageError('unsupported header');
  }
  const size = dataSize(type, bits, n);
  if (img.length < HEADER_SIZE + size) throw new ImageError('data is cut short');
  const data = img.subarray(HEADER_SIZE, HEADER_SIZE + size);
  if (crc32(data, crc32(img.subarray(0, 28))) !== dv.getUint32(28, true)) {
    throw new ImageError('CRC mismatch');
  }

  let name = '';
  for (let i = 16; i < 28 && img[i] !== 0; i++) {
    name += img[i] >= 0x20 && img[i] <= 0x7e ? String.fromCharCode(img[i]) : '?';
  }

  const ddv = new DataView(data.buffer, data.byteOffset, data.byteLength);
  if (type === TYPE_PULSES) {
    const pulses = [];
    for (let i = 0; i < n; i++) {
      pulses.push([ddv.getUint32(i * 8, true), ddv.getUint32(i * 8 + 4, true)]);
    }
    return { name, type, tickNs: param, pulses };
  }
  const samples = new Array(n);
  for (let i = 0; i < n; i++) samples[i] = bits <= 8 ? data[i] : ddv.getUint16(i * 2, true);
  return { name, type, bits, sampleHz: param, samples };
}
