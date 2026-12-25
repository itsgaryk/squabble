# The room server's messages

The room server brings the players of a private online match together. Somebody creates a room and gets a code; the
others join with it, and from then on the server passes on what they send each other. It knows nothing of the game:
the creator's copy decides the match (see [Online matches](ARCHITECTURE.md#online-matches)). It keeps no record of
what is sent, and a room is gone ten minutes after the last player left.

Its code is in a repository of its own. This is what `src/online/` and any server it connects to have to agree on.
Another server's address goes in the launcher's Server box, or in `--online-server <address>`. Everybody in a match
needs the same.

A room code is six of the letters `BCDFGHJKLMNPQRSTVWXZ`.

A room is a WebSocket: `/v1/new` for a new one, `/v1/join/<code>` for one that exists. Refusals are HTTP statuses:
404 no such room, 403 the match has started, 423 the room is full, 503 no free code. Browsers hide these from the
page, so with `?refuse=close` the server takes the connection and closes it with 4000 and the status, such as
4404. Members have the numbers 0 to 3. One of them is the host: the creator, and when the host leaves, the lowest
number that is left.

Binary messages from a member start with whom they are for:

| First byte | Meaning |
|---|---|
| 0 to 3 | to that member |
| 255 | to everybody else |
| 254, then 1 | from the host: the match starts. Nobody new gets in, and members keep their places |
| 254, then 2 | from the host: the match is over. Others may join again, and the places of those who left are free |

Binary messages from the server:

| Bytes | Meaning |
|---|---|
| 1, member, ... | what that member sent |
| 2, your number, host, code, token, others | the first message. Code and token are a length and the characters; others is how many are here and their numbers |
| 3, member | joined, or came back |
| 4, member, host | left; and who is the host now |

A member whose connection broke comes back with `/v1/join/<code>?token=<token>`. The text `ping` is answered with
`pong`. A member who sends more than 60 messages in a second, or one over 256 KB, is disconnected. So
is one that sends nothing and does not ping for 25 seconds: its network may be gone.
