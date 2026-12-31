English | [简体中文](./README.md)

# Real-Time Editing Web SDK · Delivery package

　Version: **1.6.0**

> Read this page first.
> For the integration flow see `docs/Integration.md`; for parameters, return values, states,
> and error codes see `docs/API.md`.
> Chinese version: [`README.md`](./README.md)

## What is inside

| Path | Description |
|---|---|
| `docs/en/Integration.md` | Integration guide (English) |
| `docs/en/API.md` | API reference (English) |
| `docs/集成文档.md` | Integration guide (Chinese) |
| `docs/API说明.md` | API reference (Chinese) |
| `sdk/tcloud-effect-web.js` | Ready-to-use ESM single file |
| `sdk/tcloud-effect-web.min.js` | Same, minified |
| `sdk/tcloud-effect-web-1.6.0.tgz` | npm package (`npm i ./sdk/tcloud-effect-web-1.6.0.tgz`) |
| `demo/` | Runnable example page (with its own static server) |

## Install

**Using the npm package**

```bash
npm i ./sdk/tcloud-effect-web-1.6.0.tgz
```

```js
import { TCloudEffect } from 'tcloud-effect-web'
```

**Or reference the single file directly**

```html
<script type="module">
  import { TCloudEffect } from './sdk/tcloud-effect-web.js'
</script>
```

## In one call

```js
import {
  TCloudEffect, TCloudEffectOptions, TCloudEffectRtcInfo,
  TCloudEffectEditingType, TCloudEffectModel, TCloudEffectTaskState,
} from './sdk/tcloud-effect-web.js'

const options = new TCloudEffectOptions({
  rtcInfo: new TCloudEffectRtcInfo({
    appId: rtcInfo.appId, roomId: rtcInfo.roomId,
    anchorId: rtcInfo.anchorId,
    effectUserId: rtcInfo.effectUserId,
    // Required: (userId) => userSig. The SDK fetches it before every request; return a
    // short-lived signature issued by your business server and read it from a cache.
    userSigProvider: rtcInfo.userSigProvider,
  }),
  // Exactly one of prompt / editingType
  prompt,
  model: TCloudEffectModel.EDITING_VU_V2,  // required when using prompt
  imageUrls,                               // 0~2 with EDITING_VU_V2; 1 on VU V1 and XX models
  enhancePrompt,                                 // optional; prompt path only
  resolution,                              // optional; unset = server default 720p
  // Legacy: imageUrl, editingType: TCloudEffectEditingType.VIRTUAL_TRYON,
})

const client = TCloudEffect.createEffectClient(options)
client.setOnStateChangeListener((state) => {
  if (state === TCloudEffectTaskState.ACTIVE) { /* live */ }
});
client.setOnErrorListener((message, error) => {});
client.start();

client.stop();   // sends the stop request; observe ENDED
```

⚠️ The backend closes the session if there is no video uplink within ~15 s after going live.
Publish first, then create the task; if you create first, start publishing within ~15 s.

## Models and reference images

The SDK exposes three models: `editing_vu_v1` (legacy; no prompt, 1 reference image only),
`editing_vu_v2` (0~2 reference images) and `editing_xx_2_2` (XX model; 1 reference image only).
Leaving `model` unset defaults to `editing_vu_v2`, so `prompt` works directly; only an explicit legacy model rejects it.

The XX model uses the same interaction flow as VU V2, but has no prompt enhancement and sends
its output resolution as WxH pixel pairs in the orientation of the captured picture
(720p → landscape `1280x720` / portrait `720x1280`, 1080p → landscape `1920x1088` /
portrait `1088x1920`). See `docs/API.md` for the enum names and values on each platform.

## Three things to remember when integrating

1. **Publish first, then create**: join your own RTC room and start publishing (and confirm it
   **really started**) → then `createEffectClient` → then subscribe to `client.getEffectUserId()`.
   If you create first, start publishing within about 15 seconds; otherwise the backend closes the
   session.
2. **`setOnStateChangeListener` reaching `ACTIVE` is when billing starts** (`createEffectClient(...)`
   returning synchronously only assembles the client; it does not start the stream, and billing
   has not begun). `client.stop()` is the **only** way to stop
   billing (it is idempotent).
3. **At most 2 reference images (1 on VU V1 and XX models), public `http(s)` URLs only** — no local images, no inline
   base64, and no `ssupload:` references.

## Subscribing: keep two paths

- Listen for the remote-video-available event and subscribe when it matches
  `client.getEffectUserId()`;
- Also subscribe once after creation succeeds.

The effect picture is an ordinary RTC user: it does **not** appear in the user list or in room
entry/exit events. Since you joined first, that event may have fired before you registered the
listener — so a failed first subscribe after creation is normal.

## What you need to prepare

- A TRTC SDKAppID and secret key (to publish, to subscribe to the effect picture, and to sign
  userSigs)
- A **publicly reachable** reference image URL

## Requirements

| Item | Requirement |
|---|---|
| Browser | A modern browser with WebRTC and ES Module support |
| Protocol | The page must run over HTTPS or on `localhost` |
| Network | Public internet access; the reference image must be reachable by the service |
| Device | Camera permission granted |

## Running the example

```bash
cd demo && node serve.mjs     # → http://localhost:5183/demo/index.html
```

⚠️ **Do not double-click `demo/index.html`** — browsers block module scripts under `file://`, so
the page will not work. Start the bundled static server with the command above and open
`http://localhost:5183/...` instead. No extra dependencies are needed.

Fill in **TRTC App ID / secret key / public reference image URL** and click "Create and
connect".
⚠️ The secret key is used **only in the browser** to sign the two userSigs; it is **never
uploaded**.
⚠️ The example loads the TRTC SDK from a CDN, so it needs internet access, plus camera
permission.

## FAQ

**Q: It takes a while before the picture appears — is it stuck?**
No. `Create` only allocates a task id; starting the stream is asynchronous, and during that time
the state is `INITIALIZING`, which is normal. The real success signal is **the picture** — handle
it as described in "Subscribing: keep two paths".

**Q: Subscribing keeps failing, no picture?**
Check the order first (item 1 above), then check that the **capture profile is set explicitly**
(the default profile may not be what you want; a mismatch between the capture aspect ratio and
the display area shows up as black bars).

**Q: How should I supply the userSig?**
You must supply `rtcInfo.userSigProvider`; static userSig fields are no longer accepted. Return a
**short-lived** signature (5–10 minutes recommended) issued by your business server, cached locally
and refreshed before expiry. Keep-alive fires every 10 seconds, so **do not start network requests
inside the callback**. **Rotate it before it expires** — once it expires, keep-alive requests fail
and the service automatically ends the task and stops billing; the only option then is to create a
new task.
