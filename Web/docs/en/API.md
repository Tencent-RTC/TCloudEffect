# Cloud Effect Web SDK · API Reference

> **Last updated**: 2026-11-26　　**SDK version**: 1.4.1　　**Platform**: Web (browser)

This document describes the public interfaces, parameters, return values, states, and error
codes of the Cloud Effect Web SDK. The integration flow and best practices are in the
**Integration Guide** (`Integration.md`).

---

## 1. Interface summary

The SDK offers two entry points: **realtime** (high-level, RTC built in, recommended) and **control plane** (low-level, you bring your own RTC).

| Interface / object | Description |
|---|---|
| `TCloudEffectRealtime.createRealtimeClient(options)` | **Realtime**: input camera + microphone; the AI-processed video + audio is rendered into `videoContainer` (see section 9) |
| `TCloudEffect.createEffectClient(options)` | **Control plane**: creates an effect task and returns the task client (see section 3) |
| `client.start()` | Starts stream creation |
| `client.updateEffect(params)` | Switches the reference image and the effect type |
| `client.stop()` | Ends the effect task and stops billing |
| `client` read-only properties | Task identity and state |
| `client.setOnStateChangeListener` | Receives task state changes |
| `client.setOnErrorListener` | Receives errors from both the creation and running phases |

---

## 2. Importing

```js
import {
  TCloudEffect,                   // entry class
  TCloudEffectOptions,            // creation options
  TCloudEffectRtcInfo,            // room and identity info
  TCloudEffectClient,             // client type
  TCloudEffectUpdateResult,       // updateEffect result enum (numeric)
  TCloudEffectErrorCode,          // error code enum (numeric)
  TCloudEffectTaskState,          // task state enum (numeric)
  TCloudEffectEditingType,        // editing scenario enum (numeric)
  TCloudEffectModerationLevel,    // moderation level enum (numeric)
  TCloudEffectRegion,             // service region enum (numeric)
} from 'tcloud-effect-web'
```

---

## 3. `TCloudEffect.createEffectClient(options)`

### 3.1 Description

Creates an effect task. `options` must be a `TCloudEffectOptions` instance and
`options.rtcInfo` must be a `TCloudEffectRtcInfo` instance; a plain object throws `TypeError`.

The call returns an unstarted `TCloudEffectClient` synchronously
(`state === TCloudEffectTaskState.IDLE`). It only validates and assembles the objects; no
request is sent. Start the task in this order:

1. `client.setOnErrorListener(...)` / `client.setOnStateChangeListener(...)` / `client.setLogger(...)` (optional)
2. `client.start()`

See 4.1 for these methods.

Stream creation is asynchronous. After `start()` the state goes `CREATING` → `INITIALIZING` →
`ACTIVE`. **Billing starts when the task goes live (`ACTIVE` is reported)**; failures are
reported through `setOnErrorListener`.

### 3.2 `TCloudEffectOptions`

| Property | Type | Description |
|---|---|---|
| `rtcInfo` | `TCloudEffectRtcInfo` | Required. Room and identity information, see 3.3 |
| `imageUrl` | string | Required. Reference image URL. Must be a publicly reachable `http(s)` image URL |
| `editingType` | `TCloudEffectEditingType` | Required. Editing scenario, see 3.4. Must not be `UNSPECIFIED` |
| `moderationLevel` | `TCloudEffectModerationLevel` | Optional. Content moderation level, see 3.5. Defaults to `STRICT` |
| `region` | `TCloudEffectRegion` | Optional. Service region. Defaults to `CN`; overseas services must explicitly set `GLOBAL` |

These properties can be passed in the constructor (see the example in 3.7), or set one by one
with the matching setters (`setRtcInfo` / `setImageUrl` / `setEditingType` /
`setModerationLevel` / `setRegion`). Every setter returns the options object, so calls can be chained.

**Note**: the service endpoint is built into the SDK and needs no configuration; use `region`
to select the mainland China or global backend. Every request authenticates with the
application ID, the effect identity (reusing `effectUserId`), and its userSig passed in `rtcInfo`.

**`region` values**

| Enum | Value | Description |
|---|---|---|
| `TCloudEffectRegion.CN` | `0` | Mainland China (default) |
| `TCloudEffectRegion.GLOBAL` | `1` | Global |

### 3.3 `rtcInfo`

| Property | Required | Description |
|---|---|---|
| `appId` | Yes | The SDKAppID of your RTC application |
| `roomId` | Yes | Room ID. Must be a string |
| `anchorId` | Yes | Host identity — the identity you publish under. The service pulls this stream as its input |
| `effectUserId` | Yes | Identity of the effect picture inside the room. You choose it; subscribe to it to receive the picture |
| `userSigProvider` | Yes | Fetches a userSig on demand, see [3.3.1](#331-usersigprovider) |

These properties can be passed in the constructor, or set one by one with the matching setters.
Every setter returns the rtcInfo object, so calls can be chained.

**Note**: `roomId`, `anchorId`, and `effectUserId` accept only letters, digits, underscore, and
hyphen, up to 32 characters. **Static userSig fields are no longer accepted**: a long-lived bearer
credential in client config means a leak impersonates the host. Supply short-lived signatures
through `userSigProvider` instead.

> **Important**
> `anchorId` and `effectUserId` must be different values and must not be swapped. If they are equal
> or swapped, the task goes live and billing starts, but the backend automatically closes the
> session after about 15 seconds without a video uplink, and no effect picture arrives.

### 3.3.1 `userSigProvider`

Type: `(userId: string) => string`

Use it when the userSig is signed by your own server with a short lifetime. It is called once
**before every request** and receives the identity as `userId`:

- `effectUserId` — the authentication identity of every request envelope, and the effect identity used for `RtcInfo.Token` at task creation
- `anchorId` — used only by the realtime pipeline to join the RTC room; the control plane uses it only as `RtcInfo.SubUserId`

> **Important**
> - It must return a non-empty string; otherwise the request fails with `SIGNATURE_INVALID`.
> - Return a **short-lived** signature (5–10 minutes recommended) and rotate it before expiry.
> - The call is **synchronous** and keep-alive fires every 10 seconds; cache the signature on your
>   side and do not start network requests inside the callback.

```js
const sigCache = new Map()

const options = new TCloudEffectOptions({
  rtcInfo: new TCloudEffectRtcInfo({
    appId: '1400000000',
    roomId: 'room_123',
    anchorId: 'push_room_123',
    effectUserId: 'ai_room_123_a1b2',
    userSigProvider: (userId) => sigCache.get(userId) ?? '',
  }),
  imageUrl: 'https://example.com/ref.png',
  editingType: TCloudEffectEditingType.VIRTUAL_TRYON,
})

const client = TCloudEffect.createEffectClient(options)
```

### 3.4 `editingType` values

| Enum member | Code | Description |
|---|---|---|
| `TCloudEffectEditingType.STYLE_TRANSFER` | `1` | Style transfer |
| `TCloudEffectEditingType.VIRTUAL_TRYON` | `2` | Virtual try-on |
| `TCloudEffectEditingType.SUBJECT_REPLACEMENT` | `3` | Subject replacement |
| `TCloudEffectEditingType.BACKGROUND_REPLACEMENT` | `4` | Background replacement |
| `TCloudEffectEditingType.UNSPECIFIED` | `0` | API sentinel: invalid on create; means "keep current" in `updateEffect` |

### 3.5 `moderationLevel` values

| Enum member | Code | Description |
|---|---|---|
| `TCloudEffectModerationLevel.STRICT` | `0` | Strict moderation (default) |
| `TCloudEffectModerationLevel.OFF` | `1` | Moderation off |

**Note**: `OFF` may be adjusted to `STRICT` by the service; the moderation policy actually in
effect is decided by the service.

### 3.6 Return value

Returns the client synchronously; invalid parameters throw `TCloudEffectError`
(`INVALID_REQUEST`) synchronously, see section 7. The task is not live at that point. Live is
signaled by `setOnStateChangeListener` receiving `TCloudEffectTaskState.ACTIVE` (billing starts);
failures are reported through `setOnErrorListener` (ending before live is
`RESOURCE_UNAVAILABLE`; see section 7).

### 3.7 Example

```js
const options = new TCloudEffectOptions({
  rtcInfo: new TCloudEffectRtcInfo({
    appId: '1400000000',
    roomId: 'room_123',
    anchorId: 'push_room_123',
    effectUserId: 'ai_room_123_a1b2',
    userSigProvider: (userId) => sigCache.get(userId) ?? '',
  }),
  imageUrl: 'https://example.com/ref.png',
  editingType: TCloudEffectEditingType.VIRTUAL_TRYON,
  moderationLevel: TCloudEffectModerationLevel.STRICT,
})

const client = TCloudEffect.createEffectClient(options)

// Set listeners/logging first, then start
client.setOnErrorListener((message, error) => console.error('[effect]', message, error.getCode()))
client.setOnStateChangeListener((state) => {
  if (state === TCloudEffectTaskState.ACTIVE) { /* live = billing starts */ }
})
client.start()
```

---

## 4. The `TCloudEffectClient` object

### 4.1 Listeners, logging, and start

Listeners and logging are set on the client; call `start()` after setting them:

| Method | Description |
|---|---|
| `setOnErrorListener(fn)` | Reports errors from both the creation and running phases; `fn(message, error)`, where `error` is a `TCloudEffectError` |
| `setOnStateChangeListener(fn)` | State listener; `fn(state)`, new state only. `TCloudEffectTaskState.ACTIVE` means the task is live and billing has started |
| `setLogger(fn)` | Diagnostic logs; `fn(message)` |
| `start()` | Starts stream creation; idempotent |

> Each log entry is a single line of text; the task id appears only on the `Task created: taskId=…` line, and other lines carry no prefix.

### 4.2 Read-only properties / getters

| Property / method | Type | Description |
|---|---|---|
| `taskId` / `getTaskId()` | string | Task identifier. An opaque string, meant for pass-through and troubleshooting. Populated once the Create response arrives |
| `effectUserId` / `getEffectUserId()` | string | Identity of the effect picture inside the room; subscribe to it to receive the picture |
| `remainingSeconds` / `getRemainingSeconds()` | number | Seconds remaining. It is `0` before the task goes live, which does **not** mean there is no limit |

> The current state and errors are obtained through the `setOnStateChangeListener` /
> `setOnErrorListener` callbacks. If you need to display them, keep the latest value in the callback.

### 4.3 `updateEffect(imageUrl, editingType)`

Switches the reference image and the effect type. Both travel in the same call; either one may
be omitted.

**Parameters**

| Parameter | Type | Required | Description |
|---|---|---|---|
| `imageUrl` | string | No | New reference image URL, same requirements as 3.2. Omit to keep the current image |
| `editingType` | TCloudEffectEditingType | No | New editing scenario, same values as 3.4. Omit or pass `UNSPECIFIED` to keep the current one |

> The object form `client.updateEffect({ imageUrl, editingType })` is also supported.

**Return value**

| Value | Description |
|---|---|
| `ACCEPTED` | The request was sent. It does not mean the switch has taken effect |
| `NOT_READY` | The task is not in the `TCloudEffectTaskState.ACTIVE` state. Queue and retry |
| `REJECTED` | Local validation failed (reference image or effect type is invalid) |
| `RELEASED` | The task has ended or is in a terminal state |

> **Important**
> `ACCEPTED` only means the request was accepted. The switch result is not reported through a
> separate callback; failures are reported through `setOnErrorListener`. Do not resend just
> because no receipt arrived — that triggers the switch twice. The switch has taken effect when
> the picture changes.

**Example**

```js
const result = client.updateEffect('https://example.com/ref2.png')
if (result === TCloudEffectUpdateResult.NOT_READY) {
  // not live yet or already ended — retry later
}
```

### 4.4 `stop()`

Sends the stop request and stops billing. Idempotent, with no return value. Completion is
observable through `setOnStateChangeListener` receiving `TCloudEffectTaskState.ENDED`.

```js
client.stop()
```

**Note**: `stop()` returns immediately, meaning the end request was sent. If it does not reach
the service, the service ends the task and stops billing after the keep-alive timeout.

---

## 5. Task states

### 5.1 Client-side state (`setOnStateChangeListener`)

| Enum member | Code | Description |
|---|---|---|
| `TCloudEffectTaskState.IDLE` | `0` | Not started |
| `TCloudEffectTaskState.CREATING` | `1` | Creating the task |
| `TCloudEffectTaskState.INITIALIZING` | `2` | Created, initializing, not live yet |
| `TCloudEffectTaskState.ACTIVE` | `3` | Live and billing |
| `TCloudEffectTaskState.ENDING` | `4` | Ending |
| `TCloudEffectTaskState.ENDED` | `5` | Ended |
| `TCloudEffectTaskState.FAILED` | `6` | Failed; the reason is in the `error` passed to `setOnErrorListener` |

**Note**: `TCloudEffectTaskState.ACTIVE` means the task is live and billing (billing happens in
this state alone), not that the effect picture has been rendered successfully. A task may reach
`ENDED` because the per-session limit was reached (currently **5 minutes** by default) or the
keep-alive timed out. Create a new task to continue. For the string form in logs, use
`TCloudEffectTaskStateName(state)`.

---

## 6. The `setOnErrorListener` callback

Errors from both the creation and running phases are reported through this callback.

```js
client.setOnErrorListener((message, error) => {
  console.error(message, error.code, error.retryable)
})
```

| Parameter | Type | Description |
|---|---|---|
| `message` | string | Error description, safe to write into a log |
| `error.code` / `error.getCode()` | TCloudEffectErrorCode (numeric) | Error code, see section 7 |
| `error.isRetryable()` / `error.retryable` | boolean | Whether retrying is advised |
| `error.getDetail()` / `error.detail` | string | Raw error information for troubleshooting. Do not show it to end users |
| `error.getMessage()` | string | Same description as `message` |

**Note**: a failed effect switch and an abnormal task end are both asynchronous events, and are
likewise reported through this callback.

---

**How `TCloudEffectError` and `TCloudEffectErrorCode` relate**: `TCloudEffectError` is the
**error object**, passed as the second argument to `setOnErrorListener`.
`TCloudEffectErrorCode` is the **error-code enum**, obtained from `error.code` and used to
determine the specific cause.

## 7. Error codes

| Error code | Value | Description | Suggested action |
|---|---|---|---|
| `INVALID_REQUEST` | `2` | Invalid parameters: missing required field, wrong format, unsupported `editingType`, or an invalid reference image URL | Fix the parameters; do not retry the same request |
| `SIGNATURE_INVALID` | `1` | Authentication failed: the userSig is invalid or expired, or the request timestamp deviates too far from the service | Check that `userSigProvider` returns a valid signature for the **host** identity and is not empty; check the system clock of the runtime environment |
| `CONCURRENCY_LIMIT` | `3` | The concurrency limit has been reached | End some tasks, then retry |
| `SESSION_NOT_FOUND` | `5` | The task does not exist; it may have ended or been reclaimed | Create a new task |
| `RESOURCE_UNAVAILABLE` | `4` | The effect resource is temporarily unavailable, or the task ended before going live | Retry later / create a new task |
| `SERVICE_UNAVAILABLE` | `0` | The service is temporarily unavailable. Every unrecognized error falls back to this code | Retry later |
| `CAMERA_PERMISSION_DENIED` | `6` | Camera or microphone permission was denied by the user | Guide the user to grant permission, then retry |
| `MEDIA_ERROR` | `7` | A device is missing, busy, or failed to capture | Check the device, then retry |

**Note**: the table lists the error codes this version may produce. Unrecognized errors are
reported as `SERVICE_UNAVAILABLE`.

---

## 8. Exports

| Export | Type | Description |
|---|---|---|
| `TCloudEffect` | class | Entry class (`TCloudEffect.createEffectClient(options)`), see section 3 |
| `TCloudEffectOptions` | class | Creation options, see 3.2 |
| `TCloudEffectRtcInfo` | class | Room and identity info, see 3.3 |
| `TCloudEffectClient` | class | Client, see section 4 |
| `TCloudEffectUpdateResult` | enum | Return values of `updateEffect` (numeric), see 4.3 |
| `TCloudEffectError` | class | Error object (`getCode()` / `getMessage()` / `getDetail()` / `isRetryable()`), see sections 6 and 7 |
| `TCloudEffectErrorCode` | enum | Error code enum (numeric), see section 7 |
| `TCloudEffectTaskState` | enum | Client-side task state enum (numeric), see 5.1 |
| `TCloudEffectEditingType` | enum | Editing scenario enum (numeric), see 3.4 |
| `TCloudEffectModerationLevel` | enum | Content moderation level enum (numeric), see 3.5 |
| `TCloudEffectRegion` | enum | Service region enum (numeric), see 3.2 |
| `TCloudEffectTaskStateName` | function | State code → state name (for logs) |
| `TCloudEffectEditingTypeName` | function | Editing scenario code → scenario name |
| `TCloudEffectModerationLevelName` | function | Moderation level code → level name |
| `TCloudEffectRegionName` | function | Service region code → region name |
| `TCloudEffectUpdateResultName` | function | Update result code → name |
| `TCloudEffectErrorCodeName` | function | Error code → name |
| `TCloudEffectRealtime` | class | Realtime entry class (`TCloudEffectRealtime.createRealtimeClient(options)`), see section 9 |
| `TCloudEffectRealtimeOptions` | class | Realtime creation options, see 9.2 |
| `TCloudEffectRealtimeClient` | class | Realtime client, see 9.3 |
| `TCloudEffectRealtimeState` | enum | Realtime state enum (numeric), see 9.4 |
| `TCloudEffectRealtimeStateName` | function | Realtime state code → name |

---

## 9. Realtime — `TCloudEffectRealtime.createRealtimeClient(options)`

### 9.1 Description

Realtime is the high-level entry point: you provide a camera + microphone, and the SDK internally
joins the room, publishes, creates the effect task, subscribes to the effect picture, and renders the
AI-processed **video + audio** into the container you provide. You do not need to touch RTC directly.

Realtime internally reuses the **control plane** (`TCloudEffect.createEffectClient`, sections 3–7); the two
share the same room identities and reference-image concepts. The only difference is that realtime also
brings the media plane into the SDK.

### 9.2 `TCloudEffectRealtimeOptions`

Same fields as the control-plane `TCloudEffectOptions`, plus three realtime-only fields:

| Method | Description |
|---|---|
| `setRtcInfo(rtcInfo)` | Room and identity info (`TCloudEffectRtcInfo`), see 3.3 |
| `setImageUrl(url)` | Reference image (public http(s) URL) |
| `setEditingType(type)` | Editing scenario, see 3.4 |
| `setModerationLevel(level)` | Moderation level, see 3.5 |
| `setRegion(region)` | Service region, see 3.2 |
| `setVideoContainer(container)` | **Container for the AI result** (element or its id); same meaning as `ViewGroup` on Android and `UIView` on iOS |
| `setCameraContainer(container)` | Local camera preview container; when omitted, capture still runs but no preview is shown |
| `setTrtcSdk(module)` | Inject the TRTC module (default export) |

> ⚠️ `setTrtcSdk` takes the TRTC SDK **module** — the default export of `import TRTC from 'trtc-sdk-v5'`,
> or the object on `window.TRTC` loaded via a `<script>` tag — **not** the engine instance returned by
> `TRTC.create()`. When omitted, the SDK reads `window.TRTC`.

### 9.3 The `TCloudEffectRealtimeClient` object

As with `TCloudEffectClient`: `setOn*Listener` / `setLogger` return the client itself, and `getXxx()` reads state.

> **Synchronous, state-driven**: `createCameraInput` and `start` both **return the client synchronously** —
> no Promise, no ready callback. Success is observed through `setOnStateChangeListener`
> (`CAPTURING` / `LIVE`); failures go only through `setOnErrorListener`.
> `createCameraInput(profile).start()` can be chained because `start` waits for capture to finish.
> Misuse such as an invalid `profile`, `start` without capture, or a repeated `start` is also reported
> as `onError(INVALID_REQUEST)` and never throws.

| Method / property | Description |
|---|---|
| `createCameraInput(profile)` | Captures the local camera + microphone and previews into `cameraContainer`; returns the client. Success → `CAPTURING`; failure → `onError` |
| `createExternalInput({ videoTrack, audioTrack })` | Captures from **external** video/audio tracks (no camera/microphone); `videoTrack` required, `audioTrack` optional; also returns the client |
| `start()` | Runs the whole pipeline: join → publish → create task → subscribe; returns the client and reports `LIVE` through the state listener |
| `getResultStream()` | **Web-only advanced capability**: returns the AI-processed video + audio stream (`MediaStream`), after `LIVE` |
| `setResultStreamListener(fn)` | Result-stream listener: called once with a `MediaStream` when available; **the SDK stops auto-rendering into `videoContainer`** |
| `stop()` | Ends the pipeline and stops billing (idempotent) |
| `setOnStateChangeListener(fn)` | Receives realtime state changes, see 9.4 |
| `setOnErrorListener(fn)` | Sole error channel, see section 6 |
| `setLogger(fn)` | Sets diagnostic logging |
| `getState()` / `state` | Current realtime state (numeric enum), see 9.4 |
| `getEffectUserId()` | Identity of the effect picture in the room (debugging) |

> **The result audio is not played locally by default**: after subscribing, the SDK sets the remote
> volume to 0 so the host does not hear their own delayed voice (echo). The audio track returned by
> `getResultStream()` stays available for forwarding or recording.
>
> **Rendering is either/or**: without `setResultStreamListener`, the SDK auto-renders the result
> stream into `videoContainer`; after setting it, **auto-rendering stops** and the caller renders or
> re-publishes the `MediaStream` from the callback (TRTC's custom rendering replaces the built-in
> renderer; the native SDKs have the same constraint). `getResultStream()` remains available, and
> the listener fires once per session.

`profile` should be a `TCloudEffectVideoProfile` (the same type name on all three platforms) with
`width` / `height` / `frameRate` / `bitrate` (kbps); a plain object with the same fields is also
accepted. An invalid `profile` is reported as `INVALID_REQUEST` through `setOnErrorListener` and
does not throw. A capture failure before `start()` leaves the state at `IDLE` and can be retried;
a capture failure after `start()` moves the state to `FAILED`.

`createExternalInput({ videoTrack, audioTrack })` is for scenarios where you do **not** open the
camera or microphone: you supply your own tracks (canvas, screen share, file, custom capture, etc.).
`videoTrack` must be a `MediaStreamTrack` with `kind === 'video'` in the live state; `audioTrack` is
optional. Tracks are **borrowed**: the SDK does not stop your original tracks, so keep them alive for
the session.

### 9.4 Realtime state — `TCloudEffectRealtimeState`

`setOnStateChangeListener` receives numeric enums; `TCloudEffectRealtimeStateName(state)` returns the name:

| State | Value | Description |
|---|---|---|
| `IDLE` | `0` | Not started |
| `CAPTURING` | `1` | Local picture captured (preview) |
| `CONNECTING` | `2` | Joining the room and publishing |
| `CREATING` | `3` | Creating the effect task |
| `LIVE` | `4` | Live and subscribed (**billing starts**) |
| `ENDING` | `5` | Stopping |
| `ENDED` | `6` | Ended |
| `FAILED` | `7` | Failed |

### 9.5 Error codes

Realtime adds two media-related error codes on top of the control-plane codes (section 7):

| Error code | Value | Description |
|---|---|---|
| `CAMERA_PERMISSION_DENIED` | `6` | Camera or microphone permission was denied by the user |
| `MEDIA_ERROR` | `7` | A device is missing, busy, or failed to capture |

### 9.6 Example

```js
import {
  TCloudEffectRealtime,
  TCloudEffectRealtimeOptions,
  TCloudEffectRtcInfo,
  TCloudEffectRealtimeState,
  TCloudEffectVideoProfile,
  TCloudEffectEditingType,
} from 'tcloud-effect-web'

const rt = TCloudEffectRealtime.createRealtimeClient(new TCloudEffectRealtimeOptions({
  rtcInfo: new TCloudEffectRtcInfo({
    appId,
    roomId,
    anchorId,
    effectUserId,
    userSigProvider: (userId) => sigCache.get(userId) ?? '',
  }),
  imageUrl,
  editingType: TCloudEffectEditingType.VIRTUAL_TRYON,
  videoContainer: '#stage',      // the AI result is rendered here
  cameraContainer: '#preview',   // local preview (optional)
  trtcSdk: TRTC,                 // inject the TRTC module; omitted → window.TRTC
}))

rt.setOnErrorListener((message, error) =>
  console.error('[realtime]', message, TCloudEffectErrorCodeName(error.code)))
rt.setOnStateChangeListener((state) => {
  if (state === TCloudEffectRealtimeState.LIVE) {
    // Live (billing starts); the AI result is already rendered into videoContainer
  }
})

// Chained: capture first, then the SDK joins → publishes → creates the task → subscribes
rt.createCameraInput(new TCloudEffectVideoProfile({
  width: 1280, height: 720, frameRate: 24, bitrate: 1600,
})).start()

// Stop
rt.stop()
```

---

## 10. Changelog

| Date | Version | Notes |
|---|---|---|
| 2026-11-26 | 1.4.1 | Docs: added the "Integration Modes and the Two Links" section, clarifying the responsibilities and hand-off between the control plane and the realtime link, with sequence diagrams for Mode A / Mode B. No interface or behavior changes. |
| 2026-11-20 | 1.4.0 | Added the realtime entry `TCloudEffectRealtime`: RTC built in, input camera + microphone to render the AI-processed video + audio into `videoContainer`; the result audio is not played locally by default (volume set to 0 to avoid echo); capture and start return the client synchronously (observe state, errors via the listener); added `TCloudEffectVideoProfile` and error codes `CAMERA_PERMISSION_DENIED` / `MEDIA_ERROR`; **breaking change**: removed the static `anchorUserSig` / `effectUserSig` fields and setters — a short-lived signature must now be supplied through `userSigProvider`; control-plane envelope auth now uses `effectUserId` (host signatures no longer leave the client); added result-stream listener `setResultStreamListener` (video/audio; disables auto-rendering) |
| 2026-11-17 | 1.3.0 | Diagnostics: task logs carry a `[taskId=…]` prefix; failure logs include the error code and RequestId; `setLogger` now receives task-layer logs as well. |
| 2026-11-10 | 1.2.0-beta | Beta release: create, switch and end effect tasks, with unified state, error-code and update-result enums. |
| 2026-10-22 | 1.1.0 | Added `rtcInfo.userSigProvider` for fetching a userSig per request when its lifetime may be shorter than a session; error codes are consistent with section 7 |
| 2026-10-20 | 1.0.0 | First release |
