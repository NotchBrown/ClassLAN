# Screen Capture Protocol

## Purpose
This document specifies the protocol for student screen capture and transmission in ClassLAN. Teachers can monitor student screens in real-time through the Student Viewer with configurable capture intervals and JPEG quality.

## Configuration

### SCREEN_CONFIG (Server → Student)

Sent by server to configure student screen capture parameters.

**Direction**: Server → Client (Teacher → Student)

**Payload**:
```json
{
  "type": "SCREEN_CONFIG",
  "timestamp": 1680000000000,
  "data": {
    "interval": 60000,
    "quality": 70
  }
}
```

**Fields**:
- `interval` (integer): Milliseconds between screen captures (30000-300000, i.e., 30s-5min)
- `quality` (integer): JPEG compression quality 0-100 (default: 70)

**Trigger Events**:
1. When server starts (broadcast to all connected clients)
2. When settings change in Teacher UI (Remote Settings dialog)
3. When new student connects (send current configuration)

**Server Behavior**:
- Store current configuration in `ClassServer::m_screenConfig`
- On `SCREEN_CONFIG` change, broadcast to all signed-in clients
- **Ignored students**: Do not send SCREEN_CONFIG, but they also must not capture/send screens

### SCREEN_CAPTURE (Student → Server)

Student periodically sends captured screen image to server.

**Direction**: Client → Server (Student → Teacher)

**Payload**:
```json
{
  "type": "SCREEN_CAPTURE",
  "timestamp": 1680000001234,
  "data": {
    "image": "base64-encoded-jpeg-data",
    "width": 1920,
    "height": 1080,
    "clientId": "uuid-of-this-connection"
  }
}
```

**Fields**:
- `image` (string): Base64-encoded JPEG image data
- `width` (integer): Original screen width in pixels
- `height` (integer): Original screen height in pixels
- `clientId` (string): Client's unique connection ID (helps server route to correct viewer)

**Timing**:
- Student timer triggers at interval specified in SCREEN_CONFIG
- Client must verify screen config has been received before first capture
- Captures continue until client disconnects or config interval is set to 0

**Data Size Considerations**:
- Typical screenshot size: 1920×1080 with 70% quality ≈ 150-300 KB
- Base64 encoding adds ~33% overhead → ~200-400 KB per message
- With 60s interval: ~3-7 KB/s bandwidth per student
- Teachers should adjust quality/interval based on network capacity

**Client Behavior (StudentClient)**:
1. On receipt of SCREEN_CONFIG:
   - Update local timer interval and quality settings
   - Start/restart capture timer if `interval > 0`
   - Do NOT capture if client is marked as ignored (though client won't know this)

2. Timer tick:
   - Grab full screen using `QScreen::grabWindow()`
   - Compress to JPEG with specified quality
   - Base64 encode
   - Build SCREEN_CAPTURE message with current screen dimensions
   - Send via `sendScreenCapture()`

3. On disconnect:
   - Stop capture timer
   - Clear buffered image data

**Server Behavior (ClassServer)**:
1. On receipt of SCREEN_CAPTURE:
   - Validate sender is signed-in and NOT ignored
   - Store latest image in `m_clientScreens[clientId]`
   - Emit signal: `screenCaptureReceived(clientId, studentId, image, width, height)`

2. Do NOT accept SCREEN_CAPTURE from ignored students:
   - Check `m_clients[socket].ignored`
   - Silently discard if ignored (no error response)

3. Cleanup:
   - On client disconnect, delete corresponding cached image
   - Limit cache size to prevent memory bloat (e.g., keep only latest per client)

**Teacher UI Integration**:
- `StudentScreenWidget` (new MDI subwindow) listens to `screenCaptureReceived` signal
- Display latest image for selected student
- Auto-refresh as new images arrive (typically every 60s)
- Show "waiting for capture..." if no image received yet

## SSL/TLS Transport

All SCREEN_CONFIG and SCREEN_CAPTURE messages traverse the SSL/TLS encrypted channel established during initial authentication. No additional encryption is required.

## Ignored Student Behavior

When a student is ignored (kicked from class):
- Server does NOT send SCREEN_CONFIG (optimization)
- Student should not send SCREEN_CAPTURE (will be discarded)
- If student attempts capture, server silently discards (no error signal back)
- If student is un-ignored, server sends SCREEN_CONFIG to resume capture

## Error Handling

**Client-side**:
- If screen grab fails: Log error, skip this capture cycle, retry on next timer tick
- If JPEG encoding fails: Log error, skip capture
- If Base64 encoding fails: Treat as fatal, reconnect

**Server-side**:
- If Base64 decode fails: Log and discard message
- If SCREEN_CAPTURE from unknown clientId: Discard (likely race condition during disconnect)

## Future Extensions

1. **Selective screen regions**: Support capturing only part of screen (e.g., application window)
2. **Dynamic quality adjustment**: Server could reduce quality if bandwidth is congested
3. **Screen delta**: Send only changed regions (RFB-style) instead of full screenshot
4. **Multiple monitors**: Support multi-monitor setups by sending multiple captures
5. **Remote control feedback**: Draw annotation/cursor position from teacher on image

## Changes from Previous Versions

- **v1** (2026-05-12): Initial protocol specification for basic full-screen capture

---

**Document Status**: Active  
**Last Updated**: 2026-05-12  
**Related Files**:
- [comm_stat_machine.md](llm-memory/comm_stat_machine.md) - State machine reference
- [two_step_auth.md](llm-memory/two_step_auth.md) - Authentication protocol
