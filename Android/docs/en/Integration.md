# Real-Time Editing SDK for Android · Integration

> **Last updated**: 2026-12-14　　**SDK version**: 1.5.0　　**Platform**: Android (`minSdk 21`)

This document is for developers integrating the real-time editing capability into an Android app.
For parameters, return values, states, and error codes, see `API.md`.

---

## 1. Overview

Real-time editing processes your live audio/video picture in the cloud, produces one **effect
picture**, and pushes it into your real-time communication room under a separate identity.
You subscribe to that identity and render it.

Four capabilities are available:

| Capability | `editingType` enum member | Description |
|---|---|---|
| Style rendering | `TCloudEffectEditingType.STYLE_TRANSFER` | Applies the overall style of the reference image |
| Virtual try-on | `TCloudEffectEditingType.VIRTUAL_TRYON` | Composes clothing from the reference image onto the person |
| Subject replacement | `TCloudEffectEditingType.SUBJECT_REPLACEMENT` | Replaces the subject with the one in the reference image |
| Background replacement | `TCloudEffectEditingType.BACKGROUND_REPLACEMENT` | Replaces the background with the reference image |

Besides the preset scenarios above (`editingType`), you can describe the target effect directly
with a natural-language prompt (`prompt`). The two are **mutually exclusive** at creation and
when switching, see 6.2.

### 1.1 Scope

The SDK offers two entry points:

- **Built-in link integration (recommended)**: `TCloudEffectRealtime`. TRTC is built in; the SDK captures, joins,
  publishes, creates the task, subscribes and renders. You only provide the camera + microphone
  and render containers.
- **Self-built link integration**: `TCloudEffect`. The SDK only creates, switches, and ends effect tasks;
  capture, publishing, subscribing, and rendering are done by your own RTC capability.

| Audio/video link does | Task management does |
|---|---|
| Capture, join, publish, subscribe, render | Create, switch, and end effect tasks |
| Create the task; track state; start and stop billing | Track task state; start and stop billing |
| Report errors through one callback | Report errors through one callback |

The single point of contact between task management and your room layer is **`client.getEffectUserId()`**.
The effect picture appears in your room under that identity; subscribe to it to receive it.

TRTC is provided by the host (not bundled with the SDK); any API-compatible version works.

> The built-in link uses a TRTC sub-cloud instance by default (`TCloudEffectRealtimeOptions.useSubCloud = true`), so the host's own TRTC main instance is not occupied and can run its own room at the same time. Set `useSubCloud` to `false` only when the host does not use the TRTC main instance.

### 1.2 Requirements

| Item | Requirement |
|---|---|
| OS | Android 5.0 (API 21) or later |
| Language | Java 8 / Kotlin (Kotlin can call the Java API directly) |
| Permissions | `INTERNET`; camera and microphone are requested by your RTC capability |
| Network | Public internet access; the reference image must be reachable by the service |
| Third-party dependencies | **None** |

### 1.3 Integration Modes and Responsibilities

The real-time editing SDK consists of two parts:

- **Task management**: create, switch, and end effect tasks; maintain task state and billing.
- **Audio/video link**: capture, join the room, publish, subscribe to the effect picture, and render.

Task management is always handled by the SDK. The audio/video link has two integration modes:

| Mode | Who owns the audio/video link | When to use |
|---|---|---|
| **Mode A: built-in link integration** | The SDK's built-in RTC | You want an out-of-the-box integration |
| **Mode B: self-built link integration** | Your own TRTC | You already have an RTC stack |

#### 1.3.1 Responsibilities and Hand-off

| | Task management | Audio/video link |
|---|---|---|
| What it does | Create, switch, and end effect tasks; maintain state and billing | Capture, join, publish, subscribe, render |
| Credentials | `rtcInfo`: `appId` / `roomId` / `anchorId` / `effectUserId` + `userSigProvider` | Same |
| Mode A owned by | The SDK | The SDK's built-in RTC |
| Mode B owned by | The SDK | Your TRTC |
| Hand-off | `client.effectUserId` (Mode B subscribes to it) | Handled inside Mode A |

`anchorId` is the host identity that publishes the input stream. `effectUserId` is the effect-picture
identity that publishes after the task goes live. Both `userSig` values are issued by your business server and fetched per identity through `userSigProvider(userId)` (the SDK does not accept a static `userSig` field).

#### 1.3.2 Mode A: Built-in Link Integration (Recommended)

Use `TCloudEffectRealtime`; the SDK handles capture, joining, publishing, task creation, subscription,
and rendering internally. You only provide the input and the result container.

#### 1.3.3 Mode B: Self-Built Link Integration

The SDK owns only the effect task. You join and publish with TRTC as `anchorId`, then subscribe to
`client.effectUserId` after the task goes live. Joining, publishing, subscription, and rendering
remain under your control.

#### 1.3.4 Choosing a Mode

| Your situation | Recommendation |
|---|---|
| You want the SDK to manage the room, capture, and rendering | Mode A |
| You already have an RTC stack, room lifecycle, or rendering layer | Mode B |

#### 1.3.5 Integration Sequence

##### Mode A: Built-in Link Integration

```mermaid
sequenceDiagram
    autonumber
    participant App as Integrator app
    participant Server as Business server
    participant SDK as Real-Time Editing SDK

    App->>Server: Request userSig (anchorId / effectUserId)
    Server-->>App: userSig
    App->>SDK: createRealtimeClient(...)
    App->>SDK: createCameraInput(...).start()

    SDK-->>App: onStateChange(CAPTURING / LIVE)
    SDK-->>App: Effect video and audio (rendered into videoContainer)

    App->>SDK: updateEffect / stop()
```

##### Mode B: Self-Built Link Integration

```mermaid
sequenceDiagram
    autonumber
    participant App as Integrator app
    participant Server as Business server
    participant SDK as Real-Time Editing SDK
    participant TRTC as TRTC SDK

    App->>Server: Request userSig (anchorId / effectUserId)
    Server-->>App: userSig
    App->>TRTC: Join as anchorId and publish
    Note over App: Confirm the publish state has started

    App->>SDK: createEffectClient(...) + start()
    SDK-->>App: onStateChange(ACTIVE)

    App->>TRTC: Subscribe to the effect picture (client.effectUserId)
    App->>SDK: updateEffect / stop()
    App->>TRTC: Stop subscribing / leave the room
```

---

## 2. Prerequisites

| Item | Description |
|---|---|
| Service enabled | No separate activation is required. A single task is capped at 5 minutes in the current version |
| RTC application | You have an SDKAppID and a secret key, used to publish and subscribe.<br />**Important:** the application must be added to the Linux allowlist first; otherwise no effect picture is produced. Submit a ticket in the Tencent Cloud console or contact technical support to enable it |
| Reference image | A publicly reachable `http(s)` image URL |

---

## 3. Getting the SDK

**Local aar**

```groovy
dependencies {
    implementation files('libs/tcloud-effect-android-release.aar')
}
```

---

## 4. Quick start

> See 1.3 for the responsibilities and choice between the two modes. Built-in link integration comes first, then self-built link integration.

### 4.1 Quick start (built-in link integration · recommended)

If you do not want to wire RTC yourself, use `TCloudEffectRealtime`: camera + microphone in, the
AI-processed video + audio rendered into the containers you provide.

```java
TCloudEffectRealtimeOptions options = new TCloudEffectRealtimeOptions()
        .setRtcInfo(rtcInfo)
        .setImageUrl(imageUrl)
        .setEditingType(TCloudEffectEditingType.VIRTUAL_TRYON)
        .setVideoContainer(resultView)     // the AI result is rendered here
        .setCameraContainer(previewView); // local preview (optional)

TCloudEffectRealtimeClient rt = TCloudEffectRealtime.createRealtimeClient(options);
rt.setOnErrorListener((message, error) ->
        Log.e("effect", message + " " + TCloudEffectErrorCodeName.of(error.getCode())));
rt.setOnStateChangeListener(state -> {
    if (state == TCloudEffectRealtimeState.LIVE) { /* live (billing starts) */ }
});

rt.createCameraInput(new TCloudEffectVideoProfile(1280, 720, 24, 1600)).start();

// stop
rt.stop();
```

> `createCameraInput` / `start` both **return the client synchronously**: success is observed
> through the state listener (`CAPTURING` / `LIVE`); failures go only through `onError`.
> Request permissions in the host app first; the SDK only checks and reports
> `CAMERA_PERMISSION_DENIED`.
>
> `TCloudEffectRealtimeOptions` also supports the prompt form: use `setPrompt(...)` +
> `setModel(...)` (defaults to `EDITING_VU_V2`; only explicit `EDITING_VU_V1` rejects `prompt`) and optional `setImageUrls(...)` /
> `setEnhancePrompt(...)` / `setResolution(...)` instead of `setEditingType(...)`. The two
> editing requirements are mutually exclusive.

**External input (custom capture)**: to avoid the camera / microphone, use
`rt.createExternalInput(...)` instead of `createCameraInput`, then push
`TCloudEffectVideoFrame` at the target frame rate (audio frames are accepted with `withAudio=true`).
`CAPTURING` starts only after the first video frame; `cameraContainer` is **not previewed
automatically** — render your own source if needed.

**Result stream**: `rt.setResultStreamListener(...)` delivers the AI output as video/audio
frames; setting it stops auto-rendering. Frames are borrowed and invalid after the callback.

---

### 4.2 Quick start (self-built link integration)

#### 4.2.1 Order

```
① Join the room and start publishing (confirm publishing really started)
② Create the effect task          ← billing starts when the task goes live (ACTIVE)
③ Subscribe to client.getEffectUserId()
```

> **Important**
> The service pulls the host's stream as its input. After the task goes live, the backend waits
> for a video uplink for about 15 seconds; if no uplink arrives within that window, the backend
> automatically closes the session — during which there is no effect picture. So publish first,
> then create the task; if you create first, start publishing within about 15 seconds.

#### 4.2.2 Creating a task

```java
// Short-lived signatures signed by your business server, refreshed before expiry
Map<String, String> sigCache = new HashMap<>();
TCloudEffectRtcInfo rtc = new TCloudEffectRtcInfo(
        appId, roomId, anchorId, effectUserId,
        userId -> sigCache.getOrDefault(userId, ""));

TCloudEffectOptions options = new TCloudEffectOptions()
        .setRtcInfo(rtc)
        .setPrompt("Turn the background into a snowy mountain, keep the person and motion")
        .setModel(TCloudEffectModel.EDITING_VU_V2)   // default is v2; may also be set explicitly
        .setImageUrls(Collections.singletonList("https://example.com/ref-1.png")) // optional, 0~2
        .setRegion(TCloudEffectRegion.GLOBAL); // optional: defaults to CN (mainland China); must set GLOBAL explicitly for overseas services

// Preset scenario form (legacy call still works):
// new TCloudEffectOptions(rtc, "https://example.com/ref.png",
//         TCloudEffectEditingType.VIRTUAL_TRYON, TCloudEffectModerationLevel.STRICT)

// create only assembles; set listeners/logging first, then start
TCloudEffectClient client = TCloudEffect.createEffectClient(options);
client.setOnStateChangeListener(state -> {
    if (state == TCloudEffectTaskState.ACTIVE) { /* live = billing starts */ }
});
client.setOnErrorListener((message, error) -> Log.e("effect", message + " " + error.getCode()));
client.start();
```

> **Important**
> Going live is **asynchronous and not immediate**: the service must initialize the effect
> pipeline first. During that time `setOnStateChangeListener` first reports `TCloudEffectTaskState.INITIALIZING`, which is normal.

#### 4.2.3 Subscribing to the effect picture

```java
// ① Listen for the "remote video available" event and subscribe when it matches
//    the effect picture identity.
// ② Also subscribe once after creation succeeds.
//
// The effect picture is an ordinary room user: it does **not** appear in the user list or in
// room entry/exit events, so it can only be discovered through the remote video event —
// and since you joined first, that event may have fired before you registered the listener.
// The exact subscribe call comes from the RTC SDK you use.
```

#### 4.2.4 Switching effects

```java
TCloudEffectUpdateResult result = client.updateEffect(
        new TCloudEffectUpdateOptions()
                .setPrompt("Add cyberpunk neon lighting while keeping the person and motion")
                .setImageUrls(Collections.singletonList(newImageUrl)));
switch (result) {
    case ACCEPTED:  break;   // request sent
    case NOT_READY: break;   // not live yet — queue and retry
    case REJECTED:  break;   // local validation failed
    case RELEASED:  break;   // task already ended
}

// Positional form (legacy compatibility):
// client.updateEffect(newImageUrl, TCloudEffectEditingType.STYLE_TRANSFER);
```

> **Important**
> `prompt` and `editingType` are **mutually exclusive**; if neither is set, the last applied
> editing requirement is reused. **Omitting `imageUrls` (`null`) clears the reference image**;
> `[]` also clears; an array replaces. `ACCEPTED` only means the request was accepted. The
> switch result is not reported through a separate callback; failures are reported through
> `setOnErrorListener`. Do not resend just because no receipt arrived — that triggers the switch
> twice. The switch has taken effect when **the picture changes**.

#### 4.2.5 Ending a task

```java
client.stop();
// the stop request has been sent; completion = setOnStateChangeListener receives ENDED
```

## 5. Main interfaces

| Interface | Description |
|---|---|
| `TCloudEffectRealtime.createRealtimeClient(options)` | Realtime: camera + microphone → AI video/audio |
| `TCloudEffect.createEffectClient(options)` | Creates an effect task |
| `client.updateEffect(options)` / `client.updateEffect(imageUrl, editingType)` | Switches the editing requirement and reference image; the object form is recommended, see 4.2.4 |
| `client.stop()` | Sends the stop request (idempotent); completion = `ENDED` |

**Read-only properties of `TCloudEffectClient`**

| Property | Description |
|---|---|
| `getTaskId()` | Task identifier, an opaque string |
| `getEffectUserId()` | Identity of the effect picture inside the room |
| `getRemainingSeconds()` | Seconds remaining; `0` before the task goes live, which does **not** mean there is no limit |

State and error come only from callbacks: `setOnStateChangeListener` and `setOnErrorListener`.

---

## 6. Best practices

### 6.1 Lifetime of the userSig

- The userSig authenticates **every request**, not just the one that creates the task.
- **You must** supply a provider through `rtcInfo.setUserSigProvider(...)` (static userSig fields
  are no longer accepted); the SDK calls it once before each request. Return a **short-lived**
  signature (5–10 minutes recommended) from your business server, cached locally and refreshed
  before expiry. Do not start network requests inside the callback:

```java
rtc.setUserSigProvider(userId -> sigCache.get(userId));   // return a cached value
```

> **Important**
> - It is called on the SDK's internal thread, **not the main thread**. Make it thread-safe
>   and non-blocking.
> - **Rotate the userSig before it expires.** Once it expires, keep-alive requests fail and
>   the service automatically ends the task and stops billing; the only option then is to
>   create a new task.

### 6.2 Reference images and editing requirements

**Reference images**

| Form | Supported | Note |
|---|---|---|
| Public URL `https://…/ref.png` | Yes | **Recommended**; reusable across sessions; at most 2 images, each at most 2048 characters |
| `ssupload:?id=…` | No | The new protocol accepts http(s) URLs only |
| `data:image/…;base64,…` | No | Inline images exceed the request body limit |
| Local file or content URI | No | The service cannot reach a local address |

An invalid reference image makes `TCloudEffect.createEffectClient` return `null` (local
validation rejects creation); when switching images, `updateEffect` returns `REJECTED`.

**Editing requirements**

Creation must provide exactly one editing requirement; an update may provide at most one, and
omitting both reuses the last applied requirement:

- `prompt`: a natural-language description, non-empty and at most 1000 characters; using it
  requires a non-legacy `model` (default is `EDITING_VU_V2`);
- `editingType`: a preset scenario; the server applies its built-in prompt.

`enhancePrompt` applies to the `prompt` path only; with `editingType` the server decides.

```java
// Prompt form
new TCloudEffectOptions()
        .setRtcInfo(rtc)
        .setPrompt("Turn the background into a snowy mountain, keep the person and motion")
        .setModel(TCloudEffectModel.EDITING_VU_V2)
        .setImageUrls(Collections.singletonList("https://example.com/ref-1.png")); // 0~2, optional

// Preset scenario form (legacy call still works)
new TCloudEffectOptions(rtc, "https://example.com/ref.png",
        TCloudEffectEditingType.VIRTUAL_TRYON, TCloudEffectModerationLevel.STRICT);
```

### 6.3 Billing and ending

- Billing starts when the task **goes live** (`ACTIVE`).
- `client.stop()` is the only way to end a task and stop billing; it is idempotent.
- If the process is killed, the SDK **cannot guarantee** the stop request is delivered;
  the service ends the task and stops billing once the keep-alive timeout elapses.
- The task ends automatically when the per-session limit is reached (currently **5 minutes** by default)
  (`getRemainingSeconds()` reaches zero).

### 6.4 Service region

`TCloudEffectOptions.setRegion()` is optional and selects the service backend:

- `TCloudEffectRegion.CN` (default): the mainland China backend.
- `TCloudEffectRegion.GLOBAL`: the global backend.

Use the default for mainland China; for overseas services you **must explicitly set** `GLOBAL` (otherwise the mainland China backend is used). The endpoint is built into
the SDK — no extra configuration is needed.

### 6.5 ProGuard / R8 configuration

The SDK's AAR ships consumer ProGuard rules (merged automatically by the Android Gradle Plugin). Once your release build enables code shrinking and obfuscation, the SDK's public API is kept automatically — **no manual keep rules are required**.

**Gradle configuration example**

```gradle
android {
    buildTypes {
        release {
            minifyEnabled true
            proguardFiles getDefaultProguardFile('proguard-android-optimize.txt'), 'proguard-rules.pro'
        }
    }
}
```

With `minifyEnabled true` enabled (AGP uses R8 by default; legacy ProGuard is also supported), no changes to `proguard-rules.pro` are needed.

**Notes**

- Do not remove or override the AAR's consumer rules, and do not shrink or rename the public classes and interfaces under `com.tencent.cloudeffect` (such as `TCloudEffect`, `TCloudEffectClient`, `TCloudEffectOptions`, `TCloudEffectRealtimeOptions`, `TCloudEffectUpdateOptions`, the enums, and the listener interfaces).
- If you use an unconventional integration flow (for example merging or repackaging the AAR yourself, or obfuscating the SDK separately), make sure those public classes and interfaces are kept. You can use:

  ```proguard
  -keep public class com.tencent.cloudeffect.* { public *; }
  -keep public interface com.tencent.cloudeffect.* { *; }
  ```

- TRTC is a host dependency (not bundled in the AAR and provided by the host). The SDK already declares `-dontwarn com.tencent.trtc.**` and `-dontwarn com.tencent.rtmp.**`; projects that do not include TRTC will not fail to build, and projects using the realtime link must provide the TRTC dependency themselves.
- If you see `NoSuchMethodError`, `NoSuchFieldError`, or missing `com.tencent.cloudeffect.*` classes after enabling obfuscation, check: whether your custom `proguardFiles` prevents the AAR's consumer rules from taking effect; whether you added `-keep` / `-dontwarn` rules that conflict with the SDK; whether a repackaging tool strips the SDK's public classes.

---

## 7. Error codes

| Code | Description | Suggested action |
|---|---|---|
| `INVALID_REQUEST` | Invalid parameters: missing required fields, bad format, unsupported `editingType`, invalid image URL | Fix the parameters and retry; do not retry the identical request |
| `SIGNATURE_INVALID` | Authentication failed: the userSig is invalid or expired, or the device clock deviates too far | Check that `userSigProvider` returns a valid signature for the **host** identity and is not empty; check the device clock if needed |
| `CONCURRENCY_LIMIT` | Too many concurrent tasks | End some tasks and retry |
| `SESSION_NOT_FOUND` | The task does not exist; it may have ended or been reclaimed | Create a new task |
| `RESOURCE_UNAVAILABLE` | The effect resource is temporarily unavailable | Retry later |
| `SERVICE_UNAVAILABLE` | The service is temporarily unavailable. Every unrecognized error falls back to this code | Retry later |

---

## 8. FAQ

| Symptom | Likely cause | What to do |
|---|---|---|
| Task closes automatically about 15 seconds after going live | No video uplink within 15 seconds after going live | Publish first, or start publishing within 15 s (4.2.1) |
| Task created, but the effect picture never arrives | Subscribing to an identity other than `getEffectUserId()` | Check the identity and both discovery paths (4.2.3) |
| The picture has black bars | Capture aspect ratio does not match the display area | Set the capture profile explicitly |
| The effect stops mid-session | The userSig expired during the session | Renew it in advance inside `TCloudEffectUserSigProvider` (6.1) |
| Switching effects has no effect | The task is not `ACTIVE` | Check the `updateEffect` result; if `NOT_READY`, queue and retry |

---

## 9. Changelog

| Date | Version | Notes |
|---|---|---|
| 2026-12-14 | 1.5.0 | Added prompt-based editing: `prompt`, `imageUrls` (0~2), `enhancePrompt`, `model`, `resolution`; `prompt` and `editingType` are mutually exclusive; removed `TCloudEffectEditingType.UNSPECIFIED` (unset is `null`); reference images now accept http(s) URLs only (`ssupload:` removed); `updateEffect` gained the object form, and omitting `imageUrls` clears the reference image. |
| 2026-11-26 | 1.4.1 | Docs: added the "Integration Modes and the Two Links" section, clarifying the responsibilities and hand-off between the control plane and the realtime link, with sequence diagrams for Mode A / Mode B. No interface or behavior changes. |
| 2026-11-20 | 1.4.0 | Added the realtime pipeline: TRTC built in, input camera + microphone to render the AI-processed video + audio into `videoContainer`; the result audio is not played locally by default (to avoid echo); added `TCloudEffectRealtime`, `TCloudEffectVideoProfile` and error codes `CAMERA_PERMISSION_DENIED` / `MEDIA_ERROR`; **breaking change**: removed the static `anchorUserSig` / `effectUserSig` fields and setters — a short-lived signature must now be supplied through `userSigProvider`; control-plane envelope auth now uses `effectUserId` (host signatures no longer leave the client); added Android / iOS external input `createExternalInput` (custom capture).; added result-stream listener `setResultStreamListener` (video/audio; disables auto-rendering) |
| 2026-11-17 | 1.3.0 | Diagnostics: task logs carry a `[taskId=…]` prefix; failure logs include the error code and RequestId; `setLogger` now receives task-layer logs as well. |
| 2026-11-10 | 1.2.0-beta | Beta release: create, switch and end effect tasks, with unified state, error-code and update-result enums. |
| 2026-10-22 | 1.0.0 | First release |
