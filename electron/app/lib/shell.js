// Line protocol over the Zephyr shell. Commands run one at a time; each
// ends with a line "ok [result]" or "error <errno> <text>" (src/seq_shell.c,
// src/remote_shell.c). Everything else that arrives (log lines, the prompt,
// echoed input) is passed to onLine.

const ANSI = /\x1b\[[0-9;?]*[A-Za-z]/g;
const PROMPT = /^(uart:~\$ ?)+/;

export class ShellError extends Error {
  constructor(command, errno, text) {
    super(`${command}: ${text}`);
    this.errno = errno;
    this.text = text;
  }
}

export class Shell {
  // write(string): sends to the device, returns a promise
  constructor(write, { onLine = () => {}, timeoutMs = 3000 } = {}) {
    this.write = write;
    this.onLine = onLine;
    this.timeoutMs = timeoutMs;
    this.buf = '';
    this.queue = Promise.resolve();
    this.pending = null;
    this.busy = 0; // commands queued or running
  }

  // Feed received text (decoded); call for every chunk.
  feed(text) {
    this.buf += text;
    let i;
    while ((i = this.buf.indexOf('\n')) >= 0) {
      const raw = this.buf.slice(0, i);
      this.buf = this.buf.slice(i + 1);
      this.line(raw.replace(ANSI, '').replace(/\r/g, '').replace(PROMPT, '').trim());
    }
  }

  line(text) {
    if (!text) return;
    const p = this.pending;
    let m;
    if (p && (m = /^ok(?: (.*))?$/.exec(text))) {
      this.settle(null, { result: m[1] ?? '', lines: p.lines });
    } else if (p && (m = /^error (-?\d+) ?(.*)$/.exec(text))) {
      this.settle(new ShellError(p.command, Number(m[1]), m[2] || 'failed'));
    } else if (p && /: command not found$|: wrong parameter count$/.test(text)) {
      this.settle(new ShellError(p.command, -38, `${text} (firmware too old?)`));
    } else {
      if (p) p.lines.push(text);
      this.onLine(text);
    }
  }

  settle(err, value) {
    const p = this.pending;
    this.pending = null;
    clearTimeout(p.timer);
    if (err) p.reject(err);
    else p.resolve(value);
  }

  // Run a command; resolves with {result, lines} (the text after "ok" and
  // other lines it printed), rejects with ShellError.
  run(command, { timeoutMs = this.timeoutMs } = {}) {
    this.busy++;
    const job = this.queue.then(
      () =>
        new Promise((resolve, reject) => {
          const timer = setTimeout(() => {
            if (this.pending?.timer === timer) {
              this.settle(new ShellError(command, -110, 'no answer from the device'));
            }
          }, timeoutMs);
          this.pending = { command, resolve, reject, timer, lines: [] };
          Promise.resolve(this.write(command + '\r')).catch((e) => {
            if (this.pending?.timer === timer) this.settle(e);
          });
        }),
    );
    const done = () => this.busy--;
    job.then(done, done);
    this.queue = job.catch(() => {});
    return job;
  }

  // Fail what is running (on disconnect).
  abort(reason) {
    if (this.pending) this.settle(new ShellError(this.pending.command, -5, reason));
  }
}
