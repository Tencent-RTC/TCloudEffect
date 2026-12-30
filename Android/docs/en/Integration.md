# Real-Time Editing SDK for Android · Integration

> **Last updated**: 2026-12-30　　**SDK version**: 1.6.0　　**Platform**: Android (`minSdk 21`)

This document is for developers integrating the real-time editing capability into an Android app.
For parameters, return values, states, and error codes, see `API.md`.

---

## 1. Overview

Real-time editing processes your live audio/video picture in the cloud, produces one **effect
picture**, and pushes it into an RTC room under a separate identity. Whether the SDK subscribes and
renders that picture for you, or you do it yourself, depends on the integration mode you pick (see 1.2).

There are two ways to specify the editing requirement. Exactly **one** of them is used when creating
or switching an effect:

**Option 1: a preset scenario (`editingType`)**

Four preset scenarios:

| Capability | `editingType` enum member | Description |
|---|---|---|
| Style rendering | `TCloudEffectEditingType.STYLE_TRANSFER` | Applies the overall style of the reference image |
| Virtual try-on | `TCloudEffectEditingType.VIRTUAL_TRYON` | Composes clothing from the reference image onto the person |
| Subject replacement | `TCloudEffectEditingType.SUBJECT_REPLACEMENT` | Replaces the subject with the one in the reference image |
| Background replacement | `TCloudEffectEditingType.BACKGROUND_REPLACEMENT` | Replaces the background with the reference image |

**Option 2: a natural-language prompt (`prompt`)**

Describe the intended picture in one sentence, without being limited to a preset scenario:

```java
options.setPrompt("Turn the background into a snowy mountain, keep the person and motion");
```

Either option can be combined with reference images (`imageUrls`): 0~2 with `EDITING_VU_V2`,
only 1 with the legacy model and the XX model `EDITING_XX_2_2`. Using `prompt` works with the default VU V2 model; only an explicit legacy model rejects it.
See 6.2 for the full rules and for how to switch at runtime.

The XX model uses the same interaction flow as VU V2, but supports only 1 reference
image, has no prompt enhancement, and sends its output resolution as WxH pixel pairs
in the orientation of the captured picture (see the API reference).

### 1.1 The Full Real-Time Editing Flow

The scope of the SDK is clear: **the SDK turns your picture into the AI-processed picture**. How capture,
the room, and rendering are arranged stays up to you.

Every effect session goes through the same six stages, from capture to the effect picture. Your
picture "goes out and comes back": it travels upstream into an RTC room under the **host identity**,
is processed by the cloud AI, returns to the **same room** under the **effect identity**, and is then
taken back by you:

![The full real-time editing flow](./assets/realtime-flow.svg)

The six stages break down as follows:

| Stage | What happens | Who can own it |
|---|---|---|
| ① Capture | Obtain the camera / microphone picture, or a picture you produce yourself | The SDK or you |
| ② Join | Join the RTC room as the **host identity** `anchorId` | The SDK or you |
| ③ Publish | Send the picture upstream as the input of the cloud AI | The SDK or you |
| ④ **Cloud AI processing** | Produce one **AI-processed picture** from the reference images or the prompt | **Always the SDK and the cloud** |
| ⑤ Subscribe | Receive the effect picture published under the **effect identity** `effectUserId` | The SDK or you |
| ⑥ Render | Display the effect picture, or process it further | The SDK or you |

Only stage ④ is always owned by this SDK and the cloud. Who owns the other five stages depends on
the integration mode you pick (see 1.2).

**The two identities in the flow**

| Identity | Role | Notes |
|---|---|---|
| `anchorId` | Host identity; publishes the input | The cloud uses its stream as the AI input |
| `effectUserId` | Effect-picture identity | Joins and publishes the effect picture after the task goes live |

Both `userSig` values are issued by your business server and fetched per identity through
`userSigProvider(userId)` (the SDK does not accept a static `userSig` field). The two identities
**must differ**.

**Other viewers in the room**

The six stages above describe the side that **produces** the effect picture. If your business also
has viewers (co-hosts, spectators), the viewer side **does not integrate this SDK** — a plain RTC
SDK is enough:

| Integration mode | How viewers see the effect picture |
|---|---|
| Mode 1 / mode 2 | Join **the same room** with the TRTC SDK and subscribe to `effectUserId` |
| Mode 3 | Subscribe, inside your own pipeline, to the **AI-processed picture** you publish back |

> **⚠️ Viewers must subscribe to the effect identity `effectUserId`, not to `anchorId`.**
> The `anchorId` stream is the **raw input** sent to the cloud; subscribing to the wrong identity
> shows viewers the unprocessed picture. If viewers should never see the raw picture, restrict
> subscription to the `anchorId` stream on your business side.

> **⚠️ The only hard timing constraint in the flow**
> After the task goes live, the backend waits about **15 seconds** for the video uplink. If no video
> arrives, it closes the session automatically and no effect picture is produced. So **publish first,
> then create the task**; if you create the task first, start publishing within about 15 seconds.
> Modes 1 and 3 guarantee this internally; only mode 2 requires you to handle it.

### 1.2 Which Situation Are You In

Choose the integration mode that matches the capability you **already have**:

| Your situation | Integration mode | Stages the SDK covers for you |
|---|---|---|
| No real-time audio/video capability yet; you want results fast | **Mode 1: full-link quick integration** (1.3.1) | ① – ⑥, all of them |
| Already using TRTC; you want to add effects to an existing room | **Mode 2: integrate into an existing TRTC room** (1.3.2) | ④ only |
| You produce and render the picture yourself, or you need to process it before/after the AI | **Mode 3: integrate as a frame processor** (1.3.3) | ② ③ ④ ⑤; you own ① and ⑥ |

> **A prerequisite shared by all three modes**: each one needs a Tencent Cloud TRTC application.
> The cloud AI always pulls its input from, and pushes the **AI-processed picture** back into, a TRTC
> room, so all three modes need a TRTC application to carry the AI processing link. In mode 3 that
> room is purely an **AI processing channel** — where the picture comes from and who you publish it
> to stay entirely up to you.

### 1.3 The Three Integration Modes

#### 1.3.1 Mode 1: Full-Link Quick Integration

Use `TCloudEffectRealtime`. The SDK handles capture, joining, publishing, task creation,
subscription and rendering internally. You only provide the render container and have your business
server issue the `userSig`.

| What you do | What the SDK does for you |
|---|---|
| Provide `rtcInfo` and the `videoContainer` | Capture, join, publish, create the task, subscribe, render |
| Request camera / microphone permissions | Publish timing, subscription retries, error normalization |

Best for: utility apps, virtual try-on / try-makeup previews, effect validation and PoCs.

#### 1.3.2 Mode 2: Integrate Into an Existing TRTC Room

Use `TCloudEffect`. The SDK only creates, switches and ends the effect task; joining, publishing,
subscription and rendering stay in your existing TRTC code. The two sides meet through a room identity.

The single point of contact with your room layer is **`client.getEffectUserId()`**. The effect picture
appears in your room under that identity; subscribe to it to receive it.

| What you do | What the SDK does for you |
|---|---|
| Join as `anchorId`, publish, confirm publishing started | Create, switch and end the effect task |
| Subscribe to `client.getEffectUserId()` and render | Track task state, start and stop billing |
| Honour the 15-second uplink timing from 1.1 yourself | Report errors through one callback |

Best for: live streaming, co-hosting and interactive entertainment already in production — the effect
picture enters the **existing room**, so other viewers and cloud recording can see it too.

#### 1.3.3 Mode 3: Integrate as a Frame Processor

Also uses `TCloudEffectRealtime`, but the input becomes frames you push and the output becomes a
per-frame callback: replace `createCameraInput(profile)` with `createExternalInput(profile, withAudio)`,
and take the result through `setResultStreamListener(listener)`. The SDK then acts as an **AI frame
processor**: frames in, effect frames out, without touching your room or your rendering.

| What you do | What the SDK does for you |
|---|---|
| Produce the picture and push it with `pushVideoFrame(...)` | Join, publish, create the task, subscribe |
| Receive effect frames through `setResultStreamListener(...)` | Cloud AI processing |
| Render, mix, or plug the AI-processed picture back into your own pipeline | Publish timing and subscription retries |

Best for:

- Your own capture and rendering pipeline stays in charge — take the **AI-processed picture** back
  and plug it into your own link;
- Pre-processing **before** the AI (local beautification, cropping) or post-processing **after** it
  (watermarks, mixing);
- Picture sources that are not a camera (screen sharing, canvas, video files, custom capture).

> **Notes for mode 3**
> - `createExternalInput(profile)` is video only; `createExternalInput(profile, true)` enables custom
>   audio and checks the microphone permission. No camera permission is needed when the camera stays closed.
> - **The first frame decides readiness**: `CAPTURING` is entered only after the first video frame
>   arrives; if no frame arrives within 10 seconds, `MEDIA_ERROR` is reported.
> - **No automatic preview**: external input is not rendered into `cameraContainer`; render it
>   yourself if you need a local preview.
> - Once `setResultStreamListener` is set, the SDK **stops rendering the result into `videoContainer`**
>   (custom and built-in rendering are mutually exclusive). Result frames are **borrowed**: they expire
>   when the callback returns, so copy them if you need to keep them.
> - End-to-end latency adds up: your own link + the TRTC round trip + AI processing. Leave headroom
>   when designing the solution.

#### 1.3.4 Integration Sequence

##### Mode 1: Full-Link Quick Integration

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

##### Mode 2: Integrate Into an Existing TRTC Room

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

    App->>TRTC: Subscribe to the effect picture (client.getEffectUserId())
    App->>SDK: updateEffect / stop()
    App->>TRTC: Stop subscribing / leave the room
```

##### Mode 3: Integrate as a Frame Processor

```mermaid
sequenceDiagram
    autonumber
    participant Src as Your picture source
    participant App as Integrator app
    participant SDK as Real-Time Editing SDK

    App->>SDK: createRealtimeClient + setResultStreamListener
    App->>SDK: createExternalInput(profile, withAudio)
    App->>SDK: start()

    Src-->>App: Raw frames (pre-process them here if needed)
    App->>SDK: pushVideoFrame(...) (every frame)
    SDK-->>App: onStateChange(CAPTURING / LIVE)
    SDK-->>App: onVideoFrame (effect frame, borrowed)

    Note over App: Post-process / render / plug back into your pipeline
    App->>SDK: updateEffect / stop()
```

### 1.4 Scope

In every mode the SDK provides **no** user interface (UI). The boundaries of the effect capability are:

| The SDK does | The SDK does not |
|---|---|
| Create the effect task, switch reference images and effect types, end the task | Any user interface (UI) |
| Track task state, start and stop billing | Joining, publishing, subscribing and rendering in mode 2 |
| Report errors through one callback | Producing and finally rendering the picture in mode 3 |

TRTC is provided by the host (not bundled with the SDK); any API-compatible version works. Modes 1
and 3 require the host to depend on TRTC; mode 2 does not.

> Modes 1 and 3 use a TRTC sub-cloud instance by default (`TCloudEffectRealtimeOptions.useSubCloud = true`), so the host's own TRTC main instance is not occupied and can run its own room at the same time. Set `useSubCloud` to `false` only when the host does not use the TRTC main instance.

### 1.5 Requirements

| Item | Requirement |
|---|---|
| OS | Android 5.0 (API 21) or later |
| Language | Java 8 / Kotlin (Kotlin can call the Java API directly) |
| Permissions | `INTERNET`; camera and microphone are requested by your RTC capability |
| Network | Public internet access; the reference image must be reachable by the service |
| Third-party dependencies | **None** |

---

## 2. Prerequisites

| Item | Description |
|---|---|
| Service enabled | No separate activation is required. A single task is capped at 5 minutes in the current version; contact Tencent Cloud to enable a longer limit before you go live |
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

> See 1.2 for which situation each mode fits and 1.3 for the responsibility split. The following
> examples follow mode 1, mode 2 and mode 3 in order.

### 4.1 Mode 1: Full-Link Quick Integration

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

> If the picture does not come from a camera, or you need to process the effect frames yourself,
> use **mode 3** instead (see 4.3).

---

### 4.2 Mode 2: Integrate Into an Existing TRTC Room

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
        .setModel(TCloudEffectModel.EDITING_VU_V2)   // required with prompt; must not be legacy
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
> `setOnErrorListener`. Do not resend merely because no receipt arrived — that triggers the switch
> twice. The switch has taken effect when **the picture changes**.

#### 4.2.5 Ending a task

```java
client.stop();
// the stop request has been sent; completion = setOnStateChangeListener receives ENDED
```

---

### 4.3 Mode 3: Integrate as a Frame Processor

For picture sources that are not a camera, for pipelines where your own link owns capture and
rendering, or for pipelines that need to process the picture before or after the AI. The entry point is the same as mode 1
(`TCloudEffectRealtime`); only the **input becomes frames you push and the output becomes a per-frame
callback**.

#### 4.3.1 Order

```
① Create the client and set setResultStreamListener (must happen before start)
② createExternalInput(profile, withAudio) to create the input handle
③ start()                       ← the SDK joins, publishes, creates the task and subscribes
④ Keep calling pushVideoFrame(...) at the target frame rate
⑤ Take the AI-processed picture in onVideoFrame and render it or plug it back into your pipeline
```

#### 4.3.2 Creating the client and pushing frames

```java
TCloudEffectRealtimeOptions options = new TCloudEffectRealtimeOptions()
        .setRtcInfo(rtcInfo)                       // a TRTC application is still required, see 1.2
        .setPrompt("Turn the background into a snowy mountain, keep the person and motion");
// Mode 3 needs no videoContainer: results arrive through the callback, not through SDK rendering

TCloudEffectRealtimeClient rt = TCloudEffectRealtime.createRealtimeClient(options);
rt.setOnErrorListener((message, error) ->
        Log.e("effect", message + " " + TCloudEffectErrorCodeName.of(error.getCode())));

// ① Set the listener first: once set, the SDK no longer renders into videoContainer
rt.setResultStreamListener(resultListener);

// ② Create the external input (withAudio=false does not request the microphone permission)
TCloudEffectExternalInput input = rt.createExternalInput(
        new TCloudEffectVideoProfile(1280, 720, 24, 1600), /* withAudio = */ false);

// ③ Start the link
rt.start();

// ④ Capture thread: push every frame (pre-process it here if needed)
input.pushVideoFrame(frame);
```

#### 4.3.3 Receiving effect frames

```java
// ⑤ Implement TCloudEffectResultStreamListener
rt.setResultStreamListener(new TCloudEffectResultStreamListener() {
    @Override
    public void onVideoFrame(TCloudEffectVideoFrame frame) {
        // Effect frame. The frame is borrowed: it expires when the callback returns,
        // so copy it before any asynchronous use. Post-process it here (watermark, mixing),
        // then render it or plug it back into your own pipeline.
    }

    @Override
    public void onAudioFrame(TCloudEffectAudioFrame frame) {
        // Effect audio; only needed when withAudio=true
    }
});
```

#### 4.3.4 Ending

```java
rt.stop();      // ends the task and stops billing (idempotent)
input.stop();   // the handle expires; later pushes are silently dropped
```

> **Notes**
> - **The first frame decides readiness**: `CAPTURING` is entered only after the first video frame
>   arrives; if no frame arrives within 10 seconds, `MEDIA_ERROR` is reported.
> - **No automatic preview**: external input is not rendered into `cameraContainer`; render the raw
>   frames yourself if you need a local preview.
> - Callbacks run on an internal TRTC thread, **not the main thread**; do no heavy work inside them.
> - Only the `effectUserId` stream is delivered. Result audio is not played locally, so the host
>   never hears their own delayed voice.
> - End-to-end latency adds up: your own link + the TRTC round trip + AI processing. Leave headroom.

## 5. Main interfaces

| Interface | Description |
|---|---|
| `TCloudEffectRealtime.createRealtimeClient(options)` | Modes 1 and 3: the SDK owns the audio/video link |
| `client.createCameraInput(profile)` | Mode 1: capture the camera + microphone |
| `client.createExternalInput(profile, withAudio)` | Mode 3: the host pushes picture frames instead |
| `client.setResultStreamListener(listener)` | Mode 3: receive effect video and audio per frame |
| `TCloudEffect.createEffectClient(options)` | Mode 2: only creates the effect task; you own the audio/video |
| `client.updateEffect(options)` / `client.updateEffect(imageUrl, editingType)` | Switches the editing requirement and reference image; the object form is documented in 4.2.4 |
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

> **To keep your account secure, set the UserSig lifetime according to what your business needs.**

- The userSig authenticates **every request**, not just the one that creates the task.
- **You must** supply a provider through `rtcInfo.setUserSigProvider(...)` (static userSig fields
  are no longer accepted); the SDK calls it once before each request. Return a signature issued by
  your business server, cached locally and refreshed before expiry. Do not start network requests
  inside the callback:

```java
rtc.setUserSigProvider(userId -> sigCache.get(userId));   // return a cached value
```

> **Important**
> - It is called on the SDK's internal thread, **not the main thread**. Make it thread-safe
>   and non-blocking.
> - **Rotate the userSig before it expires.** Once it expires, keep-alive requests fail and
>   the service automatically ends the task and stops billing; the only option then is to
>   create a new task.
> - The longer the lifetime, the wider the window in which a leaked credential can be abused. The
>   SDK requires a provider instead of a static field precisely so that you can use a shorter
>   lifetime and rotate it while the session is running.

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

- `prompt`: a natural-language description, non-empty and at most 4096 characters; using it
  requires a non-legacy `model` (default is `EDITING_VU_V2`);
- `editingType`: a preset scenario; the server applies its built-in prompt.

`enhancePrompt` applies to the `prompt` path only; with `editingType` the server decides.
The XX model has no prompt enhancement: the SDK never sends this field for it.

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
| 2026-12-30 | 1.6.0 | Added the XX model `editing_xx_2_2` (enum value `3`): supports `prompt` and preset scenarios, 1 reference image only, no prompt enhancement; output resolution is sent as WxH pixel pairs in the orientation of the captured picture (720p → `1280x720` / `720x1280`, 1080p → `1920x1088` / `1088x1920`); the prompt length limit is now 4096 characters (4K).; added explicit orientation resolutions to `TCloudEffectResolution`: `720x1280` (portrait 720p), `1280x720` (landscape 720p), `1080x1920` (portrait 1080p), and `1920x1080` (landscape 1080p); `TCloudEffectClient` and `TCloudEffectRealtimeClient` map explicit values consistently (VU models fold them to `720p` / `1080p`; the XX model sends the matching pixel pair, with the 1080 tier aligned to `1088x1920` / `1920x1088`); the legacy `P720` / `P1080` values are deprecated but keep their existing behavior. |
| 2026-12-14 | 1.5.0 | Added prompt-based editing: `prompt`, `imageUrls` (0~2), `enhancePrompt`, `model`, `resolution`, mutually exclusive with `editingType`; reference images accept http(s) URLs only (removed `ssupload:`); `updateEffect` accepts an options object, and omitting `imageUrls` clears the reference image; removed `TCloudEffectEditingType.UNSPECIFIED` (unset is `null`); the SDK default model is now `editing_vu_v2` (used when `model` is unset; explicit `EDITING_VU_V1` keeps legacy behavior); the realtime link defaults to the TRTC sub-instance (`useSubCloud`, default `true`) without occupying the host TRTC main instance. |
| 2026-11-26 | 1.4.1 | Docs: added the "Integration Modes and the Two Links" section, clarifying the responsibilities and hand-off between the control plane and the realtime link, with sequence diagrams for Mode A / Mode B. No interface or behavior changes. |
| 2026-11-20 | 1.4.0 | Added the realtime pipeline: TRTC built in, input camera + microphone to render the AI-processed video + audio into `videoContainer`; the result audio is not played locally by default (to avoid echo); added `TCloudEffectRealtime`, `TCloudEffectVideoProfile` and error codes `CAMERA_PERMISSION_DENIED` / `MEDIA_ERROR`; **breaking change**: removed the static `anchorUserSig` / `effectUserSig` fields and setters — a short-lived signature must now be supplied through `userSigProvider`; control-plane envelope auth now uses `effectUserId` (host signatures no longer leave the client); added Android / iOS external input `createExternalInput` (custom capture).; added result-stream listener `setResultStreamListener` (video/audio; disables auto-rendering) |
| 2026-11-17 | 1.3.0 | Diagnostics: task logs carry a `[taskId=…]` prefix; failure logs include the error code and RequestId; `setLogger` now receives task-layer logs as well. |
| 2026-11-10 | 1.2.0-beta | Beta release: create, switch and end effect tasks, with unified state, error-code and update-result enums. |
| 2026-10-22 | 1.0.0 | First release |
