// The room server as the game meets it: real connections to `wrangler dev`.
import assert from "node:assert/strict";
import { spawn } from "node:child_process";
import { after, before, test } from "node:test";

const kPort = 8799;
const kUrl = `ws://127.0.0.1:${kPort}/v1`;
let server;

before(async () => {
  server = spawn("npx", ["wrangler", "dev", "--port", String(kPort), "--ip", "127.0.0.1"], {
    cwd: new URL("..", import.meta.url),
    detached: true,
    stdio: "ignore",
    env: { ...process.env, WRANGLER_SEND_METRICS: "false", CI: "1" },
  });
  for (let i = 0; i < 300; ++i) {
    try {
      if ((await fetch(`http://127.0.0.1:${kPort}/`)).ok) return;
    } catch {
      // Not up yet.
    }
    await new Promise((r) => setTimeout(r, 100));
  }
  throw new Error("wrangler dev did not start");
});

after(() => process.kill(-server.pid));

class Player {
  constructor(path) {
    this.messages = [];
    this.waiting = [];
    this.socket = new WebSocket(`${kUrl}/${path}`);
    this.socket.binaryType = "arraybuffer";
    this.socket.onmessage = (e) => {
      const message = typeof e.data === "string" ? e.data : [...new Uint8Array(e.data)];
      const next = this.waiting.shift();
      if (next) next(message);
      else this.messages.push(message);
    };
    this.closed = new Promise((r) => (this.socket.onclose = (e) => r(e.code)));
    this.socket.onerror = () => {};
  }
  next() {
    if (this.messages.length) return Promise.resolve(this.messages.shift());
    return new Promise((resolve, reject) => {
      const timer = setTimeout(() => reject(new Error("no message")), 5000);
      this.waiting.push((m) => {
        clearTimeout(timer);
        resolve(m);
      });
    });
  }
  send(...bytes) {
    this.socket.send(new Uint8Array(bytes));
  }
  async welcome() {
    const m = await this.next();
    assert.equal(m[0], 2);
    const text = (at) => String.fromCharCode(...m.slice(at + 1, at + 1 + m[at]));
    const code = text(3);
    const token = text(4 + code.length);
    const at = 5 + code.length + token.length;
    return { you: m[1], host: m[2], code, token, others: m.slice(at + 1, at + 1 + m[at]) };
  }
}

async function open(people) {
  const host = new Player("new");
  const players = [host];
  const { code } = await host.welcome();
  for (let i = 1; i < people; ++i) {
    const p = new Player(`join/${code.toLowerCase()}`);
    const w = await p.welcome();
    assert.deepEqual([w.you, w.host, w.others.length], [i, 0, i]);
    for (const other of players) assert.deepEqual(await other.next(), [3, i]);
    players.push(p);
  }
  return { code, players };
}

test("members hear each other, and nobody else", async () => {
  const { players } = await open(3);
  const other = await open(2);
  players[1].send(0xff, 7, 8);
  assert.deepEqual(await players[0].next(), [1, 1, 7, 8]);
  assert.deepEqual(await players[2].next(), [1, 1, 7, 8]);
  players[2].send(0, 9);
  assert.deepEqual(await players[0].next(), [1, 2, 9]);
  players[0].send(1, 5);
  assert.deepEqual(await players[1].next(), [1, 0, 5]);
  await new Promise((r) => setTimeout(r, 100));
  for (const p of [...players, ...other.players]) assert.equal(p.messages.length, 0);
});

test("a ping is answered", async () => {
  const { players } = await open(1);
  players[0].socket.send("ping");
  assert.equal(await players[0].next(), "pong");
});

test("a room has four places, and before the match one is free again when somebody leaves", async () => {
  const { code, players } = await open(4);
  const fifth = new Player(`join/${code}`);
  await fifth.closed;
  assert.equal(fifth.messages.length, 0);
  players[2].socket.close();
  for (const i of [0, 1, 3]) assert.deepEqual(await players[i].next(), [4, 2, 0]);
  assert.equal((await new Player(`join/${code}`).welcome()).you, 2);
});

test("a started match only lets its members back in", async () => {
  const { code, players } = await open(1);
  const second = new Player(`join/${code}`);
  const { token } = await second.welcome();
  players[0].send(0xfe, 1);
  await players[0].next();
  await new Promise((r) => setTimeout(r, 100));
  const stranger = new Player(`join/${code}`);
  await stranger.closed;
  assert.equal(stranger.messages.length, 0);
  second.socket.close();
  assert.deepEqual(await players[0].next(), [4, 1, 0]);
  const back = await new Player(`join/${code}?token=${token}`).welcome();
  assert.deepEqual([back.you, back.host, back.others], [1, 0, [0]]);
  assert.deepEqual(await players[0].next(), [3, 1]);
  // A second connection takes the place of the first.
  const again = new Player(`join/${code}?token=${token}`);
  assert.equal((await again.welcome()).you, 1);
});

test("after a match others may join again, in the places of those who left", async () => {
  const { code, players } = await open(3);
  players[0].send(0xfe, 1);
  await new Promise((r) => setTimeout(r, 100));
  players[1].socket.close();
  assert.deepEqual(await players[0].next(), [4, 1, 0]);
  players[0].send(0xfe, 2);
  await new Promise((r) => setTimeout(r, 100));
  assert.equal((await new Player(`join/${code}`).welcome()).you, 1);
});

test("another member becomes the host when the host leaves", async () => {
  const { players } = await open(3);
  players[0].socket.close();
  assert.deepEqual(await players[1].next(), [4, 0, 1]);
  assert.deepEqual(await players[2].next(), [4, 0, 1]);
});

// Takes as long as the room gives them.
test("a member that has gone quiet is out, and one that pings stays", { timeout: 60000 }, async () => {
  const { players } = await open(2);
  const pings = setInterval(() => players[1].socket.send("ping"), 5000);
  const messages = [];
  while (messages.at(-1)?.[0] !== 4) {
    await new Promise((r) => setTimeout(r, 200));
    messages.push(...players[1].messages.splice(0).filter((m) => m !== "pong"));
  }
  clearInterval(pings);
  assert.deepEqual(messages, [[4, 0, 1]]);
  assert.equal(await players[0].closed, 4002);
});

test("only the host can start the match", async () => {
  const { code, players } = await open(2);
  players[1].send(0xfe, 1);
  await new Promise((r) => setTimeout(r, 100));
  assert.equal((await new Player(`join/${code}`).welcome()).you, 2);
});

test("a flood ends the connection", async () => {
  const { players } = await open(2);
  for (let i = 0; i < 500; ++i) players[1].send(0, 1);
  assert.equal(await players[1].closed, 1008);
});

test("rooms that do not exist are refused", async () => {
  for (const code of ["BBBBBB", "AEIOUY", "BB"]) {
    const p = new Player(`join/${code}`);
    await p.closed;
    assert.equal(p.messages.length, 0);
  }
  assert.equal((await fetch(`http://127.0.0.1:${kPort}/v1/new`)).status, 426);
});

test("a browser is told why it is refused", async () => {
  const { code, players } = await open(4);
  assert.equal(await new Player("join/BBBBBB?refuse=close").closed, 4404);
  assert.equal(await new Player("join/hello?refuse=close").closed, 4404);
  assert.equal(await new Player(`join/${code}?refuse=close`).closed, 4423);
  players[0].send(0xfe, 1);
  await new Promise((r) => setTimeout(r, 100));
  assert.equal(await new Player(`join/${code}?refuse=close`).closed, 4403);
  assert.equal((await new Player("new?refuse=close").welcome()).you, 0);
});
