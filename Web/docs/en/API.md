# Real-Time Editing Web SDK · API Reference

> **Last updated**: 2026-12-30　　**SDK version**: 1.6.0　　**Platform**: Web (browser)

This document describes the public interfaces, parameters, return values, states, and error
codes of the Real-Time Editing Web SDK. The integration flow and best practices are in the
**Integration Guide** (`Integration.md`).

---

## 1. Interface summary

The SDK offers two entry points: **SDK real-time link** (high-level, RTC built in, recommended) and **existing TRTC room** (low-level, you bring your own RTC).

| Interface / object | Description |
|---|---|
| `TCloudEffectRealtime.createRealtimeClient(options)` | **SDK real-time link**: input camera + microphone; the AI-processed video + audio is rendered into `videoContainer` (see section 9) |
| `TCloudEffect.createEffectClient(options)` | **Existing TRTC room**: creates an effect task and returns the task client (see section 3) |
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
| `prompt` | string | **Exactly one of** `prompt` / `editingType`. Natural-language description of the target effect; non-empty, at most 4096 characters, see 3.4 |
| `editingType` | `TCloudEffectEditingType` | **Exactly one of** `prompt` / `editingType`. Editing scenario, see 3.4. Leave it unset when using `prompt` |
| `imageUrls` | string[] | Optional. Reference images: at most 2 for VU V2 and at most 1 for VU V1 / XX models; each a publicly reachable `http(s)` image URL. Mutually exclusive with `imageUrl` |
| `imageUrl` | string | Optional. Legacy single reference image; do not set it together with `imageUrls` |
| `enhancePrompt` | boolean | Optional. Prompt enhancement, default decided by the service (on). **Applies to the `prompt` path only** |
| `model` | `TCloudEffectModel` | Optional. Backend model, see 3.5; defaults to `EDITING_VU_V2` when unset; must not be the legacy model |
| `resolution` | `TCloudEffectResolution` | Optional. Output resolution, see 3.6; unset lets the service decide (720p) |
| `moderationLevel` | `TCloudEffectModerationLevel` | Optional. Content moderation level, see 3.7. Defaults to `STRICT` |
| `region` | `TCloudEffectRegion` | Optional. Service region. Defaults to `CN`; overseas services must explicitly set `GLOBAL` |

These properties can be passed in the constructor (see the example in 3.9), or set one by one
with the matching setters (`setRtcInfo` / `setPrompt` / `setEditingType` / `setImageUrls` /
`setImageUrl` / `setEnhancePrompt` / `setModel` / `setResolution` / `setModerationLevel` /
`setRegion`). Every setter returns the options object, so calls can be chained.

> **Mutual exclusion**: set exactly one of `prompt` / `editingType`; `imageUrl` and
> `imageUrls` cannot be set together. The default model is `EDITING_VU_V2`, so `prompt` can be used directly; only explicit `EDITING_VU_V1` rejects `prompt`.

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
- `anchorId` — used only by the SDK real-time link to join the RTC room; task management uses it only as `RtcInfo.SubUserId`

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

### 3.4 Editing requirement: `prompt` or `editingType`

Creation must provide exactly one editing requirement; an update may provide at most one, and
omitting both reuses the last applied requirement.

- `prompt`: a full natural-language description of the target effect;
- `editingType`: a preset scenario; the server fills in its built-in prompt.

At creation, setting both or neither fails locally with `INVALID_REQUEST`.

**`editingType` values**

| Enum member | Code | Description |
|---|---|---|
| `TCloudEffectEditingType.STYLE_TRANSFER` | `1` | Style rendering |
| `TCloudEffectEditingType.VIRTUAL_TRYON` | `2` | Virtual try-on |
| `TCloudEffectEditingType.SUBJECT_REPLACEMENT` | `3` | Subject replacement |
| `TCloudEffectEditingType.BACKGROUND_REPLACEMENT` | `4` | Background replacement |

> Leaving `editingType` unset (`null` / `undefined`) means "use `prompt`" at creation and
> "keep the current one" in `updateEffect`.

**`prompt` rules**

- Non-empty string, at most 4096 characters;
- The default model is `EDITING_VU_V2` and supports `prompt`; only explicit `EDITING_VU_V1` is rejected locally (see 3.5);
- `enhancePrompt` applies to the `prompt` path only; with `editingType` the server decides.

### 3.5 `model` values

Defaults to VU V2; may also be specified explicitly; optional with `editingType`.

| Enum member | Code | Wire value | Description |
|---|---|---|---|
| `TCloudEffectModel.EDITING_VU_V1` | `1` | `editing_vu_v1` | Legacy model; does not support `prompt` |
| `TCloudEffectModel.EDITING_VU_V2` | `2` | `editing_vu_v2` | Supports `prompt` |
| `TCloudEffectModel.EDITING_XX_2_2` | `3` | `editing_xx_2_2` | XX model; supports `prompt`, 1 reference image only |

> When `model` is unset (`null` / `undefined`), the SDK uses `EDITING_VU_V2` and sends
> `Model=editing_vu_v2` in the request. Only an explicit `EDITING_VU_V1` rejects `prompt`
> (rejected locally). Future models also support `prompt`.
>
> ⚠️ An explicit `EDITING_VU_V1` supports **1** reference image only; `EDITING_VU_V2` supports
> **0~2** images; `EDITING_XX_2_2` supports **1** reference image only.
>
> The XX models use the same interaction flow as the other models (same state
> callbacks, heartbeat and stop); only the reference image count and the output resolution format differ.
> **The XX model has no prompt enhancement**: with these models, `enhancePrompt` (including in
> `updateEffect`) is ignored and no enhancement field is sent.
>
> On VU V1, `updateEffect` supports at most 1 reference image, and `prompt` is rejected locally; clearing the reference image via the update call is not supported on VU V1.

### 3.6 `resolution` values

| Enum member | Code | Wire value | Description |
|---|---|---|---|
| `TCloudEffectResolution.R720_1280` | `3` | `720x1280` | portrait 720p |
| `TCloudEffectResolution.R1280_720` | `4` | `1280x720` | landscape 720p |
| `TCloudEffectResolution.R1080_1920` | `5` | `1080x1920` | portrait 1080p |
| `TCloudEffectResolution.R1920_1080` | `6` | `1920x1080` | landscape 1080p |
| `TCloudEffectResolution.P720` (deprecated) | `1` | `720p` | legacy value |
| `TCloudEffectResolution.P1080` (deprecated) | `2` | `1080p` | legacy value |

> Leaving `resolution` unset (`null` / `undefined`) means the field is not sent; the server
> decides (720p default).
>
> The new values map identically in `TCloudEffectClient` and `TCloudEffectRealtimeClient`: VU models
> fold them to `720p` / `1080p`; the XX model sends `720x1280` / `1280x720` as-is and maps
> `1080x1920` → `1088x1920`, `1920x1080` → `1920x1088`.
> The legacy `P720` / `P1080` values are deprecated but keep their previous behavior:
> Realtime derives the pixel pair from the capture orientation, while control-plane usage
> is treated as landscape.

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
  prompt: 'Turn the background into a snowy mountain, keep the person and motion',
  model: TCloudEffectModel.EDITING_VU_V2,       // required when using prompt
  imageUrls: ['https://example.com/ref-1.png'], // optional, 0~2 images
  enhancePrompt: true,                                // optional
  resolution: TCloudEffectResolution.R1080_1920, // optional
  moderationLevel: TCloudEffectModerationLevel.STRICT,
})

// Option 2: preset scenario (legacy call still works)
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

Updates the editing effect and/or reference images.

**Object form (recommended)**

```js
client.updateEffect({
  prompt: 'Add cyberpunk neon lighting while keeping the person and motion',
  imageUrls: ['https://example.com/ref-2.png'],
  enhancePrompt: true,
})
```

| Field | Type | Required | Description |
|---|---|---|---|
| `prompt` | string | Exactly one of `prompt` / `editingType` | New full editing requirement; non-empty, at most 4096 characters |
| `editingType` | `TCloudEffectEditingType` | Exactly one of `prompt` / `editingType` | New preset scenario, same values as 3.4 |
| `imageUrls` | string[] | No | New reference images, at most 2. **Omit = use no reference image for this update (clear)**; `[]` also clears; an array replaces |
| `enhancePrompt` | boolean | No | Applies to the `prompt` path only |

Rules:

- Set at most one of `prompt` / `editingType`;
- If neither is set, the last applied editing requirement is reused (legacy compatibility);
- Omitting `imageUrls` **clears** the reference image — this differs from the old
  "omit = keep the current image" behavior;
- The update call does not carry `model`; the model is fixed when the task is created.

**Positional form (legacy compatibility)**

```js
client.updateEffect(imageUrl, editingType)
```

| Parameter | Type | Required | Description |
|---|---|---|---|
| `imageUrl` | string | No | New single reference image; empty omits the field (the server clears it) |
| `editingType` | `TCloudEffectEditingType` | No | New preset scenario; omit or pass `null` to keep the current one |

**Return value**

| Value | Description |
|---|---|
| `ACCEPTED` | The request was sent. It does not mean the switch has taken effect |
| `NOT_READY` | The task is not in the `TCloudEffectTaskState.ACTIVE` state. Queue and retry |
| `REJECTED` | Local validation failed (editing requirement or reference image is invalid) |
| `RELEASED` | The task has ended or is in a terminal state |

> **Important**
> `ACCEPTED` only means the request was accepted. The switch result is not reported through a
> separate callback; failures are reported through `setOnErrorListener`. Do not resend just
> because no receipt arrived — that triggers the switch twice. The switch has taken effect when
> the picture changes.

**Example**

```js
const result = client.updateEffect({
  prompt: 'Add cyberpunk neon lighting while keeping the person and motion',
})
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

## 9. Realtime — `TCloudEffectRealtime.createRealtimeClient(options)`

### 9.1 Description

SDK real-time link is the high-level entry point: you provide a camera + microphone, and the SDK internally
joins the room, publishes, creates the effect task, subscribes to the effect picture, and renders the
AI-processed **video + audio** into the container you provide. You do not need to touch RTC directly.

SDK real-time link internally reuses **task management** (`TCloudEffect.createEffectClient`, sections 3–7); the two
share the same room identities and reference-image concepts. The only difference is that realtime also
brings the audio/video link into the SDK.

### 9.2 `TCloudEffectRealtimeOptions`

Same fields as task management's `TCloudEffectOptions`, plus three realtime-only fields:

| Method | Description |
|---|---|
| `setRtcInfo(rtcInfo)` | Room and identity info (`TCloudEffectRtcInfo`), see 3.3 |
| `setImageUrl(url)` | Legacy single reference image |
| `setImageUrls(urls)` | Reference image array (0~2) |
| `setPrompt(prompt)` | Prompt; exactly one of prompt / editingType, see 3.4 |
| `setEditingType(type)` | Preset scenario; exactly one of prompt / editingType, see 3.4 |
| `setEnhancePrompt(enabled)` | Prompt enhancement (applies to the prompt path only) |
| `setModel(model)` | Backend model; required when using prompt, see 3.5 |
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
| `LIVE` | `4` | Live and subscribed (**billing starts**) |
| `ENDING` | `5` | Stopping |
| `ENDED` | `6` | Ended |
| `FAILED` | `7` | Failed |

### 9.5 Error codes

SDK real-time link adds two media-related error codes on top of the task-management error codes (section 7):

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
| 2026-12-30 | 1.6.0 | Added the XX model `editing_xx_2_2` (enum value `3`): supports `prompt` and preset scenarios, 1 reference image only, no prompt enhancement; output resolution is sent as WxH pixel pairs in the orientation of the captured picture (720p → `1280x720` / `720x1280`, 1080p → `1920x1088` / `1088x1920`); the prompt length limit is now 4096 characters (4K).; added explicit orientation resolutions to `TCloudEffectResolution`: `720x1280` (portrait 720p), `1280x720` (landscape 720p), `1080x1920` (portrait 1080p), and `1920x1080` (landscape 1080p); `TCloudEffectClient` and `TCloudEffectRealtimeClient` map explicit values consistently (VU models fold them to `720p` / `1080p`; the XX model sends the matching pixel pair, with the 1080 tier aligned to `1088x1920` / `1920x1088`); the legacy `P720` / `P1080` values are deprecated but keep their existing behavior. |
| 2026-12-14 | 1.5.0 | Added prompt-based editing: `prompt`, `imageUrls` (0~2), `enhancePrompt`, `model`, `resolution`, mutually exclusive with `editingType`; reference images accept http(s) URLs only (removed `ssupload:`); `updateEffect` accepts an options object, and omitting `imageUrls` clears the reference image; the SDK default model is now `editing_vu_v2` (used when `model` is unset; explicit `EDITING_VU_V1` keeps legacy behavior). |
| 2026-11-26 | 1.4.1 | Docs: added the "Integration Modes and the Two Links" section, clarifying the responsibilities and hand-off between the control plane and the realtime link, with sequence diagrams for Mode A / Mode B. No interface or behavior changes. |
| 2026-11-20 | 1.4.0 | Added the realtime entry `TCloudEffectRealtime`: RTC built in, input camera + microphone to render the AI-processed video + audio into `videoContainer`; the result audio is not played locally by default (volume set to 0 to avoid echo); capture and start return the client synchronously (observe state, errors via the listener); added `TCloudEffectVideoProfile` and error codes `CAMERA_PERMISSION_DENIED` / `MEDIA_ERROR`; **breaking change**: removed the static `anchorUserSig` / `effectUserSig` fields and setters — a short-lived signature must now be supplied through `userSigProvider`; control-plane envelope auth now uses `effectUserId` (host signatures no longer leave the client); added result-stream listener `setResultStreamListener` (video/audio; disables auto-rendering) |
| 2026-11-17 | 1.3.0 | Diagnostics: task logs carry a `[taskId=…]` prefix; failure logs include the error code and RequestId; `setLogger` now receives task-layer logs as well. |
| 2026-11-10 | 1.2.0-beta | Beta release: create, switch and end effect tasks, with unified state, error-code and update-result enums. |
| 2026-10-22 | 1.1.0 | Added `rtcInfo.userSigProvider` for fetching a userSig per request when its lifetime may be shorter than a session; error codes are consistent with section 7 |
| 2026-10-20 | 1.0.0 | First release |
