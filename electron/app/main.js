// The companion app page: the device's settings and output, and the
// sequences on the device and in files.

import { Shell } from './lib/shell.js';
import { Device } from './lib/device.js';
import { encodeImage, decodeImage, TYPE_PULSES, TYPE_TABLE, NAME_MAX } from './lib/image.js';
import { parseNumbers, toPairs, seqToText } from './lib/textfile.js';
import { prepare, imageSize, sizeProblem, TIMER_HZ, TABLE_MIN_BITS, TABLE_MAX_BITS } from './lib/prepare.js';
import { fmtDuration, fmtFreq, fmtBytes, parseDuration, parseFreq, parseVolts } from './lib/format.js';
import { WavePlot } from './lib/plot.js';

const $ = (sel) => document.querySelector(sel);
const $$ = (sel) => [...document.querySelectorAll(sel)];

function el(tag, props = {}, ...children) {
  const e = Object.assign(document.createElement(tag), props);
  e.append(...children.filter((c) => c !== null && c !== undefined && c !== false));
  return e;
}

const app = {
  link: null, // {port, reader, writer, readDone, name}
  shell: null,
  device: null,
  status: null,
  catalog: [], // seq list
  catalogGen: null,
  cache: new Map(), // catalog index -> decoded sequence (for catalogGen)
  files: [], // {id, filename, numbers, params, seq, error}
  nextId: 1,
  selected: null, // {kind: 'device', index} or {kind: 'file', id}
  pollTimer: null,
  polling: false,
  failures: 0,
  transfer: false,
};

const plot = new WavePlot($('#plot'), $('#tooltip'));
plot.clear('Select a sequence, or open a file');

// ---------------------------------------------------------------- messages

function toast(text, kind = 'info') {
  const t = el('div', { className: `toast ${kind}`, textContent: text });
  $('#toasts').append(t);
  setTimeout(() => t.remove(), kind === 'error' ? 7000 : 3500);
}

let unseen = 0;
function log(text, cls = '') {
  const pre = $('#log');
  const atEnd = pre.scrollTop + pre.clientHeight >= pre.scrollHeight - 4;
  if (!cls) cls = /<err>/.test(text) ? 'err' : /<wrn>/.test(text) ? 'wrn' : '';
  pre.append(el('div', { className: cls, textContent: text }));
  while (pre.childElementCount > 1000) pre.firstChild.remove();
  if (atEnd) pre.scrollTop = pre.scrollHeight;
  if (!$('#log-box').open) $('#log-count').textContent = `(${++unseen} new)`;
}
$('#log-box').addEventListener('toggle', () => {
  unseen = 0;
  $('#log-count').textContent = '';
});

async function act(fn, done) {
  try {
    const st = await fn();
    if (st && typeof st === 'object' && 'mode' in st) renderStatus(st);
    if (done) toast(done, 'ok');
    return true;
  } catch (e) {
    toast(e.message, 'error');
    return false;
  }
}

// ---------------------------------------------------------------- connection

function setConn(state, text) {
  $('#conn').className = `conn ${state}`;
  $('#conn-text').textContent = text;
}

// the port chooser that navigator.serial.requestPort() opens
const portDialog = $('#port-dialog');
let portChoice = '';
window.pulsegen.onPorts((ports) => {
  const list = $('#port-list');
  const last = localStorage.getItem('port');
  // the CP2102 on the board first
  ports.sort((a, b) => (b.vendorId === '10c4') - (a.vendorId === '10c4'));
  if (!ports.some((p) => p.portId === portChoice)) {
    portChoice = (ports.find((p) => p.portName === last) ?? ports[0])?.portId ?? '';
  }
  list.replaceChildren(
    ...(ports.length
      ? ports.map((p) => {
          const li = el('li', {}, p.portName, el('small', { textContent: p.displayName || 'serial port' }));
          li.classList.toggle('active', p.portId === portChoice);
          li.onclick = () => {
            portChoice = p.portId;
            $$('#port-list li').forEach((x) => x.classList.toggle('active', x === li));
          };
          li.ondblclick = () => portDialog.close('ok');
          li.dataset.name = p.portName;
          return li;
        })
      : [el('li', { className: 'empty', textContent: 'No serial ports. Is the board plugged in?' })]),
  );
  $('#port-ok').disabled = !portChoice;
  if (!portDialog.open) portDialog.showModal();
});
portDialog.addEventListener('close', () => {
  const ok = portDialog.returnValue === 'ok' && portChoice;
  const name = $('#port-list li.active')?.dataset.name;
  if (ok && name) {
    localStorage.setItem('port', name);
    app.pendingName = name;
  }
  window.pulsegen.choosePort(ok ? portChoice : '');
  portDialog.returnValue = '';
});

async function connect() {
  let port;
  try {
    port = await navigator.serial.requestPort();
  } catch {
    return; // cancelled
  }
  const name = app.pendingName ?? 'serial port';
  setConn('trouble', `Opening ${name}…`);
  try {
    await port.open({ baudRate: 115200, bufferSize: 8192 });
  } catch (e) {
    setConn('', 'Not connected');
    toast(`Can't open ${name}: ${e.message}`, 'error');
    return;
  }

  const decoder = new TextDecoderStream();
  const readDone = port.readable.pipeTo(decoder.writable).catch(() => {});
  const reader = decoder.readable.getReader();
  const writer = port.writable.getWriter();
  const encoder = new TextEncoder();
  app.link = { port, reader, writer, readDone, name };
  app.shell = new Shell((s) => writer.write(encoder.encode(s)), { onLine: (l) => log(l) });
  app.device = new Device(app.shell);

  (async () => {
    try {
      for (;;) {
        const { value, done } = await reader.read();
        if (done) break;
        app.shell.feed(value);
      }
    } catch {
      /* port gone */
    }
    if (app.link?.port === port) disconnect('The device went away');
  })();

  $('#connect').textContent = 'Disconnect';
  try {
    await writer.write(encoder.encode('\r')); // end whatever was typed
    await new Promise((r) => setTimeout(r, 150));
    renderStatus(await app.device.setEcho(false));
    await refreshCatalog();
  } catch (e) {
    toast(`${name} doesn't answer like a pulsegen: ${e.message}`, 'error');
    await disconnect();
    return;
  }
  setConn('on', `Connected · ${name}`);
  log(`connected to ${name}`, 'app');
  app.pollTimer = setInterval(poll, 250);
}

async function disconnect(reason) {
  const link = app.link;
  if (!link) return;
  app.link = null;
  clearInterval(app.pollTimer);
  if (!reason) {
    // leave the shell as a terminal expects it
    await Promise.race([app.device.setEcho(true).catch(() => {}), new Promise((r) => setTimeout(r, 400))]);
  }
  app.shell.abort(reason ?? 'disconnected');
  try {
    await link.reader.cancel();
    await link.readDone;
    link.writer.releaseLock();
    await link.port.close();
  } catch {
    /* already gone */
  }
  app.shell = app.device = app.status = null;
  app.catalog = [];
  app.catalogGen = null;
  app.cache.clear();
  setConn('', 'Not connected');
  $('#connect').textContent = 'Connect…';
  $('#device-panel').classList.add('offline');
  $('#run-state').className = 'run-state';
  $('#run-state').textContent = '—';
  $('#startstop').disabled = true;
  renderLists();
  if (app.selected?.kind === 'device') {
    app.selected = null;
    showNothing();
  } else {
    renderViewer();
  }
  if (reason) toast(reason, 'error');
  log(reason ?? 'disconnected', 'app');
}

navigator.serial.addEventListener('disconnect', (e) => {
  if (e.target === app.link?.port) disconnect('The device was unplugged');
});

$('#connect').onclick = () => (app.link ? disconnect() : connect());
window.addEventListener('beforeunload', () => app.link && disconnect());

async function poll() {
  if (!app.device || app.polling || app.transfer || app.shell.busy > 0) return;
  app.polling = true;
  try {
    renderStatus(await app.device.status());
    if (app.failures >= 3) setConn('on', `Connected · ${app.link.name}`);
    app.failures = 0;
  } catch {
    if (++app.failures === 3) setConn('trouble', `No answer · ${app.link?.name}`);
  } finally {
    app.polling = false;
  }
}

// ---------------------------------------------------------------- settings

const intIn = (words) => (t) => {
  const s = t.trim().toLowerCase();
  if (words.includes(s)) return 0;
  return /^\d+$/.test(s) ? Number(s) : NaN;
};

// device values: on/off in 10 µs units, level in mV
const FIELDS = {
  on: { parse: (t) => parseDuration(t, 'ms') / 1e4, fmt: (v) => fmtDuration(v * 1e4), min: 1, max: 9999999 },
  off: { parse: (t) => parseDuration(t, 'ms') / 1e4, fmt: (v) => fmtDuration(v * 1e4), min: 1, max: 9999999 },
  count: { parse: intIn(['continuous', 'cont']), fmt: (v) => (v ? String(v) : 'continuous'), min: 0, max: 9999 },
  freq: { parse: parseFreq, fmt: (v) => fmtFreq(v), min: 1, max: 500000 },
  duty: { parse: (t) => Number(t.replace('%', '').trim() || NaN), fmt: (v) => `${v} %`, min: 0, max: 100 },
  level: { parse: (t) => parseVolts(t) / 10, fmt: (v) => `${(v / 1000).toFixed(2)} V`, min: 200, max: 600, scale: 10 },
  repeat: { parse: intIn(['loop']), fmt: (v) => (v ? String(v) : 'loop'), min: 0, max: 9999 },
};

for (const input of $$('input[data-key]')) {
  const key = input.dataset.key;
  const f = FIELDS[key];
  const revert = () => {
    input.classList.remove('invalid');
    if (app.status) input.value = f.fmt(app.status[key]);
  };
  input.addEventListener('keydown', (e) => {
    if (e.key === 'Enter') input.blur();
    if (e.key === 'Escape') {
      revert();
      input.blur();
    }
  });
  input.addEventListener('change', async () => {
    if (!app.device) return;
    const raw = f.parse(input.value);
    const v = Math.round(raw);
    if (!Number.isFinite(raw) || v < f.min || v > f.max || Math.abs(raw - v) > 1e-6) {
      input.classList.add('invalid');
      toast(`${input.value}: ${input.parentElement.querySelector('small')?.textContent ?? 'out of range'}`, 'error');
      return;
    }
    input.classList.remove('invalid');
    input.classList.add('saving');
    await act(() => app.device.set(key, v * (f.scale ?? 1)));
    input.classList.remove('saving');
    revert();
  });
}

$$('#mode button').forEach((b) => {
  b.onclick = () => app.device && act(() => app.device.set('mode', Number(b.dataset.mode)));
});
$('#arm').onchange = (e) => act(() => app.device.set('arm', e.target.checked ? 1 : 0));
$('#inv').onchange = (e) => act(() => app.device.set('inv', e.target.checked ? 1 : 0));
$('#seq-select').onchange = (e) => act(() => app.device.set('seq', Number(e.target.value)));
$('#startstop').onclick = () =>
  act(() => (app.status?.running ? app.device.stop() : app.device.start()));

function renderStatus(st) {
  const prev = app.status;
  app.status = st;
  $('#device-panel').classList.remove('offline');

  $$('#mode button').forEach((b) => b.classList.toggle('active', Number(b.dataset.mode) === st.mode));
  $$('.mode-fields').forEach((g) => g.classList.toggle('shown', Number(g.dataset.mode) === st.mode));
  for (const input of $$('input[data-key]')) {
    const key = input.dataset.key;
    if (document.activeElement !== input && !input.classList.contains('invalid')) {
      input.value = FIELDS[key].fmt(st[key]);
    }
  }
  $('#arm').checked = st.armed;
  $('#inv').checked = st.inverted;
  $('#pulse-period').textContent = fmtDuration((st.on + st.off) * 1e4);
  $('#pwm-actual').textContent = st.pwm_actual_mhz ? fmtFreq(st.pwm_actual_mhz / 1000, 7) : '—';

  const play = $('#seq-play');
  play.classList.toggle('bad', st.seq_err !== 0);
  if (st.mode !== 2) play.textContent = '—';
  else if (st.seq_err === -34) play.textContent = 'too fast to play';
  else if (st.seq_err) play.textContent = 'invalid';
  else if (st.seq_type === TYPE_TABLE) play.textContent = `${fmtFreq(st.seq_out_mhz / 1000)} · ${fmtDuration(st.seq_pass_ns)}`;
  else play.textContent = `${fmtDuration(st.seq_pass_ns)} per pass`;
  if (document.activeElement !== $('#seq-select')) $('#seq-select').value = String(st.seq);

  const rs = $('#run-state');
  rs.textContent = st.running ? (st.armed ? 'RUNNING · ARMED' : 'RUNNING') : st.armed ? 'ARMED' : 'STOPPED';
  rs.className = `run-state ${st.running ? 'running' : ''}`;
  const ss = $('#startstop');
  ss.disabled = false;
  ss.textContent = st.running ? 'Stop' : 'Start';
  ss.className = st.running ? 'wide stop' : 'primary wide';

  if (st.catalog !== app.catalogGen && !app.transfer) {
    refreshCatalog();
  } else if (!prev || prev.seq !== st.seq || prev.inverted !== st.inverted || prev.running !== st.running ||
             prev.mode !== st.mode || prev.repeat !== st.repeat) {
    renderLists();
    renderViewer({ keepView: true });
  }
}

// ---------------------------------------------------------------- sequences

async function refreshCatalog() {
  if (!app.device) return;
  const gen = app.status?.catalog;
  try {
    app.catalog = await app.device.list();
  } catch (e) {
    toast(`Can't list the sequences: ${e.message}`, 'error');
    return;
  }
  app.catalogGen = gen;
  app.cache.clear();
  $('#seq-select').replaceChildren(
    ...app.catalog.map((s, i) => el('option', { value: String(i), textContent: s.stored ? `${s.name} (stored)` : s.name })),
  );
  if (app.status) $('#seq-select').value = String(app.status.seq);
  if (app.selected?.kind === 'device') {
    // the same sequence may have moved, or be gone
    const sel = app.selected;
    if (sel.index >= app.catalog.length || app.catalog[sel.index].name !== sel.name) {
      const i = app.catalog.findIndex((s) => s.name === sel.name);
      if (i >= 0) select({ kind: 'device', index: i, name: sel.name });
      else {
        app.selected = null;
        showNothing();
      }
    } else select(sel);
  }
  renderLists();
}

const typeName = (t) => (t === TYPE_PULSES ? 'pulses' : 'table');

function renderLists() {
  const dl = $('#device-list');
  if (!app.device) {
    dl.replaceChildren(el('li', { className: 'empty', textContent: 'Not connected' }));
  } else {
    dl.replaceChildren(
      ...app.catalog.map((s, i) => {
        const current = app.status?.mode === 2 && app.status.seq === i;
        const li = el(
          'li',
          { title: current ? 'selected on the device' : '' },
          el('div', { className: `name ${current ? 'current' : ''}`, textContent: s.name }),
          el('div', { className: 'meta' }, `${typeName(s.type)} · ${s.n}`, s.stored && el('span', { className: 'tag stored', textContent: 'stored' })),
        );
        li.classList.toggle('active', app.selected?.kind === 'device' && app.selected.index === i);
        li.onclick = () => select({ kind: 'device', index: i, name: s.name });
        return li;
      }),
    );
  }

  const fl = $('#file-list');
  if (!app.files.length) {
    fl.replaceChildren(el('li', { className: 'empty', textContent: 'Open or drop a number list or a .pseq image' }));
    return;
  }
  fl.replaceChildren(
    ...app.files.map((f) => {
      const problem = fileProblem(f);
      const li = el(
        'li',
        { title: f.filename },
        el('div', { className: 'name', textContent: f.params.name || '(no name)' }),
        el('div', { className: 'meta' }, problem ? el('span', { className: 'bad', textContent: '⚠ ' + problem }) : `${typeName(f.params.type)} · ${f.seq.pulses?.length ?? f.seq.samples.length}`),
      );
      li.classList.toggle('active', app.selected?.kind === 'file' && app.selected.id === f.id);
      li.onclick = () => select({ kind: 'file', id: f.id });
      return li;
    }),
  );
}

async function select(sel) {
  app.selected = sel;
  renderLists();
  if (sel.kind === 'device' && !app.cache.has(sel.index)) {
    const gen = app.catalogGen;
    showProgress(`Reading ${sel.name}…`, 0);
    try {
      const { seq } = await app.device.read(sel.index, (done, total) => showProgress(`Reading ${sel.name}…`, done / total));
      if (gen === app.catalogGen) app.cache.set(sel.index, seq);
    } catch (e) {
      toast(`Can't read ${sel.name}: ${e.message}`, 'error');
    } finally {
      hideProgress();
    }
    if (app.selected !== sel) return;
  }
  renderViewer();
}

// what is in the viewer: {seq, file?, entry?, index?}
function current() {
  const sel = app.selected;
  if (sel?.kind === 'device') {
    const seq = app.cache.get(sel.index);
    return seq && { seq, entry: app.catalog[sel.index], index: sel.index };
  }
  if (sel?.kind === 'file') {
    const file = app.files.find((f) => f.id === sel.id);
    return file && { seq: file.seq, file };
  }
  return null;
}

function showNothing() {
  $('#v-name').textContent = 'No sequence selected';
  $('#v-tag').hidden = true;
  $('#v-actions').replaceChildren();
  $('#v-params').hidden = true;
  $('#v-info').replaceChildren();
  plot.clear('Select a sequence, or open a file');
}

function info(label, value, cls = '') {
  return el('div', {}, el('dt', { textContent: label }), el('dd', { className: cls, textContent: value }));
}

function renderViewer({ keepView = false } = {}) {
  const cur = current();
  if (!cur) {
    if (app.selected?.kind === 'device') plot.clear('Could not read the sequence');
    else showNothing();
    return;
  }
  const { seq, file, entry, index } = cur;
  $('#v-name').textContent = file ? file.params.name || '(no name)' : seq.name;
  const tag = $('#v-tag');
  tag.hidden = false;
  tag.className = `tag ${file ? 'file' : entry?.stored ? 'stored' : ''}`;
  tag.textContent = file ? 'file' : entry?.stored ? 'stored' : 'built-in';

  // facts and whether it plays
  const repeat = app.status?.mode === 2 ? app.status.repeat : 0;
  const problem = file ? fileProblem(file) : null;
  const items = [];
  if (!problem || seq) {
    const p = file?.error ? { ok: false, reason: file.error } : prepare(seq, repeat);
    if (seq.type === TYPE_PULSES) {
      items.push(info('Type', 'pulse list'), info('Pulses', String(seq.pulses.length)), info('Time base', fmtDuration(seq.tickNs)));
    } else {
      items.push(
        info('Type', 'modulation table'),
        info('Samples', String(seq.samples.length)),
        info('Carrier', `${seq.bits} bit · ${fmtFreq(TIMER_HZ / 2 ** seq.bits, 4)}`),
        info('Sample rate', fmtFreq(seq.sampleHz)),
      );
    }
    if (p.ok) {
      items.push(info('One pass', fmtDuration(p.passNs)));
      if (seq.type === TYPE_TABLE) items.push(info('Output', fmtFreq(p.outHz)));
    }
    items.push(info('Image', fmtBytes(imageSize(seq))));
    const bad = problem ?? (p.ok ? null : p.reason);
    items.push(info('Plays', bad ?? (repeat ? `yes, ${repeat}×` : 'yes'), bad ? 'bad' : 'ok'));
  }
  $('#v-info').replaceChildren(...items);

  if (file) renderParams(file);
  else $('#v-params').hidden = true;
  renderActions(cur, problem);

  if (file?.error) plot.clear(file.error);
  else plot.show(seq, { inverted: !!app.status?.inverted, keepView });
}

function renderActions({ seq, file, entry, index }, problem) {
  const connected = !!app.device;
  const b = (text, fn, props = {}) => el('button', { textContent: text, onclick: fn, ...props });
  const exportBtns = [
    b('Export values…', () => download(`${seq.name || 'sequence'}.txt`, seqToText(seq), 'text/plain')),
    b('Save image…', () => download(`${seq.name || 'sequence'}.pseq`, encodeImage(seq), 'application/octet-stream')),
  ];
  let btns;
  if (file) {
    btns = [
      b('Upload to device', () => upload(file), {
        className: 'primary',
        disabled: !connected || !!problem || !!file.error,
        title: connected ? 'Store it as the device\'s sequence (replaces the stored one)' : 'Connect first',
      }),
      ...(file.error ? [] : exportBtns),
      b('Close', () => closeFile(file)),
    ];
  } else {
    const playing = app.status?.running && app.status.mode === 2 && app.status.seq === index;
    btns = [
      b(playing ? 'Playing' : 'Play', () => play(index), { className: 'primary', disabled: !connected || playing }),
      b('Edit a copy', () => addFile(seq.name, numbersOf(seq), paramsOf(seq))),
      ...exportBtns,
      entry?.stored && b('Erase', () => eraseStored(seq.name), { className: 'danger', disabled: !connected }),
    ];
  }
  $('#v-actions').replaceChildren(...btns.filter(Boolean));
}

async function play(index) {
  await act(async () => {
    if (app.status.mode !== 2) await app.device.set('mode', 2);
    if (app.status.seq !== index) await app.device.set('seq', index);
    return app.device.start();
  });
}

async function eraseStored(name) {
  if (!confirm(`Erase "${name}" from the device?`)) return;
  await act(() => app.device.erase(), `Erased ${name}`);
  await poll();
}

async function upload(file) {
  const stored = app.catalog.find((s) => s.stored);
  if (stored && !confirm(`Replace "${stored.name}" on the device with "${file.params.name}"?`)) return;
  const image = encodeImage(file.seq);
  app.transfer = true;
  const t0 = performance.now();
  try {
    showProgress(`Uploading ${file.params.name}…`, 0);
    await app.device.upload(image, (done, total) =>
      showProgress(`Uploading ${file.params.name}… ${fmtBytes(done)} of ${fmtBytes(total)}`, done / total));
    toast(`Stored "${file.params.name}" (${fmtBytes(image.length)} in ${((performance.now() - t0) / 1000).toFixed(1)} s)`, 'ok');
  } catch (e) {
    toast(`Upload failed: ${e.message}`, 'error');
  } finally {
    hideProgress();
    app.transfer = false;
  }
  try {
    renderStatus(await app.device.status());
    await refreshCatalog();
    const i = app.catalog.findIndex((s) => s.stored);
    if (i >= 0) select({ kind: 'device', index: i, name: app.catalog[i].name });
  } catch {
    /* the poll will retry */
  }
}

function showProgress(text, frac) {
  const p = $('#progress');
  p.hidden = false;
  p.querySelector('span').textContent = text;
  p.querySelector('.bar div').style.width = `${Math.round(frac * 100)}%`;
}

function hideProgress() {
  $('#progress').hidden = true;
}

function download(name, data, type) {
  const url = URL.createObjectURL(new Blob([data], { type }));
  el('a', { href: url, download: name }).click();
  setTimeout(() => URL.revokeObjectURL(url), 5000);
}

// ---------------------------------------------------------------- files

function numbersOf(seq) {
  return seq.type === TYPE_PULSES ? seq.pulses.flat() : [...seq.samples];
}

function paramsOf(seq) {
  return seq.type === TYPE_PULSES
    ? { name: seq.name, type: TYPE_PULSES, tickNs: seq.tickNs, bits: 10, sampleHz: 1000 }
    : { name: seq.name, type: TYPE_TABLE, tickNs: 10000, bits: seq.bits, sampleHz: seq.sampleHz };
}

function cleanName(text) {
  return text.replace(/\.[^.]*$/, '').replace(/[^\x20-\x7e]/g, '').slice(0, NAME_MAX) || 'sequence';
}

// smallest carrier the values fit, preferring 10 bit
function guessBits(numbers) {
  const max = Math.max(0, ...numbers);
  if (max <= 1024) return 10;
  for (let b = 11; b <= TABLE_MAX_BITS; b++) if (max <= 2 ** b) return b;
  return TABLE_MAX_BITS;
}

// a text file: the header comment seqToText() writes tells the parameters
function paramsFromText(text, numbers, filename) {
  const pul = /^#\s*(.{1,12}?): pulse list, high low in ticks of (\d+) ns/m.exec(text);
  if (pul) return { name: pul[1], type: TYPE_PULSES, tickNs: Number(pul[2]), bits: 10, sampleHz: 1000 };
  const tab = /^#\s*(.{1,12}?): table, (\d+) bit duty .*?, (\d+) Hz/m.exec(text);
  if (tab) return { name: tab[1], type: TYPE_TABLE, tickNs: 10000, bits: Number(tab[2]), sampleHz: Number(tab[3]) };
  return { name: cleanName(filename), type: TYPE_TABLE, tickNs: 10000, bits: guessBits(numbers), sampleHz: 1000 };
}

function buildSeq(file) {
  const p = file.params;
  file.error = null;
  try {
    file.seq =
      p.type === TYPE_PULSES
        ? { name: p.name, type: TYPE_PULSES, tickNs: p.tickNs, pulses: toPairs(file.numbers) }
        : { name: p.name, type: TYPE_TABLE, bits: p.bits, sampleHz: p.sampleHz, samples: file.numbers };
  } catch (e) {
    file.seq = null;
    file.error = e.message;
  }
}

// why it can't be uploaded, or null
function fileProblem(file) {
  if (file.error) return file.error;
  const name = file.params.name;
  if (!name || name.length > NAME_MAX || !/^[\x20-\x7e]+$/.test(name)) return `name: 1 to ${NAME_MAX} ASCII characters`;
  const p = prepare(file.seq, 0);
  return sizeProblem(file.seq) ?? (p.ok ? null : p.reason);
}

function addFile(filename, numbers, params) {
  const file = { id: app.nextId++, filename, numbers, params };
  buildSeq(file);
  app.files.push(file);
  select({ kind: 'file', id: file.id });
}

function closeFile(file) {
  app.files = app.files.filter((f) => f !== file);
  app.selected = null;
  renderLists();
  showNothing();
}

async function openFiles(list) {
  for (const f of list) {
    try {
      const bytes = new Uint8Array(await f.arrayBuffer());
      if (String.fromCharCode(...bytes.subarray(0, 4)) === 'PSEQ') {
        const seq = decodeImage(bytes);
        addFile(f.name, numbersOf(seq), paramsOf(seq));
      } else {
        const text = new TextDecoder().decode(bytes);
        const numbers = parseNumbers(text);
        if (!numbers.length) throw new Error('no numbers in it');
        addFile(f.name, numbers, paramsFromText(text, numbers, f.name));
      }
    } catch (e) {
      toast(`${f.name}: ${e.message}`, 'error');
    }
  }
}

$('#open-file').onclick = () => $('#file-input').click();
$('#file-input').onchange = async (e) => {
  await openFiles([...e.target.files]);
  e.target.value = '';
};
const seqPanel = $('#sequences');
seqPanel.addEventListener('dragover', (e) => {
  e.preventDefault();
  seqPanel.classList.add('drop');
});
seqPanel.addEventListener('dragleave', (e) => {
  if (!seqPanel.contains(e.relatedTarget)) seqPanel.classList.remove('drop');
});
seqPanel.addEventListener('drop', (e) => {
  e.preventDefault();
  seqPanel.classList.remove('drop');
  openFiles([...e.dataTransfer.files]);
});

// the parameter form of a file sequence
const form = $('#v-params');
form.bits.replaceChildren(
  ...Array.from({ length: TABLE_MAX_BITS - TABLE_MIN_BITS + 1 }, (_, i) => {
    const b = TABLE_MIN_BITS + i;
    return el('option', { value: String(b), textContent: `${b} bit · ${fmtFreq(TIMER_HZ / 2 ** b, 4)}` });
  }),
);

function renderParams(file) {
  form.hidden = false;
  const p = file.params;
  const set = (input, value) => {
    if (document.activeElement !== input) {
      input.value = value;
      input.classList.remove('invalid');
    }
  };
  set(form.name, p.name);
  set(form.type, String(p.type));
  set(form.tick, fmtDuration(p.tickNs));
  set(form.bits, String(p.bits));
  set(form.rate, fmtFreq(p.sampleHz));
  $$('#v-params [data-type]').forEach((x) => (x.hidden = Number(x.dataset.type) !== p.type));
}

function editParam(input) {
  const file = current()?.file;
  if (!file) return;
  const p = file.params;
  let ok = true;
  switch (input.name) {
    case 'name':
      p.name = input.value;
      break;
    case 'type':
      p.type = Number(input.value);
      break;
    case 'bits':
      p.bits = Number(input.value);
      break;
    case 'tick': {
      const ns = parseDuration(input.value, 'us');
      ok = Number.isFinite(ns) && ns > 0 && Math.abs(ns - Math.round(ns)) < 1e-6;
      if (ok) p.tickNs = Math.round(ns);
      break;
    }
    case 'rate': {
      const hz = parseFreq(input.value);
      ok = Number.isFinite(hz) && hz > 0 && Math.abs(hz - Math.round(hz)) < 1e-6;
      if (ok) p.sampleHz = Math.round(hz);
      break;
    }
  }
  input.classList.toggle('invalid', !ok);
  if (!ok) return;
  buildSeq(file);
  renderLists();
  renderViewer({ keepView: input.name === 'name' });
}

form.addEventListener('submit', (e) => e.preventDefault());
form.addEventListener('input', (e) => ['name', 'type', 'bits'].includes(e.target.name) && editParam(e.target));
form.addEventListener('change', (e) => editParam(e.target));
form.addEventListener('keydown', (e) => e.key === 'Enter' && e.target.blur());
