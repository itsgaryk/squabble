// The room server: brings the players of a private match together and passes on what they send each other.
// It knows nothing of the game. README.md describes the messages.
import { newCode, validCode } from "./code";
import { Room } from "./room";

export { Room };

export interface Env {
  ROOMS: DurableObjectNamespace<Room>;
}

const kTries = 5;

function room(env: Env, code: string): DurableObjectStub<Room> {
  return env.ROOMS.get(env.ROOMS.idFromName(code));
}

// A browser does not tell a page why it was refused. With ?refuse=close it is let in and shown out again.
function refuse(answer: Response): Response {
  const pair = new WebSocketPair();
  pair[1].accept();
  pair[1].close(4000 + answer.status, "Refused");
  return new Response(null, { status: 101, webSocket: pair[0] });
}

export default {
  async fetch(request: Request, env: Env): Promise<Response> {
    const url = new URL(request.url);
    const answer = await connect(url, request, env);
    const wanted = url.searchParams.get("refuse") === "close" && request.headers.get("Upgrade")?.toLowerCase() === "websocket";
    return wanted && answer.status >= 400 ? refuse(answer) : answer;
  },
} satisfies ExportedHandler<Env>;

async function connect(url: URL, request: Request, env: Env): Promise<Response> {
  const path = url.pathname;
  if (path === "/") return new Response("squabble rooms\n");
  const match = /^\/v1\/(new|join\/([^/]+))$/.exec(path);
  if (!match) return new Response("Not found\n", { status: 404 });
  if (request.headers.get("Upgrade")?.toLowerCase() !== "websocket")
    return new Response("WebSocket only\n", { status: 426 });
  if (match[1] === "new") {
    for (let i = 0; i < kTries; ++i) {
      const code = newCode();
      const answer = await room(env, code).fetch(`https://room/new/${code}`, request);
      if (answer.status !== 409) return answer; // that code is not in use
    }
    return new Response("No free room\n", { status: 503 });
  }
  const code = (match[2] ?? "").toUpperCase();
  if (!validCode(code)) return new Response("No such room\n", { status: 404 });
  const token = url.searchParams.get("token") ?? "";
  return room(env, code).fetch(`https://room/join/${code}?token=${encodeURIComponent(token)}`, request);
}
