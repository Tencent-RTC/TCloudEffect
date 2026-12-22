# Real-Time Editing Web SDK · API Reference

> **Last updated**: 2026-12-14　　**SDK version**: 1.5.0　　**Platform**: Web (browser)

This document describes the public interfaces, parameters, return values, states, and error
codes of the Real-Time Editing Web SDK. The integration flow and best practices are in the
**Integration Guide** (`Integration.md`).

---

## 1. Interface summary

The SDK offers two entry points: **built-in link integration** (high-level, RTC built in, recommended) and **self-built link integration** (low-level, you bring your own RTC).

| Interface / object | Description |
|---|---|
| `TCloudEffectRealtime.createRealtimeClient(options)` | **Built-in link integration**: input camera + microphone; the AI-processed video + audio is rendered into `videoContainer` (see section 9) |
| `TCloudEffect.createEffectClient(options)` | **Self-built link integration**: creates an effect task and returns the task client (see section 3) |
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
| `prompt` | string | Mutually exclusive with `editingType` (**pick one**). Natural-language description of the target effect; non-empty, up to 1000 characters, see 3.4 |
| `editingType` | `TCloudEffectEditingType` | Mutually exclusive with `prompt` (**pick one**). Editing scenario, see 3.4; leave it unset when using `prompt` |
| `imageUrls` | string[] | Optional. Reference image URLs: up to 2 on v2, up to 1 on v1; each must be a publicly reachable `http(s)` image URL. Mutually exclusive with `imageUrl` |
| `imageUrl` | string | Optional. Legacy single reference image; do not set it when `imageUrls` is set |
| `enhancePrompt` | boolean | Optional. Whether to enable prompt enhancement; the default is decided by the service (enabled). **Only takes effect on the `prompt` path** |
| `model` | `TCloudEffectModel` | `EDITING_VU_V2` | Defaults to `EDITING_VU_V2`; `prompt` is unsupported only when `EDITING_VU_V1` is set explicitly, see 3.5 |
| `resolution` | `TCloudEffectResolution` | Optional. Output resolution, see 3.6; when unset, the service decides (720p) |
| `moderationLevel` | `TCloudEffectModerationLevel` | Optional. Content moderation level, see 3.7. Defaults to `STRICT` |
| `region` | `TCloudEffectRegion` | Optional. Service region. Defaults to `CN`; overseas services must explicitly set `GLOBAL` |

These properties can be passed in the constructor (see the example in 3.9), or set one by one
with the matching setters (`setRtcInfo` / `setPrompt` / `setEditingType` / `setImageUrls` /
`setImageUrl` / `setEnhancePrompt` / `setModel` / `setResolution` / `setModerationLevel` /
`setRegion`). Every setter returns the options object, so calls can be chained.

> **Mutual exclusion**: exactly one of `prompt` and `editingType` must be set; `imageUrl` and `imageUrls` cannot be set at the same time.
> The default model is `EDITING_VU_V2`, which supports `prompt` directly; `prompt` is unsupported only when `EDITING_VU_V1` is set explicitly.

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
> `anchorId` and `effectUserId` must be different values. If they are equal, `createEffectClient` throws
> `INVALID_REQUEST` synchronously (creation fails: no task is created and nothing is billed). They must
> not be swapped either: a swap is not rejected at creation, but once the task goes live and billing
> starts, the backend automatically closes the session if no video uplink arrives within about 15
> seconds, and no effect picture is produced.

### 3.3.1 `userSigProvider`

Type: `(userId: string) => string`

Use it when the userSig is signed by your own server with a short lifetime. It is called once
**before every request** and receives the identity as `userId`:

- `effectUserId` — the authentication identity of every request envelope, and the effect identity used for `RtcInfo.Token` at task creation
- `anchorId` — used only by the built-in link to join the RTC room; task management uses it only as `RtcInfo.SubUserId`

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

### 3.4 Editing request: pick one of `prompt` and `editingType`

When creating, exactly one editing request must be provided. When updating, at most one may be
provided; omitting both keeps the last editing request that took effect.

- `prompt`: a natural-language description in which you fully describe the target effect;
- `editingType`: a preset scenario; the service applies its built-in prompt for that scenario.

Setting both — or neither — at creation throws `INVALID_REQUEST` locally.

**`editingType` values**

| Enum member | Code | Description |
|---|---|---|
| `TCloudEffectEditingType.STYLE_TRANSFER` | `1` | Style rendering |
| `TCloudEffectEditingType.VIRTUAL_TRYON` | `2` | Virtual outfit change |
| `TCloudEffectEditingType.SUBJECT_REPLACEMENT` | `3` | Character replacement |
| `TCloudEffectEditingType.BACKGROUND_REPLACEMENT` | `4` | Background replacement |

> When `editingType` is not set (`null` / `undefined`): on creation it means `prompt` is used
> instead; in `updateEffect` it means keep the current one.

**`prompt` rules**

- A non-empty string, up to 1000 characters;
- The default model is `EDITING_VU_V2`, which supports `prompt`; it is rejected locally only when
  `EDITING_VU_V1` is set explicitly (see 3.5);
- `enhancePrompt` only takes effect on the `prompt` path; with `editingType`, the service decides
  per scenario whether to enhance.

### 3.5 `model` values

When `model` is not set, `EDITING_VU_V2` is used by default; set `EDITING_VU_V1` explicitly only
when the legacy behavior is needed.

| Enum member | Code | Protocol value | Description |
|---|---|---|---|
| `TCloudEffectModel.EDITING_VU_V1` | `1` | `editing_vu_v1` | Legacy model; does not support `prompt` |
| `TCloudEffectModel.EDITING_VU_V2` | `2` | `editing_vu_v2` | Supports `prompt` |

> When `model` is not set (`null` / `undefined`), `EDITING_VU_V2` is used by default and the
> request sends `Model=editing_vu_v2`; only an explicit `EDITING_VU_V1` does not support `prompt`
> (rejected locally).
>
> ⚠️ `EDITING_VU_V1` (only when set explicitly) supports only **1** reference image;
> `EDITING_VU_V2` and later support **0–2**.
>
> On v1, `updateEffect` supports only 1 reference image and does not support `prompt` (rejected
> locally); the update call cannot clear reference images on v1.

### 3.6 `resolution` values

| Enum member | Code | Protocol value | Description |
|---|---|---|---|
| `TCloudEffectResolution.P720` | `1` | `720p` | 720p |
| `TCloudEffectResolution.P1080` | `2` | `1080p` | 1080p |

> When `resolution` is not set (`null` / `undefined`), the field is not sent and the service
> decides (720p by default).

### 3.7 `moderationLevel` values

| Enum member | Code | Description |
|---|---|---|
| `TCloudEffectModerationLevel.STRICT` | `0` | Strict moderation (default) |
| `TCloudEffectModerationLevel.OFF` | `1` | Moderation off |

**Note**: `OFF` may be adjusted to `STRICT` by the service; the moderation policy actually in
effect is decided by the service.

### 3.8 Return value

Returns the client synchronously; invalid parameters throw `TCloudEffectError`
(`INVALID_REQUEST`) synchronously, see section 7. The task is not live at that point. Live is
signaled by `setOnStateChangeListener` receiving `TCloudEffectTaskState.ACTIVE` (billing starts);
failures are reported through `setOnErrorListener` (ending before live is
`RESOURCE_UNAVAILABLE`; see section 7).

### 3.9 Example

```js
// Option 1: natural-language prompt (recommended)
const options = new TCloudEffectOptions({
  rtcInfo: new TCloudEffectRtcInfo({
    appId: '1400000000',
    roomId: 'room_123',
    anchorId: 'push_room_123',
    effectUserId: 'ai_room_123_a1b2',
    userSigProvider: (userId) => sigCache.get(userId) ?? '',
  }),
  prompt: 'Turn the background into snowy mountains while preserving human motion',
  model: TCloudEffectModel.EDITING_VU_V2,   // v2 by default; may also be set explicitly
  imageUrls: ['https://example.com/ref-1.png'], // optional, 0–2 images
  enhancePrompt: true,                              // optional
  resolution: TCloudEffectResolution.P1080,   // optional
  moderationLevel: TCloudEffectModerationLevel.STRICT,
})

// Option 2: preset scenario (older calls remain compatible)
const legacyOptions = new TCloudEffectOptions({
  rtcInfo,
  imageUrl: 'https://example.com/ref.png',
  editingType: TCloudEffectEditingType.VIRTUAL_TRYON,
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

### 4.3 `updateEffect(options)`

Changes the editing effect / reference images.

**Object form (recommended)**

```js
client.updateEffect({
  prompt: 'Add cyberpunk neon lighting while preserving human motion',
  imageUrls: ['https://example.com/ref-2.png'],
  enhancePrompt: true,
})
```

| Field | Type | Required | Description |
|---|---|---|---|
| `prompt` | string | Pick one with `editingType` | The new, complete editing request; non-empty, up to 1000 characters |
| `editingType` | `TCloudEffectEditingType` | Pick one with `prompt` | The new preset scenario, values as in 3.4 |
| `imageUrls` | string[] | No | The new reference images, up to 2. **Omitted = no reference image this time (cleared)**; `[]` also clears; an array replaces them |
| `enhancePrompt` | boolean | No | Only takes effect on the `prompt` path |

Rules:

- At most one of `prompt` and `editingType` may be set;
- When both are omitted, the last editing request that took effect is kept (compatible with older calls);
- Omitting `imageUrls` means **clearing the reference images**, unlike the legacy behavior where
  omitting kept the current image — take care;
- The update call does not take `model`; the model is fixed when the task is created.

**Positional form (compatible with older calls)**

```js
client.updateEffect(imageUrl, editingType)
```

| Parameter | Type | Required | Description |
|---|---|---|---|
| `imageUrl` | string | No | The new single reference image; an empty value sends no reference image (the service clears it) |
| `editingType` | `TCloudEffectEditingType` | No | The new preset scenario; omitted or `null` keeps the current value |

**Return value**

| Value | Description |
|---|---|
| `ACCEPTED` | The request was sent. It does not mean the switch has taken effect |
| `NOT_READY` | The task is not in the `TCloudEffectTaskState.ACTIVE` state. Queue and retry |
| `REJECTED` | Local validation failed (the editing request or reference images are invalid) |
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
| `TCloudEffectModel` | enum | Backend model enum (numeric), see 3.5 |
| `TCloudEffectResolution` | enum | Output resolution enum (numeric), see 3.6 |
| `TCloudEffectModerationLevel` | enum | Content moderation level enum (numeric), see 3.7 |
| `TCloudEffectRegion` | enum | Service region enum (numeric), see 3.2 |
| `TCloudEffectTaskStateName` | function | State code → state name (for logs) |
| `TCloudEffectEditingTypeName` | function | Editing scenario code → scenario name |
| `TCloudEffectModelName` | function | Model code → protocol value |
| `TCloudEffectResolutionName` | function | Resolution code → protocol value |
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

## 9. Built-in link integration— `TCloudEffectRealtime.createRealtimeClient(options)`

### 9.1 Description

Built-in link integration is the high-level entry point: you provide a camera + microphone, and the SDK internally
joins the room, publishes, creates the effect task, subscribes to the effect picture, and renders the
AI-processed **video + audio** into the container you provide. With this mode you do not need to integrate an RTC SDK yourself.

Built-in link integration internally reuses **task management** (`TCloudEffect.createEffectClient`, sections 3–7); the two
share the same room identities and reference-image concepts. The only difference is that built-in link integration also
brings the **audio/video link** into the SDK.

### 9.2 `TCloudEffectRealtimeOptions`

Same fields as task management's `TCloudEffectOptions`, plus three realtime-only fields:

| Method | Description |
|---|---|
| `setRtcInfo(rtcInfo)` | Room and identity info (`TCloudEffectRtcInfo`), see 3.3 |
| `setPrompt(prompt)` | Prompt; pick one with `setEditingType`, see 3.4 |
| `setEditingType(type)` | Preset scenario; pick one with `setPrompt`, see 3.4 |
| `setImageUrls(urls)` | Reference image array (0–2 images) |
| `setImageUrl(url)` | Legacy single reference image |
| `setEnhancePrompt(enabled)` | Prompt enhancement (only takes effect on the `prompt` path) |
| `setModel(model)` | Backend model; defaults to `EDITING_VU_V2` when unset; `prompt` is unsupported only with an explicit `EDITING_VU_V1`, see 3.5 |
| `setResolution(resolution)` | Output resolution, see 3.6 |
| `setModerationLevel(level)` | Moderation level, see 3.7 |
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
| `LIVE` | `4` | Task is live (**billing starts**); the result stream is subscribed in the background — a successful subscription does not change the state, and a timeout is reported as `MEDIA_ERROR` through the error callback |
| `ENDING` | `5` | Stopping |
| `ENDED` | `6` | Ended |
| `FAILED` | `7` | Failed |

### 9.5 Error codes

Built-in link integration adds two media-related error codes on top of the task-management error codes (section 7):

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
    // Live (billing starts); the result stream is subscribed in the background and rendered into videoContainer on success; a timeout goes to onError(MEDIA_ERROR)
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
