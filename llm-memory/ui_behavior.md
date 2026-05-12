# UI & Runtime Behavior Notes

Summary of recent UI and runtime decisions (for AI assistant reference):

- ClassSettings (Teacher):
  - Exposed as an MDI child (defaults editor). Accept/Reject now close the MDI child.
  - Defaults are persisted to `QSettings` under `ClassDefaults/*` and copied into runtime settings only when the class is started.

- Start Class (Teacher):
  - `StartClassDialog` is shown as an MDI subwindow (not modal). On `accepted()` the dialog's config is validated and `ClassServer::startServer()` is called.
  - If start succeeds, `StudentViewer` is opened and runtime defaults are applied.

- Chat buffering and deduplication:
  - Server-side `ClassServer::chatMessageReceived` remains the authoritative source of chat messages.
  - Teacher `TeacherChatWidget` subscribes directly to server signals and appends messages.
  - `MainWindow::onChatMessageReceived` will no longer duplicate appends; it buffers messages only while the chat widget is closed.
  - Student `ClassClient` buffers `CHAT` messages while UI is closed and exposes `takeChatBuffer()` for playback.

- Server-initiated disconnect handling (Student):
  - `ClassClient` emits `serverInitiatedDisconnect(const QString &reason)` when a `DISCONNECT` frame is received.
  - Student `MainWindow` shows an informational dialog with the reason and cleans up connect/sign-in UI state. Client-side reconnect/backoff still runs as configured.

- Logging:
  - Both Teacher and Student apps install a Qt message handler that appends log entries to `%APPDATA%/ClassLAN/log/Teacher.log` and `%APPDATA%/ClassLAN/log/Student.log` respectively.

- Status bar behavior:
  - **Student**: Right-side status shows `IP | Offline` when disconnected, `IP | Online` when signed in. Updates on `onSignedIn()` and `onDisconnected()`.
  - **Teacher**: Right-side status shows `IP | Idle` when server is stopped, `IP | InClass` when server is running. Updates in `onServerStateChanged()`.

These notes are intended to guide further protocol/UI changes and to ensure consistent behavior across Teacher/Student apps.
