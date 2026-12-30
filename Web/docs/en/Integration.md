# Real-Time Editing Web SDK · Integration Guide

> **Last updated**: 2026-12-14　　**SDK version**: 1.5.0　　**Platform**: Web (browser)

This document is for **integrator developers**. It explains how to add real-time editing to your
own web page.

Interface parameters, return values, states, and error codes are described in the
**API Reference** (`docs/en/API.md` in the delivery package).

---

## 1. Overview

The Real-Time Editing SDK processes a live video stream in the cloud and pushes the **effect picture** back
into your real-time communication room under a separate identity, which you subscribe to and
render yourself.

Four capabilities are available:

| Capability | `editingType` enum member | Description |
|---|---|---|
| Style rendering | `TCloudEffectEditingType.STYLE_TRANSFER` | Applies the overall style of the reference image to the picture |
| Virtual outfit change | `TCloudEffectEditingType.VIRTUAL_TRYON` | Composites clothing from the reference image onto the person in the picture |
| Character replacement | `TCloudEffectEditingType.SUBJECT_REPLACEMENT` | Replaces the subject in the picture with the character from the reference image |
| Background replacement | `TCloudEffectEditingType.BACKGROUND_REPLACEMENT` | Replaces the background with the reference image |

### 1.1 Requirements

| Item | Requirement |
|---|---|
| Browser | A modern browser with WebRTC and ES Module support; the current and previous major version of each vendor is recommended |
| Origin | The page must be served over HTTPS or from `localhost` (browsers grant camera access only in a secure context) |
| Network | Public internet access is required; the reference image must be reachable by the service |
| Device | Camera permission must be granted |

### 1.2 Scope

The SDK offers two integration modes:

- **Built-in link integration**: the SDK has TRTC built in — input a camera + microphone and the AI-processed video +
  audio is rendered into `videoContainer`, with no need to integrate an RTC SDK yourself.
- **Self-built link integration**: the SDK handles only creating, switching, and ending an effect task; capture,
  publishing, subscribing, and rendering are handled by your own RTC capability (note: the current version only supports integration through the TRTC SDK).

In built-in link mode, joining, publishing, and subscribing are also handled by the RTC built into the SDK.
In self-built link mode, the SDK's scope is described in the table below:

| The Real-Time Editing SDK handles | The Real-Time Editing SDK does not handle |
|---|---|
| Creating the effect task, switching the reference image and effect type, ending the task | Joining a room, publishing, subscribing to and rendering video |
| Task state, billing start and stop | Camera and microphone capture and management |
| A single error callback | Any user interface (UI) |

In self-built link mode, the SDK meets your room layer at exactly one point: **`client.effectUserId`**. The effect picture
appears in your room under that identity; subscribe to it to receive the effect picture. The SDK does not bundle an RTC module; the RTC module is provided by the host and orchestrated by the SDK.

In the current version the service side connects through TRTC, and the examples use `trtc-sdk-v5`.

### 1.3 Integration Modes and Responsibilities

The following breaks the capabilities down and describes how the integration modes differ for each one.

The real-time editing capabilities fall into two modules:

- **Task management**: create, switch, and end effect tasks; maintain task state and billing.
- **Audio/video link**: capture, join the room, publish, subscribe to the effect picture, and render.

Task management is always handled by the real-time editing SDK.

The audio/video link has two integration modes, which differ as follows:

| Mode | Who owns the audio/video link | When to use |
|---|---|---|
| **Mode A: built-in link integration** | The SDK's built-in RTC | You want an out-of-the-box integration |
| **Mode B: self-built link integration** | Your own RTC | You already have an RTC stack |

#### 1.3.1 Responsibilities and Hand-off

| | Task management | Audio/video link |
|---|---|---|
| What it does | Create, switch, and end effect tasks; maintain state and billing | Capture, join, publish, subscribe, render |
| Credentials | `rtcInfo`: `appId` / `roomId` / `anchorId` / `effectUserId` + `userSigProvider` | Same |
| Mode A owned by | The SDK | The SDK's built-in RTC |
| Mode B owned by | The SDK | Your RTC |
| Hand-off | `client.effectUserId` (Mode B subscribes to it) | Handled inside Mode A |

`anchorId` is the host identity that publishes the input stream. `effectUserId` is the effect-picture
identity that publishes after the task goes live. Both `userSig` values are issued by your business server
and fetched per identity through `userSigProvider(userId)` (the SDK does not accept a static `userSig` field).

#### 1.3.2 Mode A: Built-in Link Integration (Recommended)

Use `TCloudEffectRealtime`; the SDK handles capture, joining, publishing, task creation, subscription,
and rendering internally. You only provide the input and the result container.

#### 1.3.3 Mode B: Self-Built Link Integration

The SDK owns only the effect task. You join and publish as `anchorId` with your own business RTC, then subscribe to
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
    participant TRTC as RTC SDK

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
| RTC application | Obtain your application's `SDKAppID` and SDK secret key from the TRTC console ("Application Management → Application Info → Application Overview → SDK Secret Key"), used to publish and subscribe.<br />**Important:** the application must be added to the Linux allowlist first; otherwise no effect picture is produced. Submit a ticket in the Tencent Cloud console or contact technical support to enable it |
| Reference image | A **publicly reachable** `http(s)` image URL used to generate the effect |

---

## 3. Getting the SDK

### 3.1 Install

```bash
npm i ./sdk/tcloud-effect-web-1.5.0.tgz
```

### 3.2 Import

```js
import { TCloudEffect, TCloudEffectUpdateResult } from 'tcloud-effect-web'
```

Or reference the single-file build directly:

```html
<script type="module">
  import { TCloudEffect } from './sdk/tcloud-effect-web.js'
</script>
```

---

## 4. Quick start

> See 1.3 for the responsibilities and choice between the two modes.

The SDK offers two integration modes:

- **Built-in link integration (recommended)**: RTC built in — input a camera + microphone and the AI-processed video +
  audio is rendered into `videoContainer` (see 4.1).
- **Self-built link integration**: the SDK only handles the effect task; you join, publish, and subscribe with RTC (see 4.2).

Both modes support two kinds of editing request: `prompt` (recommended) or an `editingType` preset scenario; see 6.2 for usage. The examples below keep the older style so that existing code can be compared easily.

### 4.1 Quick start (built-in link integration · recommended)

```js
import TRTC from 'trtc-sdk-v5'
import {
  TCloudEffectRealtime,
  TCloudEffectRealtimeOptions,
  TCloudEffectRtcInfo,
  TCloudEffectRealtimeState,
  TCloudEffectErrorCodeName,
  TCloudEffectEditingType,
  TCloudEffectVideoProfile,
} from 'tcloud-effect-web'

const CAPTURE = new TCloudEffectVideoProfile({ width: 1280, height: 720, frameRate: 24, bitrate: 1600 })

async function start({ appId, secret, roomId, imageUrl }) {
  const anchorId = `push_${roomId}`           // anchor identity
  const effectUserId = `ai_${roomId}_a1b2`    // effect picture identity
  // Short-lived signatures signed by your business server, refreshed before expiry
  const sigCache = new Map()

  // Built-in link integration: RTC is built in — join / publish / create / subscribe / render happen inside the SDK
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
    videoContainer: '#remoteStage',   // the AI result is rendered here
    cameraContainer: '#localStage',   // local preview (optional)
    trtcSdk: TRTC,                    // inject the TRTC module; omitted → window.TRTC
  }))

  rt.setOnErrorListener((message, error) =>
    console.error('[realtime]', message, TCloudEffectErrorCodeName(error.code)))
  rt.setOnStateChangeListener((state) => {
    if (state === TCloudEffectRealtimeState.LIVE) { /* live (billing starts) */ }
  })

  // Chained: capture first, then the SDK joins → publishes → creates the task → subscribes
  rt.createCameraInput(CAPTURE).start()

  return rt
}
```

> Capture and start are **synchronous and state-driven**: both return the client (no Promise).
> Success is observed through `setOnStateChangeListener` (`CAPTURING` / `LIVE`); failures go only
> through `setOnErrorListener`.

To end the pipeline:

```js
rt.stop()   // ends and stops billing (idempotent)
```

**External input**: without opening the camera or microphone, use your own tracks (canvas, screen
share, file, custom capture, etc.). Just replace `createCameraInput` with `createExternalInput`; the
rest of the pipeline is identical:

```js
// Assume you already have a video track (and an optional audio track)
const { videoTrack, audioTrack } = mySource   // custom capture / canvas / screen share, etc.

rt.createExternalInput({ videoTrack, audioTrack }).start()  // audioTrack is optional
```

### 4.2 Quick start (self-built link integration)

The example below uses your own RTC for the audio/video link; the Real-Time Editing SDK handles task management only. The current version can only be used together with TRTC.

```js
import TRTC from 'trtc-sdk-v5'
import { TCloudEffect, TCloudEffectUpdateResult } from 'tcloud-effect-web'

// Capture must be set explicitly — see section 6
const CAPTURE = { width: 1280, height: 720, frameRate: 24, bitrate: 1600 }

async function start({ appId, secret, roomId, imageUrl }) {
  const anchorId = `push_${roomId}`      // host identity — the one you publish under
  const effectUserId  = `ai_${roomId}_a1b2`   // identity of the effect picture — you choose it

  // ---- step 1: join the room and publish ----
  const trtc = TRTC.create()
  await trtc.enterRoom({
    sdkAppId: Number(appId),
    userId: anchorId,
    userSig: signUserSig({ appId, secret, userId: anchorId }),
    strRoomId: roomId,                   // string room ID
    autoReceiveAudio: false,
    autoReceiveVideo: false,
  })
  await trtc.startLocalVideo({
    view: document.querySelector('#localStage'),
    publish: false,
    option: { profile: CAPTURE, mirror: false },
  })

  // turn publishing on and wait until it really starts
  const published = new Promise((resolve) => {
    trtc.on(TRTC.EVENT.PUBLISH_STATE_CHANGED, (e) => {
      if (e.mediaType === 'video' && e.state === 'started') resolve()
    })
  })
  await trtc.updateLocalVideo({ publish: true })
  await Promise.race([
    published,
    new Promise((_, reject) => setTimeout(
      () => reject(new Error('Publishing did not start — fix publishing before creating the task')), 15000)),
  ])

  // ---- step 2: create the effect task ----
  // TCloudEffectOptions / TCloudEffectRtcInfo are classes; TCloudEffect.createEffectClient accepts class instances only.
  // Set listeners first, then call start(); ACTIVE on setOnStateChangeListener means live.
  // sigCache is filled with short-lived signatures from your business server, refreshed before expiry.
  const sigCache = new Map()
  const client = TCloudEffect.createEffectClient(new TCloudEffectOptions({
    rtcInfo: new TCloudEffectRtcInfo({
      appId,
      roomId,
      anchorId,
      effectUserId,
      userSigProvider: (userId) => sigCache.get(userId) ?? '',
    }),
    imageUrl,
    editingType: TCloudEffectEditingType.VIRTUAL_TRYON,
    moderationLevel: TCloudEffectModerationLevel.STRICT,
    region: TCloudEffectRegion.GLOBAL, // optional: service region, defaults to CN (mainland China); must set GLOBAL explicitly for overseas services
  }))

  client.setOnErrorListener((message, error) =>
    console.error('[effect]', message, TCloudEffectErrorCodeName(error.code)))
  client.setOnStateChangeListener((state) => {
    console.log('[effect] state:', TCloudEffectTaskStateName(state))
    if (state === TCloudEffectTaskState.ACTIVE) { /* live (billing starts): subscribe the picture */ }
  })
  client.start()

  // ---- step 3: subscribe to the effect picture ----
  const subscribe = () => trtc.startRemoteVideo({
    userId: client.effectUserId,
    streamType: TRTC.TYPE.STREAM_TYPE_MAIN,
    view: document.querySelector('#remoteStage'),
    option: { fillMode: 'contain', mirror: false },
  })
  trtc.on(TRTC.EVENT.REMOTE_VIDEO_AVAILABLE, ({ userId }) => {
    if (userId === client.effectUserId) subscribe()
  })
  subscribe().catch(() => { /* not in the room yet — normal; the event above covers it */ })

  return { trtc, client }
}
```

Ending the task:

```js
client.stop()                                       // sends the stop request; observe 'ended'
await trtc.stopRemoteVideo({ userId: client.effectUserId })
await trtc.stopLocalVideo()
await trtc.exitRoom()
trtc.destroy()                                          // releases the camera
```

---

## 5. Integration flow

> The flow below applies to Mode B (self-built link integration). In Mode A (built-in link integration), the SDK handles joining, publishing, and subscription internally.

### 5.1 Steps

```
① join the room and start publishing (confirm it really started)
② create the effect task            ← billing starts when setOnStateChangeListener reaches ACTIVE
③ subscribe to the effect picture (client.effectUserId)
```

### 5.2 Order

> **Important**
> The service pulls the stream of the host identity (`anchorId`) as its input. After the task goes
> live (`ACTIVE`), the backend waits for a video uplink for about 15 seconds; if no uplink arrives
> within that window, the backend automatically closes the session — during which there is no
> effect picture. So publish first, then create the task; if you create first, start publishing
> within about 15 seconds.

Publishing counts as started when the publish state event reports it as started, not when the
publish call returns.

### 5.3 Subscribing to the effect picture

> **Important**
> Keep both discovery paths:
>
> 1. Listen for the remote-video-available event and subscribe when it matches
>    `client.effectUserId`;
> 2. Subscribe once explicitly after the task has been created.
>
> The effect picture identity is an ordinary room user — **it never appears in the user list or
> in join/leave events**, so the remote-video event is the only way to discover it. And because
> you join first, that event may have already fired before you attached the listener. The effect
> picture joins the room and starts publishing shortly after the task goes live, so a failed
> first subscribe is expected.

---

## 6. Best practices

### 6.1 Set the capture profile explicitly

The aspect ratio of the effect picture follows your input; the resolution is decided by the
service. If the capture aspect ratio does not match the display area, the picture shows black
bars.

> **Important**
> Do not rely on your RTC SDK's default capture profile. TRTC's default, for example, is
> 640×480 (4:3), 15fps, 500kbps — not the 16:9 one might assume. Set the capture profile to
> match your display area, and derive the display area's aspect ratio from the **actual**
> captured size so the picture is not stretched when a camera cannot deliver the requested
> profile.

### 6.2 Reference images and editing request

**Reference images**

| Form | Supported | Notes |
|---|---|---|
| Public URL `https://…/ref.png` | Yes | **Recommended.** Reusable across sessions; up to 2 images, each URL up to 2048 characters |
| `ssupload:?id=…` | No | The new protocol accepts http(s) URLs only |
| `data:image/…;base64,…` | No | Inline images exceed the request body limit |
| `blob:` / `file:` | No | The service cannot reach local addresses |

An invalid reference image makes `TCloudEffect.createEffectClient` throw `INVALID_REQUEST` immediately;
when switching, `updateEffect` returns `REJECTED`.

**Editing request**

When creating, exactly one editing request must be provided. When updating, at most one may be provided; omitting both keeps the last editing request that took effect:

- `prompt`: a natural-language description, non-empty and up to 1000 characters; the default model is v2, so it works directly; unsupported only when the legacy `model` is set explicitly;
- `editingType`: a preset scenario; the service applies its built-in prompt.

`enhancePrompt` only takes effect on the `prompt` path; with `editingType`, the service decides per scenario whether to enhance.

```js
// Prompt
new TCloudEffectOptions({
  rtcInfo,
  prompt: 'Turn the background into snowy mountains while preserving human motion',
  model: TCloudEffectModel.EDITING_VU_V2,
  imageUrls: ['https://example.com/ref-1.png'], // 0–2 images, optional
})

// Preset scenario (compatible with older calls)
new TCloudEffectOptions({
  rtcInfo,
  imageUrl: 'https://example.com/ref.png',
  editingType: TCloudEffectEditingType.VIRTUAL_TRYON,
})
```

### 6.3 Billing and ending

- Billing starts when the task **goes live** — that is, when `setOnStateChangeListener` reports `TCloudEffectTaskState.ACTIVE`
  (`TCloudEffect.createEffectClient(...)` returning synchronously only assembles the client; it does not start the stream, and billing has not begun).
- `client.stop()` is the **only** way to end the task and stop billing. It is idempotent.
- When the page is closed or reloaded, the SDK attempts to end the task but cannot guarantee
  delivery; the service ends the task and stops billing after the keep-alive timeout.
- The task ends automatically when the per-session limit is reached (currently **5 minutes** by default) and `remainingSeconds` reaches
  zero). Create a new task to continue.

### 6.4 Switching effects

- Use `updateEffect` to change the editing effect / reference images:

  ```js
  client.updateEffect({
    prompt: 'Add cyberpunk neon lighting while preserving human motion',
    imageUrls: ['https://example.com/ref-2.png'],
  })
  ```

- `prompt` and `editingType` are **pick-one**; when both are omitted, the last editing request that took effect is kept;
- **Omitting `imageUrls` = no reference image this time (cleared)**; `[]` also clears; an array replaces them;
- **The switch result is not reported through a callback**: `ACCEPTED` only means the request
  was sent; failures are reported through `setOnErrorListener`. Do not resend just because no
  receipt arrived — that triggers the switch twice.
- The switch has taken effect when **the picture changes**.

### 6.5 Lifetime of the userSig

- The userSig authenticates **every request**, not just the one that creates the task.
- **You must** supply `rtcInfo.userSigProvider` (see section 3.3.1 of the API reference); static
  userSig fields are no longer accepted. The SDK calls it before each request.
- Return a **short-lived** signature (5–10 minutes recommended), cached on your side and refreshed
  before expiry. Do not start network requests inside the callback (keep-alive fires every 10 s).

> **Important**
> Rotate the userSig before it expires. Once it expires, keep-alive requests fail and the service
> automatically ends the task and stops billing; the only option then is to create a new task.

### 6.6 Service region

`region` on `TCloudEffectOptions` is optional and selects the service backend:

- `TCloudEffectRegion.CN` (default): the mainland China backend.
- `TCloudEffectRegion.GLOBAL`: the global backend.

Use the default for mainland China; for overseas services you **must explicitly set** `GLOBAL` (otherwise the mainland China backend is used). The endpoint is built into
the SDK — no extra configuration is needed.

---

## 7. FAQ

| Symptom | Likely cause | What to do |
|---|---|---|
| Task closes automatically about 15 seconds after going live | No video uplink within 15 seconds after going live | Publish first, or start publishing within 15 s (5.2) |
| Task created, but the effect picture never arrives | Subscribing to an identity other than `client.effectUserId` | Check the identity and both discovery paths (5.3) |
| The picture has not appeared yet after creation | The effect pipeline is initializing | Normal: the state is `INITIALIZING` right after creation; wait for `ACTIVE` |
| The picture has black bars | Capture aspect ratio does not match the display area | Set the capture profile explicitly (6.1) |
| Switching effects has no effect | The task is not in the `ACTIVE` state | Check the `updateEffect` return value; if `NOT_READY`, queue and retry |
| `INVALID_REQUEST` | Missing or malformed parameters | Check the reference image URL and identity format (letters, digits, underscore, hyphen; up to 32 characters) |
| `SIGNATURE_INVALID` | The signature returned by `userSigProvider` is incorrect or expired, or the system clock deviates too far | Check that the provider returns a valid signature for the **host** identity and is not empty; check the system clock of the runtime environment |
| The effect stops mid-session with no error | The userSig expired during the session | Renew it in advance inside `userSigProvider` (6.5); do not wait for the error |
| `SERVICE_UNAVAILABLE` or `RESOURCE_UNAVAILABLE` | Temporary service-side problem | Retry later; see `error.retryable` |

---

## 8. Appendix: terminology

| Term | Meaning |
|---|---|
| Effect task | One lifecycle unit of real-time editing. Billing starts when it is created and stops when it ends |
| Host identity (`anchorId`) | The identity you publish under; the service pulls its stream as input |
| Effect picture identity (`effectUserId`) | The identity of the effect result inside the room; subscribe to it to receive the picture |
| Reference image | The image used to generate the effect; must be publicly reachable |
| Task management | Creating, switching, and ending the effect task |
| Audio/video link | Capture, publishing, subscribing, and rendering of audio and video |

---
