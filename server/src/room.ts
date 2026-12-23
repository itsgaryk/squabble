// One room: up to four members, one of whom is the host. Between messages the object may be put to sleep
// with the connections kept open, so everything it needs is in its storage and with the connections.
import { DurableObject } from "cloudflare:workers";
import type { Env } from "./index";

const kMaxMembers = 4;
const kMaxMessage = 256 * 1024;
const kMessagesPerSecond = 60;
const kEmptyFor = 10 * 60 * 1000; // an empty room waits this long for somebody to come back
// The copies ping every ten seconds. One whose network is gone does not say that it leaves, so the room looks.
const kLookEvery = 15 * 1000;
const kLongestQuiet = 25 * 1000;

// The first byte of a message.
const enum To {
  Everyone = 0xff, // everyone else
  Room = 0xfe,
}
const enum From {
  Member = 1,
  Welcome = 2,
  Joined = 3,
  Left = 4,
}
// To.Room, from the host:
const kLock = 1; // the match starts: only members may come back from now on
const kUnlock = 2; // it is over: anybody may join again

interface Member {
  id: number;
  token: string; // proves that a returning member is the same one
}
interface State {
  code: string;
  host: number;
  locked: boolean;
  members: Member[];
}

// With a connection.
interface Attachment {
  id: number;
  since: number; // when it connected
}

export class Room extends DurableObject<Env> {
  private state: State | undefined;
  private emptySince = 0; // not kept: an object that was put to sleep has been empty for long enough
  private readonly traffic = new Map<WebSocket, { second: number; messages: number }>();

  constructor(ctx: DurableObjectState, env: Env) {
    super(ctx, env);
    // Answered without waking the object.
    ctx.setWebSocketAutoResponse(new WebSocketRequestResponsePair("ping", "pong"));
    void ctx.blockConcurrencyWhile(async () => {
      this.state = await ctx.storage.get<State>("state");
    });
  }

  override async fetch(request: Request): Promise<Response> {
    const url = new URL(request.url);
    const [, action, code = ""] = url.pathname.split("/");
    let member: Member | undefined;
    if (action === "new") {
      if (this.state) return new Response("In use\n", { status: 409 });
      this.state = { code, host: 0, locked: false, members: [] };
      member = this.addMember();
    } else {
      if (!this.state) return new Response("No such room\n", { status: 404 });
      const token = url.searchParams.get("token");
      member = token ? this.state.members.find((m) => m.token === token) : undefined;
      if (!member) {
        if (this.state.locked) return new Response("The match has started\n", { status: 403 });
        member = this.addMember();
      }
      if (!member) return new Response("The room is full\n", { status: 423 });
    }
    if (!member) return new Response("The room is full\n", { status: 423 });

    // A returning member's old connection may not have noticed yet that it is gone.
    const id = member.id;
    for (const socket of this.connections(id)) {
      socket.serializeAttachment(null);
      socket.close(4001, "Connected again");
    }
    const others = this.connected();
    if (!others.includes(this.state.host)) this.state.host = id;
    await this.save();

    const pair = new WebSocketPair();
    this.ctx.acceptWebSocket(pair[1]);
    pair[1].serializeAttachment({ id, since: Date.now() } satisfies Attachment);
    pair[1].send(this.welcome(member, others));
    this.broadcast(new Uint8Array([From.Joined, id]), id);
    await this.ctx.storage.setAlarm(Date.now() + kLookEvery);
    return new Response(null, { status: 101, webSocket: pair[0] });
  }

  override async webSocketMessage(socket: WebSocket, message: string | ArrayBuffer): Promise<void> {
    const from = this.memberOf(socket);
    if (from === undefined || !this.state) return;
    if (typeof message === "string") return; // a ping with something else in it
    if (message.byteLength > kMaxMessage) return socket.close(1009, "Too long");
    if (this.isFlooding(socket)) return socket.close(1008, "Too many messages");
    const bytes = new Uint8Array(message);
    const to = bytes[0];
    if (to === undefined) return;
    if (to === To.Room) {
      const lock = bytes[1] === kLock;
      if ((lock || bytes[1] === kUnlock) && from === this.state.host && this.state.locked !== lock) {
        this.state.locked = lock;
        // Who left before the match has no place in it, and who left during it has none afterwards.
        const here = this.connected();
        this.state.members = this.state.members.filter((m) => here.includes(m.id));
        await this.save();
      }
      return;
    }
    const passed = new Uint8Array(bytes.length + 1);
    passed.set([From.Member, from]);
    passed.set(bytes.subarray(1), 2);
    if (to === To.Everyone) this.broadcast(passed, from);
    else for (const other of this.connections(to)) this.send(other, passed);
  }

  override async webSocketClose(socket: WebSocket): Promise<void> {
    await this.leave(socket);
  }

  override async webSocketError(socket: WebSocket): Promise<void> {
    await this.leave(socket);
  }

  override async alarm(): Promise<void> {
    for (const socket of this.ctx.getWebSockets()) {
      const heard = this.ctx.getWebSocketAutoResponseTimestamp(socket)?.getTime() ?? 0;
      const since = (socket.deserializeAttachment() as Attachment | null)?.since;
      if (since === undefined || Date.now() - Math.max(heard, since) < kLongestQuiet) continue;
      await this.leave(socket);
      socket.close(4002, "Gone quiet");
    }
    if (this.connected().length > 0) {
      await this.ctx.storage.setAlarm(Date.now() + kLookEvery);
      return;
    }
    // Unless that was only just now.
    if (this.emptySince && Date.now() - this.emptySince < kEmptyFor) return;
    this.state = undefined;
    await this.ctx.storage.deleteAll();
  }

  private async leave(socket: WebSocket): Promise<void> {
    this.traffic.delete(socket);
    const id = this.memberOf(socket);
    if (id === undefined || !this.state) return;
    socket.serializeAttachment(null);
    const here = this.connected();
    // Before the match a place is free again at once. Afterwards it is kept.
    if (!this.state.locked) this.state.members = this.state.members.filter((m) => m.id !== id);
    if (this.state.host === id && here.length > 0) this.state.host = Math.min(...here);
    await this.save();
    if (here.length === 0) {
      this.emptySince = Date.now();
      await this.ctx.storage.setAlarm(Date.now() + kEmptyFor);
    }
    this.broadcast(new Uint8Array([From.Left, id, this.state.host]));
  }

  private addMember(): Member | undefined {
    const members = this.state?.members ?? [];
    for (let id = 0; id < kMaxMembers; ++id) {
      if (members.some((m) => m.id === id)) continue;
      const member = { id, token: crypto.randomUUID() };
      members.push(member);
      return member;
    }
    return undefined;
  }

  // The member's number, the host's, the code, the token, and who else is here.
  private welcome(member: Member, others: number[]): Uint8Array {
    const text = (s: string) => [s.length, ...new TextEncoder().encode(s)];
    const { host, code } = this.state!;
    return new Uint8Array([From.Welcome, member.id, host, ...text(code), ...text(member.token), others.length, ...others]);
  }

  private memberOf(socket: WebSocket): number | undefined {
    return (socket.deserializeAttachment() as Attachment | null)?.id;
  }

  private connections(id: number): WebSocket[] {
    return this.ctx.getWebSockets().filter((s) => this.memberOf(s) === id);
  }

  private connected(): number[] {
    const ids = this.ctx.getWebSockets().map((s) => this.memberOf(s));
    return ids.filter((id): id is number => id !== undefined).sort((a, b) => a - b);
  }

  private broadcast(bytes: Uint8Array, except?: number): void {
    for (const socket of this.ctx.getWebSockets()) {
      const id = this.memberOf(socket);
      if (id !== undefined && id !== except) this.send(socket, bytes);
    }
  }

  private send(socket: WebSocket, bytes: Uint8Array): void {
    try {
      socket.send(bytes);
    } catch {
      // It is closing; webSocketClose follows.
    }
  }

  private isFlooding(socket: WebSocket): boolean {
    const second = Math.floor(Date.now() / 1000);
    const seen = this.traffic.get(socket);
    if (!seen || seen.second !== second) {
      this.traffic.set(socket, { second, messages: 1 });
      return false;
    }
    return ++seen.messages > kMessagesPerSecond;
  }

  private async save(): Promise<void> {
    await this.ctx.storage.put("state", this.state);
  }
}
