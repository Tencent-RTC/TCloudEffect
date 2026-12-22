# Real-Time Editing SDK for Android · API reference

> **Last updated**: 2026-12-14　　**SDK version**: 1.5.0　　**Platform**: Android (`minSdk 21`)

This document describes the public interfaces, parameters, return values, states, and error
codes of the SDK. For the integration flow and best practices, see `Integration.md`.

---

## 1. Interface summary

| Interface / object | Description |
|---|---|
| `TCloudEffectRealtime.createRealtimeClient(options)` | **Built-in link integration**: input camera + microphone; the AI-processed video + audio is rendered into `videoContainer` (see section 10) |
| `TCloudEffect.createEffectClient(options)` | **Self-built link integration**: creates the task only; RTC is yours |
| `client.start()` | Starts stream creation |
| `client.updateEffect(options)` / `client.updateEffect(imageUrl, editingType)` | Switches the editing requirement (prompt or scenario) and reference image |
| `client.stop()` | Sends the stop request and stops billing |
| Read-only properties of `TCloudEffectClient` | Task identifier, state, and billing information |
| `client.setOnStateChangeListener` | Receives task state changes |
| `client.setOnErrorListener` | Receives errors from both creation and runtime |

---

## 2. Importing

```java
import com.tencent.cloudeffect.TCloudEffect;
import com.tencent.cloudeffect.TCloudEffectClient;
import com.tencent.cloudeffect.TCloudEffectEditingType;
import com.tencent.cloudeffect.TCloudEffectModel;
import com.tencent.cloudeffect.TCloudEffectResolution;
import com.tencent.cloudeffect.TCloudEffectModerationLevel;
import com.tencent.cloudeffect.TCloudEffectOptions;
import com.tencent.cloudeffect.TCloudEffectOnErrorListener;
import com.tencent.cloudeffect.TCloudEffectOnStateChangeListener;
import com.tencent.cloudeffect.TCloudEffectLogger;
import com.tencent.cloudeffect.TCloudEffectRtcInfo;
import com.tencent.cloudeffect.TCloudEffectUserSigProvider;
import com.tencent.cloudeffect.TCloudEffectError;
import com.tencent.cloudeffect.TCloudEffectErrorCode;
import com.tencent.cloudeffect.TCloudEffectTaskState;
import com.tencent.cloudeffect.TCloudEffectUpdateOptions;
import com.tencent.cloudeffect.TCloudEffectUpdateResult;
```

---

## 3. `TCloudEffect.createEffectClient(options)`

### 3.1 Description

Creates an effect task and **returns an unstarted client synchronously** (returns `null` for
invalid parameters, without calling any listener).

Order:

1. `client.setOnStateChangeListener(...)` / `client.setOnErrorListener(...)` / `client.setLogger(...)` (optional)
2. `client.start()`

See 4.1 for these methods.

**Billing starts when the task is `ACTIVE`**; failures are reported through
`setOnErrorListener`. The returned client is used to query state, switch effects, and end the
task.

**Stream creation is asynchronous**: after `start()`, the service still initializes the
effect pipeline. During that time the task state is `INITIALIZING` (`getValue()` is
`initializing`), which is normal — do not call the create API again while it is in progress.

### 3.2 Parameters

| Parameter | Type | Required | Description |
|---|---|---|---|
| `rtcInfo` | `TCloudEffectRtcInfo` | Yes | Room and identity information, see 3.3 |
| `prompt` | String | **Exactly one of** `prompt` / `editingType` | Natural-language description of the target effect; non-empty, at most 1000 characters, see 3.5 |
| `editingType` | `TCloudEffectEditingType` | **Exactly one of** `prompt` / `editingType` | Editing scenario, see 3.5. Leave it unset (`null`) when using `prompt` |
| `imageUrls` | `List<String>` | No | Reference images, 0~2, each a publicly reachable `http(s)` image URL of at most 2048 characters. Mutually exclusive with `imageUrl` |
| `imageUrl` | String | No | Legacy single reference image; do not set it together with `imageUrls` |
| `enhancePrompt` | Boolean | No | Prompt enhancement, default decided by the service (on). **Applies to the `prompt` path only** |
| `model` | `TCloudEffectModel` | `EDITING_VU_V2` | Defaults to `EDITING_VU_V2`; only explicit `EDITING_VU_V1` cannot be used with `prompt`, see 3.5.1 |
| `resolution` | `TCloudEffectResolution` | No | Output resolution, see 3.5.2; unset (`null`) lets the service decide (720p) |
| `moderationLevel` | `TCloudEffectModerationLevel` | No | Content moderation level, see 3.6; defaults to `STRICT` |
| `region` | `TCloudEffectRegion` | No | Service region. Defaults to `CN`; overseas services must explicitly set `GLOBAL` |

These properties can be set one by one with the no-arg constructor and the matching setters
(`setRtcInfo` / `setPrompt` / `setEditingType` / `setImageUrls` / `setImageUrl` /
`setEnhancePrompt` / `setModel` / `setResolution` / `setModerationLevel` / `setRegion`). Every
setter returns the options object, so calls can be chained.

> **Mutual exclusion**: at creation, set exactly one of `prompt` / `editingType`; `imageUrl` and
> `imageUrls` cannot be set together. The default model is `EDITING_VU_V2`, so `prompt` can be used directly; only explicit `EDITING_VU_V1` rejects `prompt`.

**Note**: the service endpoint is built into the SDK and needs no configuration; use `region`
to select the mainland China or global backend. Every request authenticates with the
application ID, the effect identity (reusing `effectUserId`), and its userSig passed in `rtcInfo`.

**`region` values**

| Enum | Value | Description |
|---|---|---|
| `TCloudEffectRegion.CN` | `0` | Mainland China (default) |
| `TCloudEffectRegion.GLOBAL` | `1` | Global |

### 3.3 `TCloudEffectRtcInfo`

| Field | Type | Required | Description |
|---|---|---|---|
| `appId` | String | Yes | The SDKAppID of your RTC application |
| `roomId` | String | Yes | Room ID. Must be a string |
| `anchorId` | String | Yes | Host identity — the identity you publish under. The service pulls this stream as its input |
| `effectUserId` | String | Yes | Identity of the effect picture inside the room. You choose it; subscribe to it to receive the picture |
| `userSigProvider` | `TCloudEffectUserSigProvider` | Yes | Fetches a userSig on demand, see 3.4 |

**Note**: `roomId`, `anchorId`, and `effectUserId` accept only letters, digits, underscore, and
hyphen, up to 32 characters. **Static userSig fields are no longer accepted**: a long-lived bearer
credential in client config means a leak impersonates the host. Supply short-lived signatures
through `userSigProvider` instead.

> **Important**
> `anchorId` and `effectUserId` must be different values: when they are equal, `createEffectClient`
> returns `null` (creation fails; no task, no billing). They must not be swapped either: a swapped
> pair is not rejected at creation, but the task goes live and billing starts, and if no video
> uplink arrives within about 15 seconds, the backend automatically closes the session and no
> effect picture arrives.

### 3.4 `TCloudEffectUserSigProvider`

```java
public interface TCloudEffectUserSigProvider {
    String getUserSig(String userId);
}
```

Use it when the userSig is signed by your own server with a short lifetime. It is called once
**before every request** and receives the identity as `userId`:

- `effectUserId` — the authentication identity of every request envelope, and the effect identity used for `RtcInfo.Token` at task creation
- `anchorId` — used only by the built-in link to join the RTC room; task management uses it only as `RtcInfo.SubUserId`

> **Important**
> - The implementation must be thread-safe: it is called on the SDK's internal thread, **not
>   the main thread**.
> - It must return a non-empty string; otherwise the request fails with `SIGNATURE_INVALID`.
> - Return a **short-lived** signature (5–10 minutes recommended), cached locally and refreshed
>   before expiry; do not start network requests inside the callback.
> - **Do not wait for `SIGNATURE_INVALID` before rotating the userSig.** Once it expires,
>   keep-alive requests fail and the service automatically ends the task and stops billing;
>   the only option then is to create a new task.

```java
private final Map<String, String> sigCache = new ConcurrentHashMap<>();

rtc.setUserSigProvider(sigCache::get);
```

### 3.5 Editing requirement: `prompt` or `editingType`

Creation must provide exactly one editing requirement; an update may provide at most one, and
omitting both reuses the last applied requirement.

- `prompt`: a full natural-language description of the target effect;
- `editingType`: a preset scenario; the server fills in its built-in prompt.

At creation, setting both or neither makes `TCloudEffect.createEffectClient` return `null`.

**`editingType` values**

| Enum member | Code | Description |
|---|---|---|
| `TCloudEffectEditingType.STYLE_TRANSFER` | `1` | Style rendering |
| `TCloudEffectEditingType.VIRTUAL_TRYON` | `2` | Virtual try-on |
| `TCloudEffectEditingType.SUBJECT_REPLACEMENT` | `3` | Subject replacement |
| `TCloudEffectEditingType.BACKGROUND_REPLACEMENT` | `4` | Background replacement |

> There is no `UNSPECIFIED` value. Leaving `editingType` unset (`null`) means "use `prompt`" at
> creation and "keep the current one" in `updateEffect`.

**`prompt` rules**

- Non-empty string, at most 1000 characters;
- The default model is `EDITING_VU_V2` and supports `prompt`; only explicit `EDITING_VU_V1` is rejected locally (see 3.5.1);
- `enhancePrompt` applies to the `prompt` path only; with `editingType` the server decides.

### 3.5.1 `model` values

Defaults to `EDITING_VU_V2` when unset; set `EDITING_VU_V1` explicitly only for legacy behavior.

| Enum member | Code | Wire value | Description |
|---|---|---|---|
| `TCloudEffectModel.EDITING_VU_V1` | `1` | `editing_vu_v1` | Legacy model; does not support `prompt` |
| `TCloudEffectModel.EDITING_VU_V2` | `2` | `editing_vu_v2` | Supports `prompt` |

> Leaving `model` unset (`null`) uses `EDITING_VU_V2` by default and sends `Model=editing_vu_v2`;
> only an explicit `EDITING_VU_V1` rejects `prompt` locally.
>
> ⚠️ `EDITING_VU_V1` (explicit only) supports **1** reference image only;
> `EDITING_VU_V2` and newer models support **0~2** images.
>
> On v1, `updateEffect` supports at most 1 reference image, and `prompt` is rejected locally; clearing the reference image via the update call is not supported on v1.

### 3.5.2 `resolution` values

| Enum member | Code | Wire value | Description |
|---|---|---|---|
| `TCloudEffectResolution.P720` | `1` | `720p` | 720p |
| `TCloudEffectResolution.P1080` | `2` | `1080p` | 1080p |

> Leaving `resolution` unset (`null`) means the field is not sent; the server decides (720p
> default).

### 3.6 `moderationLevel` values

| Enum member | Code | Description |
|---|---|---|
| `TCloudEffectModerationLevel.STRICT` | `0` | Strict moderation (default) |
| `TCloudEffectModerationLevel.OFF` | `1` | Moderation off |

**Note**: `OFF` may be adjusted to `STRICT` by the service; the moderation policy actually in
effect is decided by the service.

### 3.7 Example

```java
TCloudEffectRtcInfo rtc = new TCloudEffectRtcInfo(
        "1400000000", "room_123", "push_room_123", "ai_room_123_a1b2",
        userId -> sigCache.getOrDefault(userId, ""));

// Option 1: natural-language prompt (recommended)
TCloudEffectOptions options = new TCloudEffectOptions()
        .setRtcInfo(rtc)
        .setPrompt("Turn the background into a snowy mountain, keep the person and motion")
        .setModel(TCloudEffectModel.EDITING_VU_V2)   // default is v2; may also be set explicitly
        .setImageUrls(Collections.singletonList("https://example.com/ref-1.png")) // optional, 0~2
        .setEnhancePrompt(true)                       // optional
        .setResolution(TCloudEffectResolution.P1080)  // optional
        .setModerationLevel(TCloudEffectModerationLevel.STRICT);

// Option 2: preset scenario (legacy call still works)
TCloudEffectOptions legacyOptions = new TCloudEffectOptions(
        rtc, "https://example.com/ref.png",
        TCloudEffectEditingType.VIRTUAL_TRYON, TCloudEffectModerationLevel.STRICT);

// create only assembles; set listeners/logging first, then start
TCloudEffectClient client = TCloudEffect.createEffectClient(options);
client.setOnStateChangeListener(state -> {
    if (state == TCloudEffectTaskState.ACTIVE) { /* live = billing starts */ }
});
client.setOnErrorListener((message, error) -> Log.e("effect", message + " " + error.getCode()));
client.start();
```

---

## 4. The `TCloudEffectClient` object

### 4.1 Listeners, logging, and start

Listeners and logging are set on the client; call `start()` after setting them:

| Method | Description |
|---|---|
| `setOnStateChangeListener(TCloudEffectOnStateChangeListener)` | State listener; `ACTIVE` means live and billing has started. Set before `start()` |
| `setOnErrorListener(TCloudEffectOnErrorListener)` | Reports errors from both the creation and running phases. Set before `start()` |
| `setLogger(TCloudEffectLogger)` | Diagnostic logs. Set before `start()` |
| `start()` | Starts stream creation; idempotent |

> Each log entry is a single line of text. Once the task has been created, every line is prefixed with `[taskId=<id>]`, so the create / query / keep-alive / command entries of one task can be correlated and matched against server-side logs. Lines emitted before the task exists (for example validation hints) carry no prefix.

### 4.2 Read-only properties

| Method | Type | Description |
|---|---|---|
| `getTaskId()` | String | Task identifier, an opaque string used only for pass-through and troubleshooting |
| `getEffectUserId()` | String | Identity of the effect picture inside the room; subscribe to it to receive the picture |
| `getRemainingSeconds()` | long | Seconds remaining. It is `0` before the task goes live, which does **not** mean there is no limit |

> The current state and errors are obtained through the `setOnStateChangeListener` /
> `setOnErrorListener` callbacks. If you need to display them, keep the latest value in the callback.

### 4.3 `updateEffect(options)` / `updateEffect(imageUrl, editingType)`

Updates the editing effect and/or reference images.

**Object form (recommended)**

```java
TCloudEffectUpdateOptions opts = new TCloudEffectUpdateOptions()
        .setPrompt("Add cyberpunk neon lighting while keeping the person and motion")
        .setImageUrls(Collections.singletonList("https://example.com/ref-2.png"))
        .setEnhancePrompt(true);
client.updateEffect(opts);
```

| Field | Type | Required | Description |
|---|---|---|---|
| `prompt` | String | Exactly one of `prompt` / `editingType` | New full editing requirement; non-empty, at most 1000 characters |
| `editingType` | `TCloudEffectEditingType` | Exactly one of `prompt` / `editingType` | New preset scenario, same values as 3.5 |
| `imageUrls` | `List<String>` | No | New reference images, at most 2. **`null` (omitted) = do not send the field, so the server clears the reference image**; `[]` also clears; an array replaces |
| `enhancePrompt` | Boolean | No | Applies to the `prompt` path only |

Rules:

- Set at most one of `prompt` / `editingType`;
- If neither is set, the last applied editing requirement is reused (legacy compatibility);
- `imageUrls = null` **clears** the reference image — this differs from the old
  "omit = keep the current image" behavior;
- The update call does not carry `model`; the model is fixed when the task is created.

**Positional form (legacy compatibility)**

```java
client.updateEffect(imageUrl, editingType)
```

| Parameter | Type | Required | Description |
|---|---|---|---|
| `imageUrl` | String | No | New single reference image; `null` or an empty string omits the field (the server clears it) |
| `editingType` | `TCloudEffectEditingType` | No | New preset scenario; omit or pass `null` to keep the current one |

**Return value**

| Value | Description |
|---|---|
| `ACCEPTED` | Request sent. Does not mean it has taken effect |
| `NOT_READY` | The task is not `ACTIVE`; queue and retry |
| `REJECTED` | Local validation failed (invalid editing requirement or reference image) |
| `RELEASED` | The task has ended or is in a terminal state |

> **Important**
> `ACCEPTED` only means the request was accepted. The switch result is not reported through a
> separate callback; failures are reported through `setOnErrorListener`. Do not resend just
> because no receipt arrived — that triggers the switch twice. The switch has taken effect when
> **the picture changes**.

```java
TCloudEffectUpdateResult result = client.updateEffect(
        new TCloudEffectUpdateOptions().setImageUrls(
                Collections.singletonList("https://example.com/ref2.png")));
if (result == TCloudEffectUpdateResult.NOT_READY) {
    // not live yet, or already ended — retry later
}
```

### 4.4 `stop()`

Ends the effect task and stops billing. It may be called repeatedly and has no return value.
Completion is observable through `setOnStateChangeListener` receiving `ENDED`.

```java
client.stop();
```

**Note**: `stop()` returns immediately, meaning the stop request was sent. If it could not be
delivered, the service ends the task and stops billing once the keep-alive timeout elapses.

---

## 5. Task states

### 5.1 Client-side state (`setOnStateChangeListener`)

| Enum member | Code | Description |
|---|---|---|
| `TCloudEffectTaskState.IDLE` | `0` | Not started |
| `TCloudEffectTaskState.CREATING` | `1` | Creating the task |
| `TCloudEffectTaskState.INITIALIZING` | `2` | Created, still initializing, not live yet |
| `TCloudEffectTaskState.ACTIVE` | `3` | Live and billing |
| `TCloudEffectTaskState.ENDING` | `4` | Ending |
| `TCloudEffectTaskState.ENDED` | `5` | Ended |
| `TCloudEffectTaskState.FAILED` | `6` | Failed; the reason is in the `error` passed to `setOnErrorListener` |

**Note**: `TCloudEffectTaskState.ACTIVE` means the task is live and billing has started (billing
happens in this state alone); it does **not** mean the effect picture has been rendered
successfully. The task may reach `ENDED` because the per-session limit was reached (currently
**5 minutes** by default) or the keep-alive timeout elapsed. To continue, create a new task.
For the state name in logs, use `state.getValue()`.

---

## 6. The `setOnErrorListener` callback

Errors from both the creation and the running phase are reported through this callback. It is
delivered on the main thread.

```java
client.setOnErrorListener((message, error) -> {
    Log.e("effect", message + " " + error.getCode() + " retryable=" + error.isRetryable());
});
```

| Parameter | Type | Description |
|---|---|---|
| `message` | String | Human-readable description, safe to write into logs |
| `error.getCode()` | `TCloudEffectErrorCode` | Error code, see section 7 |
| `error.isRetryable()` | boolean | Whether a retry is advised |
| `error.getDetail()` | String | Raw information for troubleshooting only; do not show it to end users |

**Note**: a failed switch and an abnormal task end are both asynchronous events, and are
likewise reported through this callback.

---

**How `TCloudEffectError` and `TCloudEffectErrorCode` relate**: `TCloudEffectError` is the
**error object**, passed as the second argument to `setOnErrorListener`.
`TCloudEffectErrorCode` is the **error-code enum**, obtained from `error.getCode()` and used to
determine the specific cause.

## 7. Error codes

| Code | Description | Suggested action |
|---|---|---|
| `INVALID_REQUEST` | Invalid parameters: missing required fields, bad format, unsupported `editingType`, invalid image URL | Fix the parameters and retry; do not retry the identical request |
| `SIGNATURE_INVALID` | Authentication failed: the userSig is invalid or expired, or the request timestamp deviates too far from the service | Check that `userSigProvider` returns a valid signature for the **host** identity and is not empty; check the device clock if needed |
| `CONCURRENCY_LIMIT` | Too many concurrent tasks | End some tasks and retry |
| `SESSION_NOT_FOUND` | The task does not exist; it may have ended or been reclaimed | Create a new task |
| `RESOURCE_UNAVAILABLE` | The effect resource is temporarily unavailable, or the task ended before going live | Retry later / create a new task |
| `SERVICE_UNAVAILABLE` | The service is temporarily unavailable. Every unrecognized error falls back to this code | Retry later |

**Note**: the table lists the error codes this version may produce. Unrecognized errors are
reported as `SERVICE_UNAVAILABLE`.

---

## 8. Enums and types

| Type | Description |
|---|---|
| `TCloudEffectUpdateResult` | Return values of `updateEffect` (numeric; `getCode()`) |
| `TCloudEffectUpdateOptions` | Object-form input for `updateEffect` (`prompt` / `imageUrls` / `enhancePrompt` / `editingType`), see 4.3 |
| `TCloudEffectErrorCode` | Error code enum (numeric; `getCode()`) |
| `TCloudEffectTaskState` | Client-side task state enum (numeric; `getCode()` / `getValue()`) |
| `TCloudEffectEditingType` | Editing scenario enum (numeric; `getCode()` / `getValue()`) |
| `TCloudEffectModel` | Backend model enum (numeric; `getCode()` / `getValue()`), see 3.5.1 |
| `TCloudEffectResolution` | Output resolution enum (numeric; `getCode()` / `getValue()`), see 3.5.2 |
| `TCloudEffectModerationLevel` | Content moderation level enum (numeric; `getCode()` / `getValue()`) |
| `TCloudEffectRegion` | Service region enum (numeric; `getCode()` / `getValue()`) |
| `TCloudEffectError` | Error object (extends `Exception`) with `getCode()` / `getDetail()` / `isRetryable()` |
| `TCloudEffectOnErrorListener` / `TCloudEffectOnStateChangeListener` / `TCloudEffectLogger` / `TCloudEffectUserSigProvider` | Public callback interfaces |
| `TCloudEffectTaskStateName` / `TCloudEffectEditingTypeName` / `TCloudEffectModelName` / `TCloudEffectResolutionName` / `TCloudEffectModerationLevelName` / `TCloudEffectRegionName` / `TCloudEffectUpdateResultName` / `TCloudEffectErrorCodeName` | Enum → name utility classes (`of(...)`) |

---

## 10. Realtime — `TCloudEffectRealtime.createRealtimeClient(options)`

### 10.1 Description

Built-in link integration is the high-level entry point: you provide a camera + microphone, and the SDK internally
joins the room, publishes, creates the effect task, subscribes to the effect picture, and renders
the AI-processed **video + audio** into the containers you provide. You do not need to touch TRTC.

Built-in link integration internally reuses **task management** (`TCloudEffect.createEffectClient`, sections 3–7);
the two share the same room identities and reference-image concepts.

### 10.2 `TCloudEffectRealtimeOptions`

| Method | Description |
|---|---|
| `setRtcInfo(rtcInfo)` | Room and identity info (`TCloudEffectRtcInfo`), see 3.3 |
| `setPrompt(prompt)` | Prompt; exactly one of prompt / editingType, see 3.5 |
| `setEditingType(type)` | Preset scenario; exactly one of prompt / editingType, see 3.5 |
| `setImageUrls(urls)` | Reference image array (0~2) |
| `setImageUrl(url)` | Legacy single reference image |
| `setEnhancePrompt(enabled)` | Prompt enhancement (applies to the prompt path only) |
| `setModel(model)` | Backend model; unset defaults to EDITING_VU_V2; only explicit EDITING_VU_V1 rejects prompt, see 3.5.1 |
| `setResolution(resolution)` | Output resolution, see 3.5.2 |
| `setModerationLevel(level)` | Moderation level, see 3.6 |
| `setRegion(region)` | Service region, see 3.2 |
| `setUseSubCloud(useSubCloud)` | Whether to use a TRTC sub-cloud instance; defaults to `true` so the host's own TRTC main instance is untouched; set `false` only when the host does not use the TRTC main instance |
| `setContext(Context)` | **Android Context** (used by the embedded TRTC engine); set it for external-input usage without render containers |
| `setVideoContainer(ViewGroup)` | **Container for the AI result** (same meaning as `videoContainer` on Web and `UIView` on iOS) |
| `setCameraContainer(ViewGroup)` | Local camera preview container; optional |

> ⚠️ Android needs a `Context`: `setContext(context)` takes precedence when set; otherwise the
> SDK takes it from `videoContainer` / `cameraContainer`. With neither, capture fails with
> `INVALID_REQUEST`. For external input (`createExternalInput`) without render containers, call
> `setContext(context)`.

### 10.3 The `TCloudEffectRealtimeClient` object

> **Synchronous, state-driven**: `createCameraInput` / `start` both return the client synchronously.
> Success is observed through `setOnStateChangeListener` (`CAPTURING` / `LIVE`); failures go only
> through `setOnErrorListener`.
> `createCameraInput(profile).start()` can be chained because `start` waits for capture.
> Misuse (bad `profile`, `start` without capture, repeated `start`) is reported as
> `onError(INVALID_REQUEST)` and never throws.

| Method | Description |
|---|---|
| `createCameraInput(TCloudEffectVideoProfile)` | Captures camera + microphone and previews into `cameraContainer`; success → `CAPTURING`, failure → `onError` |
| `createExternalInput(profile[, withAudio])` | Uses host-pushed frames instead of the camera / microphone; returns a handle and enters `CAPTURING` on the first frame |
| `setResultStreamListener(listener)` | Per-frame result-stream callback; **setting it stops the SDK from rendering the result into `videoContainer`** |
| `start()` | Join → publish → create task → subscribe; returns the client; `LIVE` arrives through the state listener |
| `stop()` | Ends the pipeline and stops billing (idempotent) |
| `updateEffect(options)` / `updateEffect(imageUrl, editingType)` | Switches the editing requirement / reference image; `NOT_READY` before the task exists, see 4.3 |
| `setOnStateChangeListener(TCloudEffectRealtimeOnStateChangeListener)` | Receives realtime state changes, see 10.4 |
| `setOnErrorListener(TCloudEffectOnErrorListener)` | Sole error channel, see section 6 |
| `setLogger(TCloudEffectLogger)` | Diagnostic logging |
| `getState()` | Current realtime state (enum snapshot) |
| `getEffectUserId()` | Identity of the effect picture in the room |
| `getTaskId()` / `getRemainingSeconds()` | Task id / seconds remaining (empty / 0 before creation) |

`TCloudEffectVideoProfile` carries `width` / `height` / `frameRate` / `bitrate` (kbps).
⚠️ TRTC only accepts fixed resolution tiers; the SDK maps `width` / `height` to the closest tier.
`frameRate` and `bitrate` are applied as given.

> ⚠️ `width` / `height` determine the **encoded orientation**: use `720×1280` (width < height) for portrait live, `1280×720` for landscape. The local preview is rotated by TRTC to the device orientation and may still look portrait, while the upstream/AI receives the encoded orientation; check this first when the local preview is portrait but the effect picture is landscape.


#### External input (custom capture)

`createExternalInput` uses host-generated frames instead of the camera / microphone:

```java
TCloudEffectExternalInput input =
        rt.createExternalInput(new TCloudEffectVideoProfile(640, 360, 24, 800), false);
input.pushVideoFrame(new TCloudEffectVideoFrame(
        nv21Buffer, 640, 360, TCloudEffectVideoFrame.PixelFormat.NV21, timestampMs));
rt.start();
```

| Type / method | Description |
|---|---|
| `createExternalInput(profile)` | Video only; no camera or microphone permission required |
| `createExternalInput(profile, withAudio)` | `withAudio=true` enables custom audio and checks microphone permission |
| `TCloudEffectVideoFrame` | `I420` / `NV21` / `RGBA`; the buffer must stay valid until `pushVideoFrame` returns |
| `TCloudEffectAudioFrame` | 16-bit little-endian PCM, 1 or 2 channels |
| `pushVideoFrame` / `pushAudioFrame` | Push continuously at the target frame rate; frames are dropped after `stop()` |

- **The first frame drives readiness**: `CAPTURING` starts only after the first accepted video frame;
  no frame within 10 seconds → `MEDIA_ERROR`.
- **No automatic preview**: TRTC does not render custom frames into `cameraContainer`; render your own
  source if you need a local preview.
- Audio frames are forwarded only when `withAudio=true`; unsupported video formats are dropped and logged.

> Use **`TCloudEffectRealtimeOnStateChangeListener`** for realtime state (its parameter is
> `TCloudEffectRealtimeState`); do not reuse the task-management `TCloudEffectOnStateChangeListener`.

#### Result stream

```java
rt.setResultStreamListener(new TCloudEffectResultStreamListener() {
    @Override public void onVideoFrame(TCloudEffectVideoFrame frame) { /* render / republish */ }
    @Override public void onAudioFrame(TCloudEffectAudioFrame frame) { /* render / republish */ }
});
```

- **Setting it stops auto-rendering**: TRTC's custom rendering replaces the built-in renderer, so
  the result is no longer attached to `videoContainer`; render the frames yourself if you need a
  preview. Set it to `null` to restore auto-rendering.
- **Frames are borrowed**: they are invalid after the callback returns; copy before using
  asynchronously.
- Callbacks run on the TRTC internal thread, not the main thread; do not block.
- Video frames are `I420`; audio is PCM, and the actual `sampleRate` / `channels` are passed in the
  callback.
- Only the `effectUserId` stream is delivered.

### 10.4 Realtime state — `TCloudEffectRealtimeState`

| State | Value | Description |
|---|---|---|
| `IDLE` | `0` | Not started |
| `CAPTURING` | `1` | Local picture captured (preview) |
| `CONNECTING` | `2` | Joining the room and publishing |
| `CREATING` | `3` | Creating the effect task |
| `LIVE` | `4` | Task is live (**billing starts**); the result stream is subscribed in the background — success does not change state, timeout is reported as `MEDIA_ERROR` via the error listener |
| `ENDING` | `5` | Stopping |
| `ENDED` | `6` | Ended |
| `FAILED` | `7` | Failed |

### 10.5 Permissions and containers

- **The host requests permissions**: camera mode needs `CAMERA` + `RECORD_AUDIO`; the SDK reports
  `onError(CAMERA_PERMISSION_DENIED)` when missing. External input does not require camera
  permission; with `withAudio=false` it does not require microphone permission either.
- In camera mode both the local preview and the result are rendered by the SDK into the `ViewGroup`
  you provide. **External input is not previewed automatically**; render your own source if needed.
- For external input with no containers at all, provide an Android `Context` via `setContext(context)`.
- **The result audio is not played locally by default**: after subscribing, the SDK sets the remote
  volume to 0 so the host does not hear their own delayed voice (echo). Capture and publishing are
  unaffected; the SDK does not expose a switch.

### 10.6 Example

```java
TCloudEffectRealtimeOptions options = new TCloudEffectRealtimeOptions()
        .setRtcInfo(new TCloudEffectRtcInfo()
                .setAppId(appId).setRoomId(roomId)
                .setAnchorId(anchorId)
                .setEffectUserId(effectUserId)
                .setUserSigProvider(userId -> sigCache.getOrDefault(userId, "")))
        .setImageUrl(imageUrl)
        .setEditingType(TCloudEffectEditingType.VIRTUAL_TRYON)
        .setVideoContainer(resultView)     // the AI result is rendered here
        .setCameraContainer(previewView); // local preview (optional)

TCloudEffectRealtimeClient rt = TCloudEffectRealtime.createRealtimeClient(options);
rt.setOnErrorListener((message, error) -> Log.e("effect", message + " " + error.getCode()));
rt.setOnStateChangeListener(state -> {
    if (state == TCloudEffectRealtimeState.LIVE) { /* live (billing starts) */ }
});

rt.createCameraInput(new TCloudEffectVideoProfile(1280, 720, 24, 1600)).start();
```

---

## 11. Changelog

| Date | Version | Notes |
|---|---|---|
| 2026-12-14 | 1.5.0 | Added `prompt` / `imageUrls` / `enhancePrompt` / `model` / `resolution`; `prompt` and `editingType` are mutually exclusive; removed `TCloudEffectEditingType.UNSPECIFIED` (unset is `null`); reference images now accept http(s) URLs only (max 2, `ssupload:` removed); `updateEffect` gained the `TCloudEffectUpdateOptions` object form, and omitting `imageUrls` clears the reference image. |
| 2026-11-26 | 1.4.1 | Docs: added the "Integration Modes and the Two Links" section, clarifying the responsibilities and hand-off between the control plane and the realtime link, with sequence diagrams for Mode A / Mode B. No interface or behavior changes. |
| 2026-11-20 | 1.4.0 | Added the realtime entry `TCloudEffectRealtime`: TRTC built in, input camera + microphone to render the AI-processed video + audio into `videoContainer`; the result audio is not played locally by default (volume set to 0 to avoid echo); added `TCloudEffectVideoProfile`, `TCloudEffectRealtimeState` and error codes `CAMERA_PERMISSION_DENIED` / `MEDIA_ERROR`; **breaking change**: removed the static `anchorUserSig` / `effectUserSig` fields and setters — a short-lived signature must now be supplied through `userSigProvider`; control-plane envelope auth now uses `effectUserId` (host signatures no longer leave the client); added Android / iOS external input `createExternalInput` (custom capture).; added result-stream listener `setResultStreamListener` (video/audio; disables auto-rendering) |
| 2026-11-17 | 1.3.0 | Diagnostics: task logs carry a `[taskId=…]` prefix; failure logs include the error code and RequestId; `setLogger` now receives task-layer logs as well. |
| 2026-11-10 | 1.2.0-beta | Beta release: create, switch and end effect tasks, with unified state, error-code and update-result enums. |
| 2026-10-22 | 1.0.0 | First release |
