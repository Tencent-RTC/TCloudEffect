# Real-Time Editing Web SDK · Integration Guide

> **Last updated**: 2026-12-30　　**SDK version**: 1.6.0　　**Platform**: Web (browser)

This document is for **integrator developers**. It explains how to add real-time editing to your
own web page.

Interface parameters, return values, states, and error codes are described in the
**API Reference** (`docs/API.md` in the delivery package).

---

## 1. Overview

The Real-Time Editing SDK processes a live video stream in the cloud and pushes the **effect picture** back
into an RTC room under a separate identity. Whether the SDK subscribes and renders that picture for
you, or you do it yourself, depends on the integration mode you pick (see 1.2).

There are two ways to specify the editing requirement. Exactly **one** of them is used when creating
or switching an effect:

**Option 1: a preset scenario (`editingType`)**

Four preset scenarios:

| Capability | `editingType` enum member | Description |
|---|---|---|
| Style rendering | `TCloudEffectEditingType.STYLE_TRANSFER` | Applies the overall style of the reference image to the picture |
| Virtual try-on | `TCloudEffectEditingType.VIRTUAL_TRYON` | Composites clothing from the reference image onto the person in the picture |
| Subject replacement | `TCloudEffectEditingType.SUBJECT_REPLACEMENT` | Replaces the subject in the picture with the one from the reference image |
| Background replacement | `TCloudEffectEditingType.BACKGROUND_REPLACEMENT` | Replaces the background with the reference image |

**Option 2: a natural-language prompt (`prompt`)**

Describe the intended picture in one sentence, without being limited to a preset scenario:

```js
options.prompt = 'Turn the background into a snowy mountain, keep the person and motion'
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
| (1) Capture | Obtain the camera / microphone picture, or a track you produce yourself | The SDK or you |
| (2) Join | Join the RTC room as the **host identity** `anchorId` | The SDK or you |
| (3) Publish | Send the picture upstream as the input of the cloud AI | The SDK or you |
| (4) **Cloud AI processing** | Produce one **AI-processed picture** from the reference images or the prompt | **Always the SDK and the cloud** |
| (5) Subscribe | Receive the effect picture published under the **effect identity** `effectUserId` | The SDK or you |
| (6) Render | Display the effect picture, or process it further | The SDK or you |

Only stage (4) is always owned by this SDK and the cloud. Who owns the other five stages depends on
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
| No real-time audio/video capability yet; you want results fast | **Mode 1: full-link quick integration** (1.3.1) | (1) - (6), all of them |
| Already using TRTC; you want to add effects to an existing room | **Mode 2: integrate into an existing TRTC room** (1.3.2) | (4) only |
| You produce and render the picture yourself, or you need to process it before/after the AI | **Mode 3: integrate as a frame processor** (1.3.3) | (2) (3) (4) (5); you own (1) and (6) |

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
| Inject the TRTC module (`trtcSdk` or `window.TRTC`) | Publish timing, subscription retries, error normalization |

Best for: utility pages, virtual try-on / try-makeup previews, effect validation and PoCs.

#### 1.3.2 Mode 2: Integrate Into an Existing TRTC Room

Use `TCloudEffect`. The SDK only creates, switches and ends the effect task; joining, publishing,
subscription and rendering stay in your existing TRTC code. The two sides meet through a room identity.

The single point of contact with your room layer is **`client.effectUserId`**. The effect picture
appears in your room under that identity; subscribe to it to receive it.

| What you do | What the SDK does for you |
|---|---|
| Join as `anchorId`, publish, confirm publishing started | Create, switch and end the effect task |
| Subscribe to `client.effectUserId` and render | Track task state, start and stop billing |
| Honour the 15-second uplink timing from 1.1 yourself | Report errors through one callback |

Best for: live streaming, co-hosting and interactive entertainment already in production — the effect
picture enters the **existing room**, so other viewers and cloud recording can see it too.

#### 1.3.3 Mode 3: Integrate as a Frame Processor

Also uses `TCloudEffectRealtime`, but the input becomes your own track and the output is handed back
to you: replace `createCameraInput(profile)` with `createExternalInput({ videoTrack, audioTrack })`,
and take the result through `setResultStreamListener(fn)` or `getResultStream()`. The SDK then acts
as an **AI processing stage**: a track in, an effect stream out, without touching your room or your
rendering.

| What you do | What the SDK does for you |
|---|---|
| Provide the video track (canvas, screen share, custom capture) | Join, publish, create the task, subscribe |
| Take the result through `setResultStreamListener` / `getResultStream()` | Cloud AI processing |
| Render, mix, or plug the AI-processed picture back into your own pipeline | Publish timing and subscription retries |

Best for:

- Your own capture and rendering pipeline stays in charge — take the **AI-processed picture** back
  and plug it into your own link;
- Pre-processing **before** the AI (canvas composition, cropping) or post-processing **after** it
  (watermarks, re-encoding);
- Picture sources that are not a camera (screen sharing, canvas, video files, custom capture).

> **Notes for mode 3**
> - `videoTrack` must be a live `MediaStreamTrack` with `kind === 'video'`; `audioTrack` is optional.
> - **Tracks are borrowed**: the SDK never stops your original track — keep it alive for the session.
> - Once `setResultStreamListener` is set, the SDK **stops rendering the result into `videoContainer`**
>   (custom and built-in rendering are mutually exclusive). `getResultStream()` is still available and
>   fires once per session.
> - On Web the result is delivered as a `MediaStream`, **not** as per-frame callbacks. For per-frame
>   post-processing, grab frames yourself with a canvas.
> - End-to-end latency adds up: your own link + the TRTC round trip + AI processing. Leave headroom
>   when designing the solution.

#### 1.3.4 Integration Sequence

##### Mode 1: Full-Link Quick Integration

```mermaid
sequenceDiagram
    autonumber
    participant App as Integrator page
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
    participant App as Integrator page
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

##### Mode 3: Integrate as a Frame Processor

```mermaid
sequenceDiagram
    autonumber
    participant Src as Your picture source
    participant App as Integrator page
    participant SDK as Real-Time Editing SDK

    App->>SDK: createRealtimeClient + setResultStreamListener
    App->>SDK: createExternalInput({ videoTrack, audioTrack })
    App->>SDK: start()

    Src-->>App: Video track (pre-process it here if needed)
    SDK-->>App: onStateChange(CAPTURING / LIVE)
    SDK-->>App: Result MediaStream

    Note over App: Post-process / render / plug back into your pipeline
    App->>SDK: updateEffect / stop()
```

### 1.4 Scope

In every mode the SDK provides **no** user interface (UI). The boundaries of the effect capability are:

| The SDK handles | The SDK does not handle |
|---|---|
| Creating the effect task, switching the reference image and effect type, ending the task | Any user interface (UI) |
| Task state, billing start and stop | Joining, publishing, subscribing and rendering in mode 2 |
| A single error callback | Producing and finally rendering the picture in mode 3 |

The SDK **does not bundle an RTC module**. In modes 1 and 3 the TRTC module is provided by the host
(injected through the `trtcSdk` option, or present as `window.TRTC`) and orchestrated inside the SDK;
in mode 2 the SDK never touches RTC. In the current version the service side connects through TRTC,
and the examples use `trtc-sdk-v5`.

### 1.5 Requirements

| Item | Requirement |
|---|---|
| Browser | A modern browser with WebRTC and ES Module support; the current and previous major version of each vendor is recommended |
| Origin | The page must be served over HTTPS or from `localhost` (browsers grant camera access only in a secure context) |
| Network | Public internet access is required; the reference image must be reachable by the service |
| Device | Camera permission must be granted |

---

## 2. Prerequisites

| Item | Description |
|---|---|
| Service enabled | No separate activation is required. A single task is capped at 5 minutes in the current version; contact Tencent Cloud to enable a longer limit before you go live |
| RTC application | You have an SDKAppID and a secret key, used to publish and subscribe.<br />**Important:** the application must be added to the Linux allowlist first; otherwise no effect picture is produced. Submit a ticket in the Tencent Cloud console or contact technical support to enable it |
| Reference image | 0~2 **publicly reachable** `http(s)` image URLs (http(s) only; `ssupload:`, base64 and local files are not accepted) used to generate the effect |

---

## 3. Getting the SDK

### 3.1 Install

```bash
npm i ./sdk/tcloud-effect-web-1.6.0.tgz
```

### 3.2 Import

```js
// Modes 1 and 3: the SDK owns the audio/video link
import { TCloudEffectRealtime, TCloudEffectRealtimeOptions } from 'tcloud-effect-web'
// Mode 2: integrate into an existing TRTC room
import { TCloudEffect, TCloudEffectUpdateResult } from 'tcloud-effect-web'
```

Or reference the single-file build directly:

```html
<script type="module">
  import { TCloudEffectRealtime, TCloudEffect } from './sdk/tcloud-effect-web.js'
</script>
```

---

## 4. Quick start

> See 1.2 for which situation each mode fits and 1.3 for the responsibility split. The following
> examples follow mode 1, mode 2 and mode 3 in order.

All three modes support two editing requirements: a preset `editingType` or `prompt`
(see 6.2). The following examples keep the legacy form for easier comparison with existing code.

### 4.1 Mode 1: Full-Link Quick Integration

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

  // Mode 1: the SDK owns the link — join / publish / create / subscribe / render happen inside the SDK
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

> If the picture does not come from a camera, or you need to process the effect result yourself,
> use **mode 3** instead (see 4.3).

---

### 4.2 Mode 2: Integrate Into an Existing TRTC Room

The example below connects to RTC directly: your TRTC handles the audio/video link, and the SDK handles task management.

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

### 4.3 Mode 3: Integrate as a Frame Processor

For picture sources that are not a camera, for pipelines where your own link owns capture and
rendering, or for pipelines that need to process the picture before or after the AI. The entry point is the same as mode 1
(`TCloudEffectRealtime`); only the **input becomes your own track and the output is handed back to you**.

#### 4.3.1 Order

```
(1) Create the client and set setResultStreamListener (must happen before start)
(2) createExternalInput({ videoTrack, audioTrack }) with your own track
(3) start()                     <- the SDK joins, publishes, creates the task and subscribes
(4) Take the result MediaStream in the listener, render it or plug it back into your pipeline
```

#### 4.3.2 Passing your own track and taking the result

```js
import TRTC from 'trtc-sdk-v5'
import {
  TCloudEffectRealtime,
  TCloudEffectRealtimeOptions,
  TCloudEffectRtcInfo,
} from 'tcloud-effect-web'

// Your own picture source: canvas, screen share, custom capture, a track from another pipeline...
const { videoTrack, audioTrack } = mySource

const rt = TCloudEffectRealtime.createRealtimeClient(new TCloudEffectRealtimeOptions({
  rtcInfo: new TCloudEffectRtcInfo({
    appId, roomId, anchorId, effectUserId,
    userSigProvider: (userId) => sigCache.get(userId) ?? '',
  }),
  prompt: 'Turn the background into a snowy mountain, keep the person and motion',
  trtcSdk: TRTC,                 // a TRTC application and module are still required, see 1.2
  // Mode 3 needs no videoContainer: the result arrives through the listener
}))

// (1) Set the listener first: once set, the SDK no longer renders into videoContainer
rt.setResultStreamListener((stream) => {
  // The result is a MediaStream (video + audio), delivered once per session.
  // Post-process it here (canvas, watermark), then render it or plug it back into your pipeline.
  myVideoElement.srcObject = stream
})

// (2) Pass your own track; (3) start the link
rt.createExternalInput({ videoTrack, audioTrack }).start()   // audioTrack is optional
```

#### 4.3.3 Ending

```js
rt.stop()   // ends the task and stops billing (idempotent); your own track is never stopped
```

> **Notes**
> - `videoTrack` must be a live `MediaStreamTrack` with `kind === 'video'`; `audioTrack` is optional.
> - **Tracks are borrowed**: the SDK never stops your original track — keep it alive for the session.
> - Once `setResultStreamListener` is set, the SDK **stops rendering** into `videoContainer`;
>   `getResultStream()` is still available after `LIVE` and fires once per session.
> - On Web the result is delivered as a `MediaStream`, **not** as per-frame callbacks. For per-frame
>   post-processing, grab frames yourself with a canvas.
> - Result audio is not played locally (volume is set to 0 to avoid echo); the audio track itself
>   stays usable for forwarding or re-publishing.
> - End-to-end latency adds up: your own link + the TRTC round trip + AI processing. Leave headroom.

---

## 5. Integration flow

> The flow below applies to **mode 2** (integrate into an existing TRTC room). In modes 1 and 3 the SDK handles joining, publishing, and subscription internally.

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

### 6.2 Reference images and editing requirements

**Reference images**

| Form | Supported | Notes |
|---|---|---|
| Public URL `https://…/ref.png` | Yes | **Recommended.** Reusable across sessions; at most 2 images, each at most 2048 characters |
| `ssupload:?id=…` | No | The new protocol accepts http(s) URLs only |
| `data:image/…;base64,…` | No | Inline images exceed the request body limit |
| `blob:` / `file:` | No | The service cannot reach local addresses |

An invalid reference image makes `TCloudEffect.createEffectClient` throw `INVALID_REQUEST` immediately;
when switching images, `updateEffect` returns `REJECTED`.

**Editing requirements**

Creation must provide exactly one editing requirement; an update may provide at most one, and passing neither reuses the last effective editing requirement:

- `prompt`: a natural-language description, non-empty and at most 4096 characters; using it
  requires a non-legacy `model` (default is VU V2);
- `editingType`: a preset scenario; the server applies its built-in prompt.

`enhancePrompt` applies to the `prompt` path only; with `editingType` the server decides.
The XX model has no prompt enhancement: the SDK never sends this field for it.

```js
// Prompt form
new TCloudEffectOptions({
  rtcInfo,
  prompt: 'Turn the background into a snowy mountain, keep the person and motion',
  model: TCloudEffectModel.EDITING_VU_V2,
  imageUrls: ['https://example.com/ref-1.png'], // 0~2, optional
})

// Preset scenario form (legacy call still works)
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

- Use `updateEffect` to update the editing effect and/or reference images:

  ```js
  client.updateEffect({
    prompt: 'Add cyberpunk neon lighting while keeping the person and motion',
    imageUrls: ['https://example.com/ref-2.png'],
  })
  ```

- `prompt` and `editingType` are **mutually exclusive**; if neither is set, the last applied
  editing requirement is reused;
- **Omitting `imageUrls` clears the reference image**; `[]` also clears; an array replaces;
- **The switch result is not reported through a callback**: `ACCEPTED` only means the request
  was sent; failures are reported through `setOnErrorListener`. Do not resend merely because no
  receipt arrived — that triggers the switch twice.
- The switch has taken effect when **the picture changes**.

### 6.5 Lifetime of the userSig

> **To keep your account secure, set the UserSig lifetime according to what your business needs.**

- The userSig authenticates **every request**, not just the one that creates the task.
- **You must** supply `rtcInfo.userSigProvider` (see section 3.3.1 of the API reference); static
  userSig fields are no longer accepted. The SDK calls it before each request.
- Return a signature issued by your business server, cached on your side and refreshed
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

## 9. Changelog

| Date | Version | Notes |
|---|---|---|
| 2026-12-30 | 1.6.0 | Added the XX model `editing_xx_2_2` (enum value `3`): supports `prompt` and preset scenarios, 1 reference image only, no prompt enhancement; output resolution is sent as WxH pixel pairs in the orientation of the captured picture (720p → `1280x720` / `720x1280`, 1080p → `1920x1088` / `1088x1920`); the prompt length limit is now 4096 characters (4K).; added explicit orientation resolutions to `TCloudEffectResolution`: `720x1280` (portrait 720p), `1280x720` (landscape 720p), `1080x1920` (portrait 1080p), and `1920x1080` (landscape 1080p); `TCloudEffectClient` and `TCloudEffectRealtimeClient` map explicit values consistently (VU models fold them to `720p` / `1080p`; the XX model sends the matching pixel pair, with the 1080 tier aligned to `1088x1920` / `1920x1088`); the legacy `P720` / `P1080` values are deprecated but keep their existing behavior. |
| 2026-12-14 | 1.5.0 | Added prompt-based editing: `prompt`, `imageUrls` (0~2), `enhancePrompt`, `model`, `resolution`, mutually exclusive with `editingType`; reference images accept http(s) URLs only (removed `ssupload:`); `updateEffect` accepts an options object, and omitting `imageUrls` clears the reference image; the SDK default model is now `editing_vu_v2` (used when `model` is unset; explicit `EDITING_VU_V1` keeps legacy behavior). |
| 2026-11-26 | 1.4.1 | Docs: added the "Integration Modes and the Two Links" section, clarifying the responsibilities and hand-off between the control plane and the realtime link, with sequence diagrams for Mode A / Mode B. No interface or behavior changes. |
| 2026-11-20 | 1.4.0 | Added the realtime integration mode: RTC built in, input camera + microphone to render the AI-processed video + audio into `videoContainer`; capture and start return the client synchronously; **breaking change**: removed the static `anchorUserSig` / `effectUserSig` fields and setters — a short-lived signature must now be supplied through `userSigProvider`; control-plane envelope auth now uses `effectUserId` (host signatures no longer leave the client); added result-stream listener `setResultStreamListener` (video/audio; disables auto-rendering) |
| 2026-11-17 | 1.3.0 | Diagnostics: task logs carry a `[taskId=…]` prefix; failure logs include the error code and RequestId; `setLogger` now receives task-layer logs as well. |
| 2026-11-10 | 1.2.0-beta | Beta release: create, switch and end effect tasks, with unified state, error-code and update-result enums. |
| 2026-10-22 | 1.1.0 | Added `rtcInfo.userSigProvider` for fetching a userSig per request when its lifetime may be shorter than a session |
| 2026-10-20 | 1.0.0 | First release |
