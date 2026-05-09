# Hand-raise protocol

Purpose: document the lightweight protocol and UI flags for student "raise hand" feature.

Client-side (Student)
- Field: `handRaised` (boolean) included in the `HEARTBEAT` message payload (JSON).
- API: `ClassClient::setHandRaised(bool)` updates local state and emits `handStateChanged(bool)` immediately. To reduce UI latency, the client now also sends an immediate `HEARTBEAT` message when the hand state changes so the teacher observes the change without waiting for the periodic heartbeat.

Server-side (Teacher / ClassServer)
- The server parses `HEARTBEAT` messages and checks `handRaised`.
- When a student's `handRaised` value changes, the server updates `ClientInfo::handRaised` and emits `studentHandStateChanged(clientId, raised)`.
- The server does not block heartbeats; hand state is ancillary data.

Teacher UI behavior
- `StudentViewer` exposes checkboxes in Global Control:
  - `Allow Student Raise Hand` (when unchecked, teacher ignores `studentHandStateChanged` events)
  - `Show Hand Notifications` (when checked, teacher shows a popup when a student's hand state changes)
- `MainWindow` subscribes to `studentHandStateChanged` and forwards the event to `StudentViewer::onStudentHandStateChanged` for visual updates if `Allow Student Raise Hand` is enabled, and will show popups if `Show Hand Notifications` is enabled.

Notes
- Hand state is tied to the client's heartbeat timing; UI will reflect state immediately on the client side, but teacher sees changes only when a heartbeat arrives.
- The protocol uses newline-delimited JSON framing; the `HEARTBEAT` `data` object now includes `{"handRaised": true/false}`.

File: This file documents the changes made under the `Teacher` and `Student` modules and should be updated if the protocol changes.
