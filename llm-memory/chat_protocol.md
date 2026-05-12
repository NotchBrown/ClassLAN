# Chat/CHAT protocol

Purpose: document the single public-room chat protocol for ClassLAN.

Message types (JSON, newline-delimited framing):

- From client -> server: `CHAT`
  - payload `data` object:
    - `room`: string, currently only `"public"`
    - `message`: string, UTF-8
  - Example:
    {
      "type": "CHAT",
      "timestamp": 1680000000000,
      "data": { "room": "public", "message": "Hello everyone" }
    }

- From server -> client: `CHAT`
  - payload `data` object:
    - `from`: string (clientId or 'Teacher')
    - `message`: string
  - The server will forward received `CHAT` messages to all signed-in clients when public chat is enabled.
  - Example:
    {
      "type": "CHAT",
      "timestamp": 1680000001234,
      "data": { "from": "2023406009:郭宗搏", "message": "Hello" }
    }

Server behavior:
- The server exposes a boolean flag `allowPublicChat` defaulting to the teacher configuration.
- When `CHAT` is received from a signed-in client and `allowPublicChat` is true and the client is NOT ignored, the server broadcasts the `CHAT` (with `from`) to all signed-in and non-ignored clients and emits an internal `chatMessageReceived(from,message)` signal for the teacher UI.
- If `allowPublicChat` is false, the server may ignore or respond with an `ERROR` message to the sender.
- **Ignored students**: Chat messages from ignored students are silently dropped. Ignored students do not receive broadcast chat messages from other clients.

Client behavior (Student):
- The client presents a chat UI that sends `CHAT` messages to the server using `ClassClient::sendChatMessage()`.
- The client listens for `CHAT` messages and emits `chatMessageReceived(from,message)` for UI components to append to the chat view.

Teacher UI:
- A `ChatWindow` is available in the Teacher Class UI. When the teacher sends a message, the server broadcasts it to all clients as `from: "Teacher"`.
- The `StudentViewer` control panel exposes a `Allow Public Chat` checkbox which toggles `allowPublicChat` on the server via the main window.

Notes:
- This is a basic public chat (single-room). Future extensions may include per-class rooms, private messages, or server-side moderation.
- This file should be updated if message schema or behavior changes.
