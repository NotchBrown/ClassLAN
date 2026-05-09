# StudentViewer: Selection & Control Panel

Purpose: document behavior and implementation details for the Teacher-side `StudentViewer` selection model and control panel actions.

Summary of behavior implemented:
- Selection
  - Both `ThumbnailView` (grid of `StudentCard`) and `ListView` (`QListWidget`) support selecting students.
  - Thumbnail: clicking a `StudentCard` selects that student (single-select by click). Selected card shows a blue border.
  - List: uses `QListWidget::ExtendedSelection`, allowing multiple selection via Ctrl/Shift.
  - Selection is synchronized between views when switching: selection state is preserved (the same student IDs remain selected).
  - `StudentViewer::selectionChanged(const QStringList &selectedIds)` is emitted when selection changes.

- Control Panel
  - The `Student Control` group now contains:
    - `Selected: N` label — shows number of selected students.
    - `Clear Hand` button — removes the "(Hand)" marker locally and emits `clearHandRequested(const QStringList &ids)`.
    - `Kick` button — emits `kickRequested(const QStringList &ids)`.
  - Buttons are enabled only when there is at least one selected student.
  - `MainWindow` listens to these signals and forwards commands to `ClassServer`:
    - `clearHandRequested` -> `ClassServer::sendCommandToClient(studentId, "SET_HAND", {"handRaised": false})` for each selected student.
    - `kickRequested` -> Teacher UI will mark selected students as handled locally; it **will not** call `ClassServer::disconnectClient()` to avoid disruptive socket closures. This is a silent/ignore policy — the server socket remains open. (See `llm-memory/kick_policy.md` for details.)

- Hand state preservation
  - `StudentViewer` maintains `m_handSet` (QSet<QString>) of studentIds that are currently marked as "handRaised".
  - When `onStudentHandStateChanged` is called, `m_handSet` is updated and UI labels/cards reflect `(Hand)`.
  - On `updateStudentView()` (view switch / refresh), the code uses `m_handSet` to re-add the `(Hand)` marker so the state is not lost during view switches.

Notes and limitations
- Thumbnail selection is single-click single-select for now (no multi-select with Ctrl). List view supports multi-select; when multiple are selected in list view and you switch back to thumbnail, only the last-clicked student will be highlighted in thumbnail (thumbnail single-select behavior).
- `SET_HAND` command: teacher instructs client to update hand state; client handles `SET_HAND` by calling `setHandRaised(...)`, which sends a heartbeat back to the server. This was chosen to keep server-side state consistent.
- Control Panel actions are implemented conservatively: `Kick` sends a `DISCONNECT` with reason and closes the socket; server-side `onDisconnected` will emit `clientDisconnected` which updates UI.

Files changed (overview):
- `Teacher/src/widget/student_viewer/student_viewer.cpp` / `.h`
- `Teacher/src/widget/student_card/student_card.cpp` / `.h`
- `Teacher/src/server/class_server.cpp` / `.h`
- `Teacher/src/widget/main_window/main_window.cpp`
- `Student/src/client/class_client.cpp` (handles `SET_HAND`)

Update this file if selection/multi-select semantics or control actions change.
