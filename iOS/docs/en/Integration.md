# Real-Time Editing SDK for iOS · Integration

> **Last updated**: 2026-12-30　　**SDK version**: 1.6.0　　**Platform**: iOS 12.0 or later

This document is for developers integrating the real-time editing capability into an iOS app.
For parameters, return values, states, and error codes, see `API.md`.

---

## 1. Overview

Real-time editing processes your live audio/video picture in the cloud, produces one **effect
picture**, and pushes it into your real-time communication room under a separate identity.
You subscribe to that identity and render it.

Four capabilities are available:

| Capability | `editingType` enum member | Description |
|---|---|---|
| Style rendering | `TCloudEffectEditingTypeStyleTransfer` | Applies the overall style of the reference image |
| Virtual try-on | `TCloudEffectEditingTypeVirtualTryon` | Composes clothing from the reference image onto the person |
| Subject replacement | `TCloudEffectEditingTypeSubjectReplacement` | Replaces the subject with the one in the reference image |
| Background replacement | `TCloudEffectEditingTypeBackgroundReplacement` | Replaces the background with the reference image |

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

TRTC is provided by the host (the SDK only references it at compile time); any API-compatible
version works.

> The built-in link uses a TRTC sub-cloud instance by default (`useSubCloud = YES`), so the host's
own TRTC main instance is not occupied and can run its own room at the same time. Set
`useSubCloud` to `NO` only when the host does not use the TRTC main instance.

### 1.2 Requirements

| Item | Requirement |
|---|---|
| OS | iOS 12.0 or later |
| Language | Objective-C; Swift projects use a bridging header |
| Architectures | Device `arm64`; simulator `arm64` / `x86_64` |
| Network | Public internet access; the reference image must be reachable by the service |
| Third-party dependencies | **None** (system Foundation and NSURLSession only) |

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
identity that publishes after the task goes live. Both `userSig` values are issued by your business server and fetched per identity through `userSigProvider(userId)` (the SDK does not accept a static `userSig` property).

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
    App->>SDK: createCameraInput + start

    SDK-->>App: onStateChange(Capturing / Live)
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
| Reference image | Up to 2 **publicly reachable** `http(s)` image URLs (up to 2 for VU V2; at most 1 for VU V1 and the XX model `editing_xx_2_2`; http(s) only; `ssupload:` / base64 / local files are not accepted) used to generate the effect |

---

## 3. Getting the SDK

**Manual**

Drag `TCloudEffect.xcframework` into your project and confirm it is linked under
**Target → General → Frameworks, Libraries, and Embedded Content**.

---

## 4. Quick start

> See 1.3 for the responsibilities and choice between the two modes. Built-in link integration comes first, then self-built link integration.

### 4.1 Quick start (built-in link integration · recommended)

If you do not want to wire RTC yourself, use `TCloudEffectRealtime`: camera + microphone in, the
AI-processed video + audio rendered into the containers you provide.

```objc
TCloudEffectRealtimeOptions *options = [[TCloudEffectRealtimeOptions alloc] init];
options.rtcInfo = rtcInfo;
[options setPrompt:@"Turn the background into a snowy mountain, keep the person and motion"]; // exactly one of prompt / editingType
[options setModel:TCloudEffectModelEditingVuV2];                  // default is v2; may also be set explicitly
[options setImageUrls:@[@"https://example.com/ref-1.png"]];       // optional, 0~2 images
options.videoContainer = resultView;     // the AI result is rendered here
options.cameraContainer = previewView;   // local preview (optional)

TCloudEffectRealtimeClient *rt = [TCloudEffectRealtime createRealtimeClient:options];
rt.onErrorListener = ^(NSString *message, TCloudEffectError *error) {
    NSLog(@"%@ %@", message, TCloudEffectErrorCodeName(error.code));
};
rt.onStateChangeListener = ^(TCloudEffectRealtimeState state) {
    if (state == TCloudEffectRealtimeStateLive) { /* live (billing starts) */ }
};

[[rt createCameraInput:[[TCloudEffectVideoProfile alloc] initWithWidth:1280
                                                               height:720
                                                            frameRate:24
                                                              bitrate:1600]] start];

// stop
[rt stop];
```

> `createCameraInput:` / `start` both **return the client synchronously**: success is observed
> through the state listener (`Capturing` / `Live`); failures go only through `onErrorListener`.
> Request permissions in the host app first; the SDK only checks and reports
> `CAMERA_PERMISSION_DENIED`. Built-in link integration requires `TXLiteAVSDK_TRTC` in your Podfile.

**External input (custom capture)**: to avoid the camera / microphone, use
`[rt createExternalInput:withAudio:]` instead of `createCameraInput:`, then push `CVPixelBuffer`
frames (NV12 / 32BGRA) at the target frame rate. `Capturing` starts only after the first video
frame; `cameraContainer` is **not previewed automatically** — render your own source if needed.

**Result stream**: `[rt setResultStreamListener:]` delivers the AI output as video/audio frames;
setting it stops auto-rendering. Frames are borrowed and invalid after the callback.

---

### 4.2 Quick start (self-built link integration)

#### 4.2.1 Order

```
① Join the room and start publishing (confirm publishing really started)
② Create the effect task          ← billing starts when the task goes live (Active)
③ Subscribe to client.getEffectUserId()
```

> **Important**
> The service pulls the host's stream as its input. After the task goes live, the backend waits
> for a video uplink for about 15 seconds; if no uplink arrives within that window, the backend
> automatically closes the session — during which there is no effect picture. So publish first,
> then create the task; if you create first, start publishing within about 15 seconds.

#### 4.2.2 Creating a task

```objc
#import <TCloudEffect/TCloudEffect.h>

TCloudEffectRtcInfo *rtc = [[TCloudEffectRtcInfo alloc]
    initWithAppId:appId
           roomId:roomId
         anchorId:anchorId
     effectUserId:effectUserId
  userSigProvider:^NSString *(NSString *userId) {
      return cachedSigFor(userId);   // short-lived signature from your business server
  }];

// Option 1: natural-language prompt (recommended)
TCloudEffectOptions *options = [[TCloudEffectOptions alloc] init];
options.rtcInfo = rtc;
[options setPrompt:@"Turn the background into a snowy mountain, keep the person and motion"]; // exactly one of prompt / editingType
[options setModel:TCloudEffectModelEditingVuV2];                  // default is v2; may also be set explicitly
[options setImageUrls:@[@"https://example.com/ref-1.png"]];       // optional, 0~2 images
options.moderationLevel = TCloudEffectModerationLevelStrict;
options.region = TCloudEffectRegionGlobal; // optional: defaults to TCloudEffectRegionCN (mainland China); must set Global explicitly for overseas services

// Option 2: preset scenario (legacy call still works)
// TCloudEffectOptions *options = [[TCloudEffectOptions alloc]
//     initWithRtcInfo:rtc
//            imageUrl:@"https://example.com/ref.png"
//         editingType:TCloudEffectEditingTypeVirtualTryon
//     moderationLevel:TCloudEffectModerationLevelStrict];

// create only assembles; set listeners/logging first, then start
self.client = [TCloudEffect createEffectClient:options];
[self.client setOnErrorListener:^(NSString *message, TCloudEffectError *error) {
    NSLog(@"[effect] %@ %ld", message, (long)error.code);
}];
[self.client setOnStateChangeListener:^(TCloudEffectTaskState state) {
    if (state == TCloudEffectTaskStateActive) {
        // live (billing start): subscribe to the effect picture
        [self subscribeEffect:self.client.getEffectUserId()];
    }
}];
[self.client start];
```

> **Important**
> Going live is **asynchronous and not immediate**: the service must initialize the effect
> pipeline first. During that time `setOnStateChangeListener:` first reports
> `TCloudEffectTaskStateInitializing`, which is normal.

#### 4.2.3 Subscribing to the effect picture

```objc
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

Object form (recommended):

```objc
TCloudEffectUpdateOptions *update = [[TCloudEffectUpdateOptions alloc] init];
[update setPrompt:@"Add cyberpunk neon lighting while keeping the person and motion"]; // exactly one of prompt / editingType
[update setImageUrls:@[@"https://example.com/ref-2.png"]];
TCloudEffectUpdateResult result = [client updateEffectWithOptions:update];
switch (result) {
    case TCloudEffectUpdateResultAccepted: break;   // request sent
    case TCloudEffectUpdateResultNotReady: break;   // not live yet — queue and retry
    case TCloudEffectUpdateResultRejected: break;   // local validation failed
    case TCloudEffectUpdateResultReleased: break;   // task already ended
}
```

The legacy positional form is still supported:

```objc
TCloudEffectUpdateResult result = [client updateEffect:newImageUrl
                                                       editingType:TCloudEffectEditingTypeStyleTransfer];
```

> **Important**
> - Set at most one of `prompt` / `editingType`; if neither is set, the last applied editing
>   requirement is reused.
> - **Leaving `imageUrls` unset (`nil`) clears the reference image**; an empty array also
>   clears; an array replaces.
> - `TCloudEffectUpdateResultAccepted` only means the request was accepted. The switch result is
>   not reported through a separate callback; failures are reported through
>   `setOnErrorListener:`. Do not resend just because no receipt arrived — that triggers the
>   switch twice. The switch has taken effect when **the picture changes**.

#### 4.2.5 Ending a task

```objc
[client stop];
// the stop request has been sent; completion = onStateChangeListener receives Ended
```

## 5. Main interfaces

| Interface | Description |
|---|---|
| `+[TCloudEffectRealtime createRealtimeClient:]` | Realtime: camera + microphone → AI video/audio |
| `+[TCloudEffect createEffectClient:]` | Creates an effect task |
| `-[TCloudEffectClient updateEffectWithOptions:]` | Object form to switch the editing requirement and reference images |
| `-[TCloudEffectClient updateEffect:editingType:]` | Legacy positional form to switch the reference image and editing type |
| `-[TCloudEffectClient stop]` | Sends the stop request (idempotent); completion = `Ended` |

**Read-only properties of `TCloudEffectClient`**

| Property | Description |
|---|---|
| `taskId` | Task identifier, an opaque string |
| `effectUserId` | Identity of the effect picture inside the room |
| `remainingSeconds` | Seconds remaining; `0` before the task goes live, which does **not** mean there is no limit |

State and error come only from callbacks: `onStateChangeListener` and `onErrorListener`. The error
object is a `TCloudEffectError` (subclasses `NSError`): read `error.code` / `error.isRetryable` /
`error.detail` directly.

---

## 6. Best practices

### 6.1 Lifetime of the userSig

- The userSig authenticates **every request**, not just the one that creates the task.
- **You must** supply a provider block through `rtc.userSigProvider` (static userSig properties
  are no longer accepted); the SDK calls it once before each request. Return a **short-lived**
  signature (5–10 minutes recommended) from your business server, cached locally and refreshed
  before expiry. Do not start network requests inside the block:

```objc
rtc.userSigProvider = ^NSString *(NSString *userId) {
    return cachedSigFor(userId);   // return a cached value
};
```

> **Important**
> - It is called on the SDK's internal serial queue, **not the main thread**. Make it
>   thread-safe and non-blocking.
> - **Rotate the userSig before it expires.** Once it expires, keep-alive requests fail and
>   the service automatically ends the task and stops billing; the only option then is to
>   create a new task.

### 6.2 Reference images and editing requirements

**Reference images**

| Form | Supported | Note |
|---|---|---|
| Public URL `https://…/ref.png` | Yes | **Recommended**; reusable across sessions; up to 2 images for VU V2, at most 1 for VU V1 and the XX model; each at most 2048 characters |
| `ssupload:?id=…` | No | The new protocol accepts http(s) URLs only |
| `data:image/…;base64,…` | No | Inline images exceed the request body limit |
| `blob:` / `file:` / local file or Photos asset | No | The service cannot reach local addresses |

An invalid reference image makes `createEffectClient:` return `nil`; when switching images,
`updateEffect` returns `Rejected`.

**Editing requirements**

Creation must provide exactly one editing requirement; an update may provide at most one, and
omitting both reuses the last applied requirement:

- `prompt`: a natural-language description, non-empty and at most 4096 characters; supported by the default `TCloudEffectModelEditingVuV2` (VU V2) and `TCloudEffectModelEditingXx22` (XX model), rejected only when explicitly setting legacy `TCloudEffectModelEditingVuV1`;
- `editingType`: a preset scenario; the server applies its built-in prompt.

`enhancePrompt` applies to the `prompt` path only; with `editingType` the server decides. The XX model (`editing_xx_2_2`) does not offer prompt enhancement (ignored when set), accepts at most 1 reference image, and maps output resolution to `WxH` pixel pairs by orientation (see `API.md` 3.5.1 / 3.5.2).

```objc
// Prompt form (recommended)
TCloudEffectOptions *options = [[TCloudEffectOptions alloc] init];
options.rtcInfo = rtcInfo;
[options setPrompt:@"Turn the background into a snowy mountain, keep the person and motion"];
[options setModel:TCloudEffectModelEditingVuV2];
[options setImageUrls:@[@"https://example.com/ref-1.png"]]; // 0~2, optional

// Preset scenario form (legacy call still works)
TCloudEffectOptions *legacyOptions = [[TCloudEffectOptions alloc]
    initWithRtcInfo:rtcInfo
           imageUrl:@"https://example.com/ref.png"
        editingType:TCloudEffectEditingTypeVirtualTryon
    moderationLevel:TCloudEffectModerationLevelStrict];
```

### 6.3 Billing and ending

- Billing starts when the task **goes live** (`TCloudEffectTaskStateActive`).
- `stop:` is the only way to end a task and stop billing; it is idempotent.
- If the app is reclaimed in the background or the process is killed, the SDK **cannot
  guarantee** the stop request is delivered; the service ends the task and stops billing once
  the keep-alive timeout elapses.
- The task ends automatically when the per-session limit is reached (currently **5 minutes** by default) (`remainingSeconds`
  reaches zero).

### 6.4 Service region

`TCloudEffectOptions.region` is optional and selects the service backend:

- `TCloudEffectRegionCN` (default): the mainland China backend.
- `TCloudEffectRegionGlobal`: the global backend.

Use the default for mainland China; for overseas services you **must explicitly set** `TCloudEffectRegionGlobal` (otherwise the mainland China backend is used). The endpoint is
built into the SDK — no extra configuration is needed.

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
| Task created, but the effect picture never arrives | Subscribing to an identity other than `client.getEffectUserId()` | Check the identity and both discovery paths (4.2.3) |
| The picture has black bars | Capture aspect ratio does not match the display area | Set the capture profile explicitly |
| The effect stops mid-session | The userSig expired during the session | Renew it in advance inside `userSigProvider` (6.1) |
| Switching effects has no effect | The task is not `TCloudEffectTaskStateActive` | Check the `updateEffect` result; if `NOT_READY`, queue and retry |

---

## 9. Changelog

| Date | Version | Notes |
|---|---|---|
| 2026-12-30 | 1.6.0 | Added the XX model `TCloudEffectModelEditingXx22` (`editing_xx_2_2`, enum value `3`): supports prompts and preset scenarios, at most 1 reference image, and no prompt enhancement; added 4 explicit orientation values to `TCloudEffectResolution` (`720x1280` / `1280x720` / `1080x1920` / `1920x1080`), deprecating legacy `P720` / `P1080` while keeping compatibility (XX model outputs `1280x720` / `720x1280` / `1920x1088` / `1088x1920` by orientation); increased prompt length limit to `4096` characters. |
| 2026-12-14 | 1.5.0 | Added prompt-based editing: `prompt`, `imageUrls` (0~2), `enhancePrompt`, `model`, `resolution`; `prompt` and `editingType` are mutually exclusive; removed `TCloudEffectEditingTypeUnspecified`; reference images now accept http(s) URLs only (removed `ssupload:`); `updateEffect` gained the object form `TCloudEffectUpdateOptions`, and leaving `imageUrls` unset clears the reference image. |
| 2026-11-26 | 1.4.1 | Docs: added the "Integration Modes and the Two Links" section, clarifying the responsibilities and hand-off between the control plane and the realtime link, with sequence diagrams for Mode A / Mode B. No interface or behavior changes. |
| 2026-11-20 | 1.4.0 | Added the realtime pipeline: TRTC built in, input camera + microphone to render the AI-processed video + audio into `videoContainer`; the result audio is not played locally by default (to avoid echo); added `TCloudEffectRealtime`, `TCloudEffectVideoProfile` and error codes `CAMERA_PERMISSION_DENIED` / `MEDIA_ERROR`; **breaking change**: removed the static `anchorUserSig` / `effectUserSig` fields and setters — a short-lived signature must now be supplied through `userSigProvider`; control-plane envelope auth now uses `effectUserId` (host signatures no longer leave the client); added Android / iOS external input `createExternalInput` (custom capture).; added result-stream listener `setResultStreamListener` (video/audio; disables auto-rendering) |
| 2026-11-17 | 1.3.0 | Diagnostics: task logs carry a `[taskId=…]` prefix; failure logs include the error code and RequestId; `setLogger` now receives task-layer logs as well. |
| 2026-11-10 | 1.2.0-beta | Beta release: create, switch and end effect tasks, with unified state, error-code and update-result enums. |
| 2026-10-22 | 1.0.0 | First release |
