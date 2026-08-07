// Mock Aegis backend: serves the recorded contract fixtures over the real
// /api/v1 paths and replays stream.sse forever with rewritten t/seq.
// Usage: node tests/mock-feed/server.mjs --port 8420
import { createServer } from 'node:http';
import { readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const FIXTURES = join(dirname(fileURLToPath(import.meta.url)), 'fixtures');
const TICK_MS = 50;
const HEALTH_EVERY_TICKS = 20;
const SEQ_PER_TICK = 2;

const args = process.argv.slice(2);
const portFlag = args.indexOf('--port');
const PORT = portFlag >= 0 ? Number(args[portFlag + 1]) : 8420;

const config = JSON.parse(readFileSync(join(FIXTURES, 'config.json'), 'utf8'));
const vehicles = JSON.parse(readFileSync(join(FIXTURES, 'vehicles.json'), 'utf8'));
const snapshot = JSON.parse(readFileSync(join(FIXTURES, 'snapshot.json'), 'utf8'));
const history = JSON.parse(readFileSync(join(FIXTURES, 'history.json'), 'utf8'));

function parseSseFrames(text) {
  const frames = [];
  for (const block of text.split(/\n\n+/)) {
    const event = /^event: (.+)$/m.exec(block)?.[1];
    const data = /^data: (.+)$/m.exec(block)?.[1];
    if (event !== undefined && data !== undefined) {
      frames.push({ event, data: JSON.parse(data) });
    }
  }
  return frames;
}

const frames = parseSseFrames(readFileSync(join(FIXTURES, 'stream.sse'), 'utf8'));
const hello = frames.find((f) => f.event === 'hello');
const loop = frames.filter((f) => f.event !== 'hello');
if (hello === undefined || !loop.some((f) => f.event === 'tick')) {
  throw new Error('stream.sse fixture must contain a hello and at least one tick');
}

// One global clock: reconnects resume the same advancing session.
const sessionId = `s_${Date.now().toString(36)}`;
let seq = hello.data.seq;
let stateSeq = snapshot.stateSeq;
let loopIndex = 0;

function emit(res, event, data) {
  res.write(`event: ${event}\nid: ${data.seq}\ndata: ${JSON.stringify(data)}\n\n`);
}

function nextTickFrames() {
  const out = [];
  seq += SEQ_PER_TICK;
  const now = Date.now();
  // Advance through the recording until one tick has been emitted; state and
  // health frames ride along in their recorded positions.
  for (;;) {
    const frame = loop[loopIndex];
    loopIndex = (loopIndex + 1) % loop.length;
    if (frame.event === 'tick') {
      out.push({ event: 'tick', data: { ...frame.data, t: now, seq } });
      return out;
    }
    if (frame.event === 'state') {
      stateSeq += 1;
      out.push({ event: 'state', data: { ...frame.data, tMs: now, seq, stateSeq } });
    }
    // Recorded health cadence follows tick count below, not recorded position.
  }
}

const streams = new Set();
let ticksSinceHealth = 0;
// Test hook: hold every open stream but stop writing to it. This is what an
// out-of-comms robot actually looks like -- the socket never errors, it just
// goes quiet -- and it is the case a client-side reconnect cannot detect.
let muted = false;

setInterval(() => {
  if (muted) {
    return;
  }
  const batch = nextTickFrames();
  ticksSinceHealth += 1;
  if (ticksSinceHealth >= HEALTH_EVERY_TICKS) {
    ticksSinceHealth = 0;
    const health = loop.find((f) => f.event === 'health');
    if (health !== undefined) {
      batch.push({ event: 'health', data: { ...health.data, seq } });
    }
  }
  for (const res of streams) {
    for (const frame of batch) {
      emit(res, frame.event, frame.data);
    }
  }
}, TICK_MS);

function sendJson(res, body) {
  const text = JSON.stringify(body);
  res.writeHead(200, {
    'Content-Type': 'application/json',
    'Content-Length': Buffer.byteLength(text),
    'Cache-Control': 'no-cache',
  });
  res.end(text);
}

function shiftedHistory(idsParam) {
  const deltaMs = Date.now() - history.toMs;
  const wanted = idsParam === null ? null : new Set(idsParam.split(','));
  const channels = history.channels
    .filter((ch) => wanted === null || wanted.has(ch.id))
    .map((ch) => ({ ...ch, t: ch.t.map((t) => t + deltaMs) }));
  return { ...history, fromMs: history.fromMs + deltaMs, toMs: history.toMs + deltaMs, channels };
}

function openStream(res) {
  res.writeHead(200, {
    'Content-Type': 'text/event-stream',
    'Cache-Control': 'no-cache',
    Connection: 'keep-alive',
  });
  res.write('retry: 2000\n\n');
  emit(res, 'hello', { ...hello.data, sessionId, tMs: Date.now(), seq });
  streams.add(res);
  res.on('close', () => {
    streams.delete(res);
  });
}

const server = createServer((req, res) => {
  const url = new URL(req.url, `http://localhost:${PORT}`);
  const path = url.pathname;
  if (path === '/healthz') {
    sendJson(res, { status: 'ok' });
    return;
  }
  if (path === '/__control/mute' || path === '/__control/unmute') {
    muted = path === '/__control/mute';
    sendJson(res, { muted });
    return;
  }
  if (path === '/api/v1/config') {
    sendJson(res, config);
    return;
  }
  if (path === '/api/v1/vehicles') {
    sendJson(res, { ...vehicles, tMs: Date.now() });
    return;
  }
  const vehicleMatch = /^\/api\/v1\/vehicles\/[^/]+\/(stream|snapshot|channels\/history)$/.exec(
    path,
  );
  if (vehicleMatch === null) {
    res.writeHead(404, { 'Content-Type': 'application/json' });
    res.end('{"error":"not found"}');
    return;
  }
  if (vehicleMatch[1] === 'stream') {
    openStream(res);
  } else if (vehicleMatch[1] === 'snapshot') {
    sendJson(res, { ...snapshot, tMs: Date.now(), seq, stateSeq });
  } else {
    sendJson(res, shiftedHistory(url.searchParams.get('ids')));
  }
});

server.listen(PORT, () => {
  console.log(`mock-feed: fixtures on http://localhost:${PORT} (session ${sessionId})`);
});
