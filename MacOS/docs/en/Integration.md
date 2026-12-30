# Real-Time Editing macOS SDK (C/C++) · Integration

> **Last updated**: 2026-12-30　　**SDK version**: 1.6.0　　**Platform**: macOS 11.0 or later (C++17, system HTTP stack)

This document is for developers integrating the real-time editing capability into a macOS
app. For parameters, return values, states, and error codes, see `API.md`.

This platform shares the same interface contract and threading model as the other platforms.
Artifacts, build and linking, and the unload requirement are collected in section 3.

---

## 1. Overview

Real-time editing processes your live audio/video picture in the cloud, produces one **effect
picture**, and pushes it into an RTC room under a separate identity. Whether the SDK subscribes to
that picture for you, or you do it yourself, depends on the integration mode you pick (see 1.2).

There are two ways to specify the editing requirement. Exactly **one** of them is used when creating
or switching an effect:

**Option 1: a preset scenario (`editingType` / `editing_type`)**

Four preset scenarios:

| Capability | `editing_type` enum member | Description |
|---|---|---|
| Style rendering | `TCE_EDITING_TYPE_STYLE_TRANSFER` | Applies the overall style of the reference image |
| Virtual try-on | `TCE_EDITING_TYPE_VIRTUAL_TRYON` | Composes clothing from the reference image onto the person |
| Subject replacement | `TCE_EDITING_TYPE_SUBJECT_REPLACEMENT` | Replaces the subject with the one in the reference image |
| Background replacement | `TCE_EDITING_TYPE_BACKGROUND_REPLACEMENT` | Replaces the background with the reference image |

**Option 2: a natural-language prompt (`prompt`)**

Describe the intended picture in one sentence, without being limited to a preset scenario:

```cpp
opt.setPrompt("Turn the background into a snowy mountain, keep the person and motion");
```

Either option can be combined with reference images (`imageUrls`): 0~2 with `EDITING_VU_V2`,
only 1 with the legacy model and the XX model `EDITING_XX_2_2`; `prompt` and `editingType` /
`editing_type` are mutually exclusive; `prompt` works with the default VU V2 model, and only an explicit
legacy model rejects it. See 6.2 for the full rules and for how to switch at runtime.

The XX model uses the same interaction flow as VU V2, but supports only 1 reference
image, has no prompt enhancement, and sends its output resolution as WxH pixel pairs
in the orientation of the captured picture (see the API reference).

### 1.1 The Full Real-Time Editing Flow

The scope of the SDK is clear: **the SDK turns your picture into the AI-processed picture**. How capture,
the room, and rendering are arranged stays up to you.

Every effect session goes through the same six stages, from the picture being produced to the effect
picture coming back. Your picture "goes out and comes back": it travels upstream into an RTC room
under the **host identity**, is processed by the cloud AI, returns to the **same room** under the
**effect identity**, and is then taken back by you:

![The full real-time editing flow](./assets/realtime-flow.svg)

The six stages break down as follows:

| Stage | What happens | Who owns it on this platform |
|---|---|---|
| (1) Capture | Produce the picture (OBS, your own capture, a decoder, ...) | **Always you** |
| (2) Join | Join the RTC room as the **host identity** `anchorId` | The SDK or you |
| (3) Publish | Send the picture upstream as the input of the cloud AI | The SDK or you |
| (4) **Cloud AI processing** | Produce one **AI-processed picture** from the reference images or the prompt | **Always the SDK and the cloud** |
| (5) Subscribe | Receive the effect picture published under the **effect identity** `effectUserId` | The SDK or you |
| (6) Render | Display the effect picture, or process it further | **Always you** |

> **What is special about this platform**: the C/C++ SDK provides **no** user interface (UI) and does
> **no** device management (it does not request camera / microphone permissions for you). In
> **mode 1** the SDK takes over capture and rendering (stages (1) and (6) are done by the SDK, but
> the **permissions are still yours to request**); in **mode 2 / mode 3** stages (1) and (6) are
> always yours, and the SDK can take over at most (2) (3) (4) (5).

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
has viewers, the viewer side **does not integrate this SDK** — a plain RTC SDK is enough:

| Integration mode | How viewers see the effect picture |
|---|---|
| Mode 1 | Join **the same room** with the TRTC SDK and subscribe to `effectUserId` |
| Mode 2 | Join **the same room** with the TRTC SDK and subscribe to `effectUserId` |
| Mode 3 | Subscribe, inside your own pipeline, to the **AI-processed picture** you publish back |

> **⚠️ Viewers must subscribe to the effect identity `effectUserId`, not to `anchorId`.**
> The `anchorId` stream is the **raw input** sent to the cloud; subscribing to the wrong identity
> shows viewers the unprocessed picture.

> **⚠️ The only hard timing constraint in the flow**
> After the task goes live, the backend waits about **15 seconds** for the video uplink. If no video
> arrives, it closes the session automatically and no effect picture is produced. So **publish first,
> then create the task**; if you create the task first, start publishing within about 15 seconds.
> Modes 1 and 3 guarantee this internally; mode 2 requires you to handle it.

### 1.2 Which Situation Are You In

Choose the integration mode that matches the capability you **already have**:

| Your situation | Integration mode | Available on this platform |
|---|---|---|
| No real-time audio/video capability yet; you want results fast | **Mode 1: full-link quick integration** (1.3.1) | ✅ Available |
| Already using TRTC; you want to add effects to an existing room | **Mode 2: integrate into an existing TRTC room** (1.3.2) | ✅ Available |
| The picture is produced by the host (an OBS plugin, your own capture, another pipeline), or you need to process it before/after the AI | **Mode 3: integrate as a frame processor** (1.3.3) | ✅ Available |

> **A prerequisite shared by all three modes**: each one needs a Tencent Cloud TRTC application. The
> cloud AI always pulls its input from, and pushes the **AI-processed picture** back into, a TRTC room,
> so all three modes need a TRTC application to carry the AI processing link. In mode 3 that room is
> purely an **AI processing channel** — where the picture comes from and who you publish it to stay
> entirely up to you.

All three entry points are compiled into the same static library and share one task-management
implementation:

| | Mode 1: full-link quick integration | Mode 2: existing TRTC room | Mode 3: frame processor |
|---|---|---|---|
| Header | `tcloudeffect_realtime.hpp` | `tcloud_effect.hpp` (+ `tcloud_effect.h`) | `tcloudeffect_realtime.hpp` |
| The SDK does | Create the task **+ capture, join, publish, subscribe, render** | Only create / switch / end the task | Create the task **+ join, publish, subscribe, fetch frames** |
| Who owns RTC | The SDK (TRTC internally) | Your own RTC | The SDK (TRTC internally) |
| You must | Provide the render targets and the `userSig` | Join and publish yourself, subscribe to `effectUserId` | Push frames (`pushVideoFrame`), take frames (`setResultStreamListener`) |
| Billing | From the moment the task goes live | From the moment the task goes live | Same |

TRTC is a **host dependency**: modes 1 and 3 require linking TRTC (`TXLiteAVSDK_TRTC`) in the final
link step; the SDK neither bundles nor links it. Mode 2 does not need TRTC. In all three modes the
`userSig` is supplied by you.

### 1.3 The Three Available Modes

#### 1.3.1 Mode 1: Full-Link Quick Integration

The SDK performs capture, joining, publishing, task creation, subscribing and rendering. You only
have to provide two native windows (the result-rendering window is required, the local-preview window
is optional) plus the `userSig` issued by your business server.

| You must | The SDK does for you |
|---|---|
| Provide `rtcInfo` and the result render target `setVideoContainer(...)` | Capture, join, publish, create the task, subscribe, render |
| Request camera / microphone permissions | Publish timing, subscription retries, error normalisation |
| Provide `userSigProvider` (fetch the signature per identity) | Picture encoding and uplink parameter setup |

```cpp
#include "tcloudeffect_realtime.hpp"

TCloudEffectRtcInfo rtc;
rtc.setAppId(appId).setRoomId(roomId)
   .setAnchorId(anchorId)          // publishing identity
   .setEffectUserId(effectUserId)  // effect-picture identity (also used to authenticate task management)
   .setUserSigProvider([...](const std::string& uid) { return sig issued by your server; });

TCloudEffectRealtimeOptions opt(rtc);
opt.setImageUrl("")                          // empty = join and publish only, create the task later (no billing)
   .setVideoProfile({1280, 720, 24, 1600})
   .setVideoContainer(resultView);            // the AI result is rendered here (NSView * / HWND)
// .setCameraContainer(previewView);         // optional: local camera preview

auto client = TCloudEffectRealtime::createRealtimeClient(std::move(opt));  // throws TCloudEffectError on invalid input
client->setOnStateChangeListener([](TCloudEffectRealtimeState s) { /* LIVE = the effect is on air */ });
client->setOnErrorListener([](const std::string& msg, const TCloudEffectError& e) { /* log it */ });

// Declare that the SDK owns camera capture (must be called before start())
auto camera = client->createCameraInput({1280, 720, 24, 1600}, /*withAudio=*/true);
camera.start();                               // equivalent to client->start()

client->updateEffect(imageUrl);               // switch image / the first call creates the task (billing starts)
client->stop();
client->destroyAndWait(3000);                 // required before unloading (drains internal queues)
```

Best for: utility apps, virtual try-on / make-up previews, effect validation and POCs.

| Constraint | Notes |
|---|---|
| **The camera is a device-level exclusive resource** | TRTC's device APIs follow the **last call**: if the host already holds the camera, the SDK fails to open it. Make sure the host does not occupy the camera at the same time |
| Camera / microphone permissions | The SDK does not request them for you; the host must handle it (on macOS, declare `NSCameraUsageDescription` / `NSMicrophoneUsageDescription` in `Info.plist`) |
| Local preview | `setCameraContainer(...)` is **optional**: without it the SDK still captures, but renders no local preview |
| Result rendering | Once `setVideoContainer(...)` is provided, the SDK draws the AI picture into that window itself and **stops delivering per-frame callbacks** |
| Rendering exclusivity | Once the SDK renders (a `videoContainer` is provided), it no longer calls back with result frames |
| Exclusive with mode 3 | `createCameraInput(...)` and `createExternalInput(...)` are mutually exclusive: TRTC's custom capture and its built-in camera capture cannot be combined |
| Result-stream audio | Not played locally by default (callback only), to avoid the host's own voice looping back |
| TRTC not enabled (source build only) | Compiled as a stub: `start()` fails with `MEDIA_ERROR`; task management still works |

#### 1.3.2 Mode 2: Integrate Into an Existing TRTC Room

| | Real-Time Editing SDK | You |
|---|---|---|
| What it does | Create, switch and end the effect task; track state and billing | Capture, join, publish, subscribe, render |
| Credentials | `anchorId` / `effectUserId` + `userSigProvider` | Same |
| Hand-off | `tce_client_get_effect_user_id(client)` | Subscribe to that identity |

Join and publish with your RTC as `anchorId`, then create the effect task; after it goes live,
subscribe to the identity returned by `tce_client_get_effect_user_id(client)`.

Best for: businesses that already own an RTC orchestration and want the effect picture to enter the
**existing room** so that everyone else in it can watch.

#### 1.3.3 Mode 3: Integrate as a Frame Processor

The SDK takes over joining, publishing, subscribing and fetching frames; you only **push frames** and
**take frames** — the SDK acts as an **AI frame processor**: raw picture in, **AI-processed picture** out, with no
TRTC API to touch. The implementation lives in the same static library as task management; the
delivery package already contains the real implementation (link a matching TRTC SDK in the host),
see section 3 for source builds:

```cpp
TCloudEffectRtcInfo rtc;
rtc.setAppId(appId).setRoomId(roomId)
   .setAnchorId(anchorId)          // publishing identity
   .setEffectUserId(effectUserId)  // effect-picture identity (also used to authenticate task management)
   .setUserSigProvider([...](const std::string& uid) { return sig issued by your server; });

TCloudEffectRealtimeOptions opt(rtc);
opt.setImageUrl("")                     // empty = join and publish only, create the task later (no billing)
   .setVideoProfile({1280, 720, 24, 1600});

auto client = TCloudEffectRealtime::createRealtimeClient(std::move(opt));   // throws TCloudEffectError on invalid input
client->setResultStreamListener({
    [](const TCloudEffectVideoFrame& f) { /* AI picture (format per frame.format: I420 / BGRA / RGBA, with linesize) */ },
    [](const TCloudEffectAudioFrame& f) { /* AI audio (interleaved s16) */ }});

// Create the external input first (video profile + whether to send audio), then start()
auto input = client->createExternalInput({1280, 720, 24, 1600}, /*withAudio=*/true);
client->start();

// Capture thread, every frame
TCloudEffectVideoFrame frame;
frame.data[0] = y; frame.data[1] = u; frame.data[2] = v;
frame.linesize[0] = w; frame.linesize[1] = w / 2; frame.linesize[2] = w / 2;
frame.width = w; frame.height = h; frame.format = TCloudEffectPixelFormat::I420;
input.pushVideoFrame(frame);            // the buffer may be reused once this returns (the library copies)

client->updateEffect(imageUrl);         // switch image / the first call creates the task
client->stop();
input.deactivate();                     // later pushes become no-ops
client->destroyAndWait(3000);           // required before unloading (drains internal queues)
```

Best for:

- Hosts such as OBS plugins that already own capture and rendering and do not want to touch RTC APIs;
- Your own capture and rendering pipeline stays in charge — take the **AI-processed picture** back
  and plug it into your own link;
- Pre-processing **before** the AI or post-processing **after** it (watermarks, mixing, re-encoding).

| Constraint | Detail |
|---|---|
| TRTC not enabled (source builds only) | Compiled as a stub: `start()` fails with `MEDIA_ERROR`; task management keeps working |
| Input frame lifetime | The buffer may be reused once `pushVideoFrame` returns (the SDK deep-copies) |
| Result frame lifetime | **Valid only during the callback**; copy it if you need to keep it |
| Audio uplink | Controlled by `createExternalInput(profile, withAudio)`, `false` by default; `pushAudioFrame` is dropped when disabled |
| Audio downlink | Result audio is never played locally (callback only), avoiding echo of the host's own voice |
| TRTC version | Chosen by you; the SDK does not pin it — headers must match the runtime |
| End-to-end latency | Adds up: your own link + the TRTC round trip + AI processing. Leave headroom |

> **Pay only when you use it**: with `setImageUrl("")`, `start()` only joins and publishes — no task,
> **no billing**; the first `updateEffect` creates the task and starts billing. `clearEffect()` ends
> the task and stops billing **while keeping the room and the publishing alive**, so the picture
> returns to the original. Ideal for hosts that should bill only once the user picks an image.

#### 1.3.4 Integration Sequence

##### Mode 1: Full-Link Quick Integration

```mermaid
sequenceDiagram
    autonumber
    participant App as Host App
    participant Server as Business server
    participant SDK as Real-Time Editing SDK
    participant TRTC as TRTC SDK

    App->>Server: get userSig (both anchorId and effectUserId)
    Server-->>App: userSig
    App->>SDK: createRealtimeClient + createCameraInput + setVideoContainer
    App->>SDK: start()
    SDK->>TRTC: join as anchorId, open camera, start publishing
    SDK-->>App: onStateChange(CAPTURING → CONNECTING → CREATING → LIVE)
    SDK->>TRTC: subscribe to the effect picture (effectUserId)
    TRTC-->>App: render into the window given to setVideoContainer
    App->>SDK: updateEffect (switch image) / clearEffect / stop
    SDK->>TRTC: stop publishing, close camera, leave the room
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

    App->>SDK: Create the effect task + start
    SDK-->>App: onStateChange(ACTIVE)

    App->>TRTC: Subscribe to the effect picture (effectUserId)
    App->>SDK: Switch the effect / stop
    App->>TRTC: Stop subscribing / leave the room
```

##### Mode 3: Integrate as a Frame Processor

```mermaid
sequenceDiagram
    autonumber
    participant App as Integrator app
    participant Server as Business server
    participant SDK as Real-Time Editing SDK
    participant TRTC as TRTC SDK

    App->>Server: Request userSig (both anchorId and effectUserId)
    Server-->>App: userSig
    App->>SDK: createRealtimeClient + createExternalInput + setResultStreamListener
    App->>SDK: start()
    SDK->>TRTC: Join as anchorId and start publishing
    SDK-->>App: onStateChange(CAPTURING -> CONNECTING -> CREATING -> LIVE)
    App->>SDK: pushVideoFrame (every frame, capture thread)
    SDK->>TRTC: Publish upstream
    SDK-->>App: onVideoFrame (AI picture frame)
    App->>SDK: updateEffect / clearEffect / stop
    SDK->>TRTC: Stop publishing, leave the room
```

### 1.4 Scope

In every mode the SDK provides **no** user interface (UI) and does **not** request or manage device
permissions for you:

| The SDK does | The SDK does not |
|---|---|
| Create the effect task, switch reference images and effect types, end the task | Any user interface (UI) and permission requests |
| Track task state, start and stop billing | Joining, publishing and subscribing in mode 2 |
| Report errors through one callback | Producing the picture and rendering the result in mode 3 |
| Capture, publish and render in mode 1 (the host supplies the windows) | Camera occupancy by the host (the camera is device-exclusive) |

TRTC is not shipped with the SDK (host dependency); modes 1 and 3 use a TRTC sub-cloud instance by
default and do not occupy the host's own TRTC main instance.

### 1.5 Requirements

| Item | Detail |
|---|---|
| OS | macOS 11.0 or later (the floor OBS 30+ supports) |
| Compiler | Xcode 14 / AppleClang or later (C++17, including ObjC++) |
| HTTP stack | System NSURLSession (Foundation) |
| Runtime | libc++ (shipped with the OS) |
| Third-party dependencies | **None** (links `-framework Foundation` only) |
| Network | Public HTTPS access (TLS 1.2 or later); the reference image must be reachable by the service; ATS already requires TLS 1.2+, no extra configuration |


---

## 2. Prerequisites

| Item | Description |
|---|---|
| Service enabled | No separate activation is required. A single task is capped at 5 minutes in the current version; contact Tencent Cloud to enable a longer limit before you go live |
| RTC application | You have an SDKAppID and a secret key, used to publish and subscribe.<br />**Important:** the application must be added to the Linux allowlist first; otherwise no effect picture is produced. Submit a ticket in the Tencent Cloud console or contact technical support to enable it |
| Reference image | 0~2 **publicly reachable** `http(s)` image URLs used to generate the effect; each at most 2048 characters |

---

## 3. Getting the SDK

macOS ships two forms: the C++ primary interface and the C ABI compatibility layer.

| Item | Detail |
|---|---|
| C++ header | `include/tcloud_effect.hpp` |
| C header | `include/tcloud_effect.h` |
| C++ static library (primary) | `libtcloud_effect.a` (position independent) |
| Shared library (C ABI only) | `libtcloud_effect.dylib` (install name `@rpath`) |
| C++ interface linking | **C++ static linking** (the shared library exports only the C ABI), especially inside an `.app` / `.bundle` |
| Modes 1 / 3 (realtime link) | Shipped static library includes the real implementation; host links the TRTC SDK of the same architecture. Source builds need `-DTCE_WITH_TRTC=ON -DTRTC_ROOT=<dir>` or `build-macos.sh --with-trtc` |

> ⚠️ The C++ interface is only available from the **static library**; the DLL exports only the
> C ABI. Do not use `tcloud_effect.hpp` with the DLL, and do not link the static library and the
> DLL import library into the same host. Static linking requires the same toolchain and runtime
> library as your application (libc++ on macOS).

### 3.1 Building the SDK

`CMakeLists.txt` is the only build definition:

```bash
cmake -S . -B build -DTCE_BUILD_TESTS=OFF
cmake --build build --config Release
cmake --install build --prefix dist
```

The platform scripts are thin wrappers with fixed output paths:

```bash
# macOS: needs CMake
./build-macos.sh                 # libtcloud_effect.a / .dylib → build/macos-<arch>/
./build-macos.sh --dist          # install into dist/macos-<arch>/{include,lib}
./build-macos.sh --arch universal --dist
```

> On macOS the architecture defaults to the host's native one (a shell running under Rosetta will
> not silently produce an x86_64 library). The deployment target defaults to 11.0 and can be
> overridden with `--deployment-target`, but it **must not exceed** your own target's minimum, or
> linking warns or fails.

### 3.2 Linking into your project

#### C++ static linking

```cmake
# As a CMake subdirectory (inside this repository)
add_subdirectory(<SDK root>/cloud/cpp tcloud_effect)
target_include_directories(your_app PRIVATE <SDK root>/cloud/cpp/include)
target_link_libraries(your_app PRIVATE tcloud_effect_static)

# Or import the shipped static library manually
add_library(tcloud_effect_static STATIC IMPORTED)
set_target_properties(tcloud_effect_static PROPERTIES
    IMPORTED_LOCATION "${TCE_DIR}/lib/libtcloud_effect.a")
target_include_directories(your_app PRIVATE "${TCE_DIR}/include")
target_link_libraries(your_app PRIVATE tcloud_effect_static)
```

The C++ interface ships only in the static library; include `tcloud_effect.hpp`. You do not need
`TCE_STATIC` (that macro only affects the C header), and do not link the dynamic library into the
same host.

> ⚠️ **1.5.0 ABI compatibility**: the C ABI performs an **exact** `struct_size` handshake, and
> 1.5.0 adds `prompt` / `image_urls` / `enhance_prompt` / `model` / `resolution` and other fields
> to `tce_options`. A caller compiled against an older header fails creation because its
> `struct_size` no longer matches, so upgrading requires **recompiling against the new header** —
> replacing only the shared library (dylib) is not enough.

#### macOS · dynamic linking

```cmake
add_library(tcloud_effect SHARED IMPORTED)
set_target_properties(tcloud_effect PROPERTIES
    IMPORTED_LOCATION "${TCE_DIR}/lib/libtcloud_effect.1.dylib")
target_include_directories(your_app PRIVATE "${TCE_DIR}/include")
target_link_libraries(your_app PRIVATE tcloud_effect)
```

> Shipping the dylib inside an `.app` / `.bundle` additionally requires `@rpath` handling,
> `install_name_tool`, and re-signing (`codesign` / notarisation). For plugin hosts such as OBS,
> static linking avoids all three.

### 3.3 Unload requirement (macOS only)

A macOS host may unload this library while it is running: an OBS plugin, for example, is `dlclose`d
after `obs_module_unload` returns. If the internal worker thread is still executing library code at
that moment, the process crashes — the thread jumps into unmapped pages.

So the unload path **must** use the blocking destroy:

```c
int stopped = tce_client_destroy_and_wait(client, 4000);  // 1 = worker thread reclaimed
if (!stopped) { /* requests still in flight: log it, do not wait further */ }
```

The C++ task-management equivalent is `client->destroyAndWait(4000)` (returns `bool`; true means
stopped, false on timeout).

`TCloudEffectRealtimeClient` has the same method name but a **different implementation**: it only
pushes a fence task to drain what is already queued, `timeoutMs` is ignored, and it always returns
`true`. You must still call it before an unload (it holds the TRTC instance and the subscription,
so `destroy()` alone is even less safe); it does not produce a timeout signal.

- `tce_client_destroy()` does not wait for in-flight requests (see 6.5) and is **not sufficient**
  for a safe unload;
- the best practice is to call `tce_client_stop()` early so the worker is idle by unload time, which
  makes the wait a matter of milliseconds; only an in-flight request makes it run to the timeout
  (at most one read timeout, 20 s by default);
- it blocks and **must not be called from inside a callback**.

---

## 4. Quick start

> This section covers the task-management interface shared by all three modes. For the full mode 1
> and mode 3 `start()` walkthroughs see 1.3.1 and 1.3.3 (the SDK owns capture and rendering in the
> former; in the latter you only push frames in and receive frames out); in mode 2 you join and
> publish yourself and subscribe to the effect picture as described in 4.1 and 4.4.

### 4.1 Order

In Mode 1 (full-link quick integration) and Mode 3 (frame processor), `start()` joins, publishes,
creates the task, and subscribes.

In Mode 2 (existing TRTC room):

```
① Join the room and start publishing (confirm publishing really started)
② Create the effect task          ← billing starts when the task goes live (TCE_TASK_STATE_ACTIVE)
③ Subscribe to tce_client_get_effect_user_id(client)
```

> **Important**
> The service pulls the host's stream as its input. After the task goes live, the backend waits
> for a video uplink for about 15 seconds; if no uplink arrives within that window, the backend
> automatically closes the session — during which there is no effect picture. So publish first,
> then create the task; if you create first, start publishing within about 15 seconds.

### 4.2 Creating a task (C++ primary interface)

```cpp
#include "tcloud_effect.hpp"

std::unique_ptr<TCloudEffectClient> client;

void StartEffect() {
    TCloudEffectRtcInfo rtc;
    rtc.setAppId(appId)
       .setRoomId(roomId)
       .setAnchorId(anchorId)          // host identity: what the service pulls
       .setEffectUserId(effectUserId)  // effect identity: subscribe to it; also authenticates control requests
       .setUserSigProvider([](const std::string& userId) {
           return sigCache.get(userId);  // cached lookup, never a network call here
       });

    TCloudEffectOptions options;
    options.setRtcInfo(std::move(rtc))
           .setPrompt("Turn the background into a snowy mountain, keep the person and motion") // exactly one of prompt / editingType
           .setModel(TCloudEffectModel::EDITING_VU_V2)        // required with prompt; must not be legacy
           .setImageUrls({"https://example.com/ref-1.png"})   // optional, 0~2 images
           .setEnhancePrompt(true)                            // optional
           .setResolution(TCloudEffectResolution::R1080x1920)      // optional
           .setRegion(TCloudEffectRegion::CN);

    // The legacy preset-scenario form still works (mutually exclusive with prompt):
    // options.setImageUrl("https://example.com/ref.png")
    //        .setEditingType(TCloudEffectEditingType::VIRTUAL_TRYON);

    try {
        client = TCloudEffect::createEffectClient(std::move(options));
    } catch (const TCloudEffectError& error) {
        // Invalid parameters (INVALID_REQUEST) or no credential (SIGNATURE_INVALID):
        // thrown synchronously, no listener fires.
        return;
    }

    client->setOnStateChangeListener([](TCloudEffectTaskState state) {
        if (state == TCloudEffectTaskState::ACTIVE) {
            // live = billing starts
        }
    });
    client->setOnErrorListener(
        [](const std::string& message, const TCloudEffectError& error) {
            // message is safe to log; error.getDetail() is troubleshooting only
        });

    client->start();   // asynchronous; ACTIVE means live
}
```

> To run callbacks on a UI thread, pass `options.setCallbackDispatcher(...)`; without a
> dispatcher they run on the SDK worker thread. The C ABI equivalent is in 4.3.

### 4.3 Creating a task (C ABI)

```cpp
#include "tcloud_effect.h"

static void TCE_CALL on_state(void* user_data, int state) {
    if (state == TCE_TASK_STATE_ACTIVE) {
        // live = billing starts
    }
}

static void TCE_CALL on_error(void* user_data, int code,
                              const char* message, const char* detail) {
    // message is safe to log; detail is for troubleshooting only, never show it to end users
}

// ⚠️ Zero-initialise first, then set only what you need; everything left at 0/NULL is default
tce_options opt = {};
opt.struct_size = sizeof(opt);          // required: this is the ABI handshake field

opt.rtc_info.app_id          = appId;
opt.rtc_info.room_id         = roomId;
opt.rtc_info.anchor_id       = anchorId;
opt.rtc_info.effect_user_id  = effectUserId;

// Option 2: prompt — exactly one of prompt / editing_type
opt.prompt           = "Turn the background into a snowy mountain, keep the person and motion";
opt.model            = TCE_MODEL_EDITING_VU_V2;   // required with prompt; must not be legacy
const char* refs[]   = {"https://example.com/ref-1.png"};
opt.image_urls       = refs;                       // optional, 0~2
opt.image_urls_count = 1;
opt.enhance_prompt   = 1;                          // -1 unset / 0 false / 1 true
opt.resolution       = TCE_RESOLUTION_1080X1920;      // optional
opt.moderation_level = TCE_MODERATION_STRICT;
opt.region           = TCE_REGION_CN;   // optional: defaults to CN, use TCE_REGION_GLOBAL overseas

// Option 1: preset scenario (legacy call still works)
// opt.image_url    = "https://example.com/ref.png";
// opt.editing_type = TCE_EDITING_TYPE_VIRTUAL_TRYON;

// The only credential source: per-userId lookup (cached, non-blocking);
// task management always calls it with the effect identity.
opt.user_sig_provider  = &provide_sig;
opt.user_sig_user_data = &my_context;

// create only assembles; set listeners/logging first, then start
tce_client* client = tce_client_create(&opt);
if (client == nullptr) {
    // invalid parameters: returns NULL synchronously, no callback is fired
    return;
}

tce_client_set_state_listener(client, &on_state, nullptr);
tce_client_set_error_listener(client, &on_error, nullptr);
tce_client_start(client);
```

> **Important**
> Going live is **asynchronous and not immediate**: the service must initialize the effect
> pipeline first. During that time the state listener first reports
> `TCE_TASK_STATE_INITIALIZING`, which is normal. The listener receiving `TCE_TASK_STATE_ACTIVE`
> is the billing start.

### 4.4 Subscribing to the effect picture (mode 2)

```cpp
// ① Listen for the "remote video available" event and subscribe when it matches
//    the effect picture identity.
// ② Also subscribe once after creation succeeds.
//
// The effect picture is an ordinary room user: it does **not** appear in the user list or in
// room entry/exit events, so it can only be discovered through the remote video event —
// and since you joined first, that event may have fired before you registered the listener.
// The exact subscribe call comes from the RTC SDK you use.

const char* effect_user_id = tce_client_get_effect_user_id(client);
// ⚠️ valid until tce_client_destroy(); copy it if you need to keep it longer
```

### 4.5 Switching effects

**Object form (C ABI)**

```cpp
tce_update_options upd = {};
upd.struct_size   = sizeof(upd);
upd.prompt        = "Add cyberpunk neon lighting while keeping the person and motion"; // exactly one of prompt / editing_type
upd.image_urls    = refs;          // omit (NULL) = no reference image this time (server clears)
upd.image_urls_count = ref_count;
upd.enhance_prompt = 1;            // prompt path only

int result = tce_client_update_effect_ex(client, &upd);
```

The legacy positional form remains available:

```cpp
int result = tce_client_update_effect(client,
        "https://example.com/ref2.png",   // NULL or "" omits the reference image (server clears)
        TCE_EDITING_TYPE_STYLE_TRANSFER); // 0 keeps the current editing type

switch (result) {
    case TCE_UPDATE_ACCEPTED:  break;   // request sent
    case TCE_UPDATE_NOT_READY: break;   // not live yet — queue and retry
    case TCE_UPDATE_REJECTED:  break;   // local validation failed
    case TCE_UPDATE_RELEASED:  break;   // task already ended
}
```

> Set **at most one** of `prompt` / `editing_type`; if neither is set, the last applied editing
> requirement is reused. Omitting `image_urls` (`NULL`) **clears** the reference image — this
> differs from the old "omit = keep the current image"; `[]` (non-NULL, count 0) also clears,
> and an array replaces. The update call does not carry `model`.

> **Important**
> `TCE_UPDATE_ACCEPTED` only means the request was accepted. The switch result is not reported
> through a separate callback; failures are reported through the error listener. Do not resend
> just because no receipt arrived — that triggers the switch twice. The switch has taken effect
> when **the picture changes**.

### 4.6 Ending a task and destroying the handle

```cpp
tce_client_stop(client);      // stop request sent; completion = state listener receives TCE_TASK_STATE_ENDED
tce_client_destroy(client);   // frees the handle; no callback runs after it returns
```

> **Important**
> `tce_client_stop()` only sends the stop request and frees nothing; you **must** also call
> `tce_client_destroy()`, otherwise the handle and its worker thread leak.

---

## 5. Main interfaces

Realtime entry point (modes 1 / 3, `tcloudeffect_realtime.hpp`):

| Interface | Description |
|---|---|
| `TCloudEffectRealtime::createRealtimeClient(options)` | Creates (assembles) the client; invalid parameters throw `TCloudEffectError` |
| `options.setVideoContainer(view)` | **Mode 1**: the render target for the AI result (macOS passes `NSView *`, Windows passes `HWND`); when empty the result frames go through the callback |
| `options.setCameraContainer(view)` | **Mode 1**: the local camera-preview target; **optional** — without it the SDK captures but shows no local preview |
| `client->createCameraInput(profile, withAudio)` | **Mode 1**: declares that the SDK owns camera (+ microphone) capture; must be called before `start()` |
| `client->createExternalInput(profile, withAudio)` | **Mode 3**: external-input handle: publish profile plus whether audio goes upstream (default `false`) |
| `camera.start()` | **Mode 1**: equivalent to `client->start()` (idempotent), so `createCameraInput(...).start()` can be chained |
| `camera.deactivate()` | **Mode 1**: stops camera capture (no more upstream picture); the running task and its billing are unaffected |
| `client->start()` | Join → wait for the first frame → publish → create task → subscribe → `LIVE` |
| `input.pushVideoFrame(frame)` / `pushAudioFrame(frame)` | **Mode 3**: frame input (`client` has equivalent methods) |
| `client->setResultStreamListener({onVideoFrame, onAudioFrame})` | AI frames in; either field may be omitted. **Once set, the SDK stops rendering the result into `videoContainer`** |
| `client->updateEffect(imageUrl, editingType)` / `updateEffect(const TCloudEffectUpdateOptions&)` | Switch image / editing requirement; the first non-empty URL is what creates the task (and starts billing) |
| `client->clearEffect()` | Ends the task and billing but keeps the room and publishing |
| `client->stop()` | Stop subscribing → end task → stop publishing → leave; idempotent, non-blocking |
| `client->destroy()` / `destroyAndWait(timeoutMs)` | Release; the latter also drains already-queued tasks (required before the host unloads the library; `timeoutMs` is currently ignored and it always returns `true`) |
| `client->getState()` / `getEffectUserId()` / `getTaskId()` / `getRemainingSeconds()` / `getStats()` | Read-only information |

> The realtime state enum is **`TCloudEffectRealtimeState`** (8 states: `IDLE` / `CAPTURING` /
> `CONNECTING` / `CREATING` / `LIVE` / `ENDING` / `ENDED` / `FAILED`). It is not task management's `TCE_TASK_STATE_*` (7 states); the numbers are also a cross-platform contract — do not
> map one onto the other by hand.

Task management C++ primary interface (mode 2: existing TRTC room, `tcloud_effect.hpp`):

| Interface | Description |
|---|---|
| `TCloudEffect::createEffectClient(options)` | Creates (assembles) a client; invalid parameters throw `TCloudEffectError` |
| `client->start()` | Starts stream creation; `ACTIVE` means live |
| `client->updateEffect(const TCloudEffectUpdateOptions&)` / `updateEffect(imageUrl, editingType = std::nullopt)` | Object form / legacy positional form: switch the editing requirement and reference images |
| `client->stop()` | Sends the stop request (idempotent) |
| `client->destroy()` / `destroyAndWait(timeoutMs)` | Releases the client; the latter waits for the internal thread |
| `client->getTaskId()` / `getEffectUserId()` / `getRemainingSeconds()` | Read-only information |
| `client->setOnStateChangeListener` / `setOnErrorListener` / `setLogger` | State, error and log callbacks |

Task management C ABI compatibility layer:

| Interface | Description |
|---|---|
| `tce_client_create(const tce_options*)` | Creates (assembles) a client; returns `NULL` on invalid parameters |
| `tce_client_start(client)` | Starts stream creation |
| `tce_client_update_effect(client, imageUrl, editingType)` | Legacy positional form: switch the reference image and editing scenario |
| `tce_client_update_effect_ex(client, const tce_update_options*)` | Object form: switch prompt / imageUrls / enhancePrompt / editingType |
| `tce_client_stop(client)` | Sends the stop request (idempotent) |
| `tce_client_destroy(client)` | Frees the handle; no callback after it returns |

**Read-only information (C ABI)**

| Interface | Description |
|---|---|
| `tce_client_get_task_id(client)` | Task identifier, an opaque string; `""` before creation |
| `tce_client_get_effect_user_id(client)` | Identity of the effect picture inside the room |
| `tce_client_get_remaining_seconds(client)` | Seconds remaining; `0` before the task goes live, which does **not** mean there is no limit |
| `tce_client_get_state(client)` | Current task state (`tce_task_state` value; a C-wrapper convenience — the C++ interface has no snapshot) |

State and error come only from listeners: C++ uses `setOnStateChangeListener` /
`setOnErrorListener`; the C ABI uses `tce_client_set_state_listener` /
`tce_client_set_error_listener`.

---

## 6. Best practices

### 6.1 userSig

- The userSig comes from exactly one source: `opt.user_sig_provider`. The SDK calls it when
  creating the task and before **every request** (keep-alive every 10 seconds). Static userSigs are
  no longer supported.
- In Mode 1 (full-link quick integration) and Mode 3 (frame processor) the provider is called for
  **two** identities: `anchorId` for joining the room and `effectUserId` for task-management
  authentication. If your signing service is per-identity, make sure the provider can return both;
  returning only `effectUserId` shows up as `start()` failing with "the host identity's userSig is
  empty".
- In mode 2, task-management requests authenticate as the **effect identity** (`effect_user_id`), so
  the provider is only ever called with that identity. The signature your RTC layer needs for the
  host identity is your own responsibility.

```cpp
static const char* TCE_CALL provide_sig(void* user_data, const char* user_id) {
    // ⚠️ return a cached value: this runs on the SDK's internal thread, no network here
    return sig_cache_get(user_id);
}

opt.user_sig_provider  = &provide_sig;
opt.user_sig_user_data = &my_context;
```

The C++ equivalent:

```cpp
rtc.setUserSigProvider([](const std::string& userId) {
    return sig_cache_get(userId);   // also cached and non-blocking
});
```

> **Important**
> - It is called on the SDK's internal thread, **not the UI thread**. Make it thread-safe,
>   non-blocking, and do not call back into this SDK from it.
> - Returning `NULL` or `""` fails that request with `TCE_ERROR_SIGNATURE_INVALID`.
> - **Rotate the userSig before it expires.** Once it expires, keep-alive requests fail and
>   the service automatically ends the task and stops billing; the only option then is to
>   create a new task.

### 6.2 Reference images and editing requirements

**Reference images**

| Form | Supported | Note |
|---|---|---|
| Public URL `https://…/ref.png` | Yes | **Recommended**; reusable across sessions; at most 2 images |
| `ssupload:?id=…` reference | No | The new protocol accepts `http(s)` URLs only |
| `data:image/…;base64,…` | No | Inline images exceed the request body limit |
| `blob:` / `file:` / local file path | No | The service cannot reach a local address |

Each URL is limited to 2048 characters and must not contain whitespace. An invalid reference
image makes `TCloudEffect::createEffectClient` throw `INVALID_REQUEST` immediately (the C ABI
`tce_client_create` returns `NULL`); when switching images, `updateEffect` returns `REJECTED`.

**Editing requirements: exactly one of `prompt` / `editingType`**

Creation must provide exactly one editing requirement; an update may provide at most one, and
omitting both reuses the last applied requirement.

- `prompt`: a natural-language description, non-empty and at most 4096 characters; using it
  uses the default **VU V2 model** (`TCloudEffectModel::EDITING_VU_V2` in C++, or may be set explicitly;
  `TCE_MODEL_EDITING_VU_V2` / `TCE_MODEL_EDITING_XX_2_2` in the C ABI).
- `editingType` / `editing_type`: a preset scenario; the server applies its built-in prompt.

The XX model has no prompt enhancement: the SDK never sends this field for it.
`enhancePrompt` / `enhance_prompt` applies to the `prompt` path only; with a preset scenario the
server decides.

When switching (`updateEffect` / `tce_client_update_effect_ex`): set at most one of `prompt` /
`editingType`; omitting `imageUrls` / `image_urls` **clears** the reference image, `[]` also
clears, and an array replaces; the update call does not carry `model`, which is fixed at creation.

```cpp
// C++: prompt form
TCloudEffectOptions options;
options.setRtcInfo(std::move(rtc))
       .setPrompt("Turn the background into a snowy mountain, keep the person and motion")
       .setModel(TCloudEffectModel::EDITING_VU_V2)
       .setImageUrls({"https://example.com/ref-1.png"});   // 0~2, optional

// C++: preset scenario form (legacy call still works)
TCloudEffectOptions legacy;
legacy.setRtcInfo(rtc)
      .setImageUrl("https://example.com/ref.png")
      .setEditingType(TCloudEffectEditingType::VIRTUAL_TRYON);
```

### 6.3 Billing and ending

- Billing starts when the task **goes live**: state `LIVE` in modes 1 and 3, `TCE_TASK_STATE_ACTIVE` in
  mode 2 (`CREATING` / `CAPTURING` / `CONNECTING` are not billed).
- In modes 1 and 3 there are two ways to stop billing: `clearEffect()` ends the task but keeps the room
  and publishing (the picture returns to the raw one), while `stop()` also tears down the
  subscription, the publishing and the room.
- In modes 1 and 3, if `imageUrl` is empty at creation and the first `updateEffect()` carries the
  image, **the task is created at that moment**: `start()` only joins and publishes, free of charge.
  This suits hosts where billing should begin only when the user picks an image (e.g. the OBS plugin).
- In mode 2, `tce_client_stop()` / `client->stop()` ends the task and stops billing; it is idempotent.
- If the process is killed, the SDK **cannot guarantee** the stop request is delivered;
  the service ends the task and stops billing once the keep-alive timeout (about 30 s) elapses.
- The task ends automatically when the per-session limit is reached (currently **5 minutes** by
  default) (`getRemainingSeconds()` reaches zero).

### 6.4 Service region

`opt.region` is optional and selects the service backend:

- `TCE_REGION_CN` (default): the mainland China backend.
- `TCE_REGION_GLOBAL`: the global backend.

Use the default for mainland China (a zero-initialised struct is already `TCE_REGION_CN`); set
`TCE_REGION_GLOBAL` for overseas services. The endpoint is built into the SDK — no extra
configuration is needed. Out-of-range values fall back to the default region.

### 6.5 Threading and lifetime

- All API functions are **thread-safe** and never block on network I/O.
- By default callbacks run on the **SDK's internal worker thread**. A macOS host's main thread is
  typically the AppKit / Qt queue, so if you need callbacks on your UI thread, provide `opt.post`; it
  must invoke the task **exactly once**:

```cpp
static void TCE_CALL post_to_ui(void* user_data, tce_task_fn task, void* task_user_data) {
    // For example OBS:
    //   obs_queue_task(OBS_TASK_UI, task, task_user_data, false);
    // Whatever the mechanism, it must eventually call task(task_user_data) once.
}

opt.post           = &post_to_ui;
opt.post_user_data = &my_loop;
```

- The `message` / `detail` strings passed to a callback are **valid only for the duration of that
  call**; copy them if you need to keep them.
- Calling `tce_client_stop()` and `tce_client_update_effect()` from inside a callback is safe;
  **do not destroy the handle from inside a callback**.
- After `tce_client_destroy()` returns, no further callback runs, even ones already sitting in
  your `post` queue (they become no-ops).
- `tce_client_destroy()` does not wait for in-flight requests: the underlying thread may outlive
  the call by up to one request timeout (about 20 s). If the host unloads the library at runtime
  (a macOS plugin), you must use `tce_client_destroy_and_wait()` instead — see 3.3.

Mode 3 (frame processor) adds four more rules:

- `pushVideoFrame` / `pushAudioFrame` may be called **directly on the capture thread**; they never
  block on the network or rendering. When the bounded queue is full the oldest frame is dropped —
  see `getStats().droppedFrames`.
- `TCloudEffectExternalInput` does **not** own the client: the client must outlive the handle.
  Call `deactivate()` when the session ends; pushes then become no-ops and the handle can be
  destroyed safely.
- Result frames use **borrow semantics**: they are valid only during the callback and the pointers
  die on return. Copy them if you need to keep them (encoder, render thread, `QImage` conversion…).
- Before the host module is unloaded (`dlclose` of a macOS plugin) you must call
  `destroyAndWait(timeoutMs)`; with `destroy()` alone a worker thread can outlive the unloaded
  code segment and call back into a dangling function pointer.

### 6.6 Device and rendering rules for mode 1

Mode 1 (`createCameraInput`) hands capture and rendering to the SDK, and comes with a few hard rules:

- **The camera is a device-level exclusive resource.** TRTC's device APIs follow the **last call**:
  once the SDK has opened the camera, opening it again in the host fails or the two fight over the
  device. If your host is already capturing, use **mode 3** instead.
- **Permissions are the host's job.** The SDK never shows a permission prompt and does no device
  management. On macOS, declare `NSCameraUsageDescription` and `NSMicrophoneUsageDescription` in
  `Info.plist`; with `withAudio=false` no microphone permission is needed.
- **Rendering and callbacks are mutually exclusive.** Once `setVideoContainer(...)` is provided the
  SDK draws the AI picture into that window itself and **stops delivering per-frame callbacks**;
  without it the result frames only arrive through `setResultStreamListener()` and you render them.
- **The local-preview window is optional.** Without `setCameraContainer(...)` the camera still
  captures and publishes; there is no local preview.
- **Mode 1 and mode 3 are mutually exclusive.** `createCameraInput(...)` and
  `createExternalInput(...)` are mutually exclusive; the later call wins, and both must happen
  before `start()`.
- **`TCloudEffectCameraInput` does not own the client either**: the client must outlive the handle.
  `deactivate()` stops camera capture (no more upstream picture) but **does not affect the running
  task or its billing**.

---

## 7. Error codes

| Code | Description | Suggested action |
|---|---|---|
| `TCE_ERROR_INVALID_REQUEST` | Invalid parameters: missing required fields, bad format, unsupported `editing_type`, invalid image URL | Fix the parameters and retry; do not retry the identical request |
| `TCE_ERROR_SIGNATURE_INVALID` | Authentication failed: the userSig is invalid or expired, or the system clock deviates too far | Check that `tce_user_sig_provider` returns a valid signature for the effect identity; check the system clock if needed |
| `TCE_ERROR_CONCURRENCY_LIMIT` | Too many concurrent tasks | End some tasks and retry |
| `TCE_ERROR_SESSION_NOT_FOUND` | The task does not exist; it may have ended or been reclaimed | Create a new task |
| `TCE_ERROR_RESOURCE_UNAVAILABLE` | The effect resource is temporarily unavailable | Retry later |
| `TCE_ERROR_SERVICE_UNAVAILABLE` | The service is temporarily unavailable. Every unrecognized error falls back to this code | Retry later |
| `TCE_ERROR_MEDIA_ERROR` | **realtime link only (modes 1 / 3)**: join/publish/subscribe failure, or `start()` failing in a stub build | Check that TRTC is linked and the room credentials are valid; a stub build must be recompiled with TRTC enabled |

Whether a retry is advisable can be checked with `tce_error_is_retryable(int code)` (it returns 1 for
`TCE_ERROR_SERVICE_UNAVAILABLE` and `TCE_ERROR_RESOURCE_UNAVAILABLE`).

> The task-management interface of mode 2 (existing TRTC room) never produces media error codes. The
> enum member `TCE_ERROR_CAMERA_PERMISSION_DENIED` (`6`) is kept for cross-platform number parity:
> this platform does not request device permissions on your behalf, so a denied permission surfaces
> as `MEDIA_ERROR` (mode 1) or is handled by the host (mode 3, where the host feeds the frames).

---

## 8. FAQ

| Symptom | Likely cause | What to do |
|---|---|---|
| `tce_client_create` returns `NULL` / C++ `createEffectClient` throws `TCloudEffectError` | A required field is empty; `anchor_id` equals `effect_user_id`; `user_sig_provider` not set or returning empty; the image URL is invalid (the C ABI also needs an exact `struct_size`) | Check 4.2 / 4.3 against `API.md` 2.2 / 3.2 / 3.3 |
| Updating the UI from a callback hangs or crashes | Callbacks run on the SDK worker thread by default | Marshal them with `opt.post` (6.5) |
| The process keeps resources after exiting | `tce_client_destroy()` / C++ `destroy()` was never called | Destroy the handle on the exit path (4.6) |
| Task closes automatically about 15 seconds after going live | No video uplink within 15 seconds after going live | Publish first, or start publishing within 15 s |
| Task created, but the effect picture never arrives | Subscribing to an identity other than `tce_client_get_effect_user_id()` | Check the identity and the subscription path |
| The picture has black bars | Capture aspect ratio does not match the display area | Set the capture profile explicitly |
| The effect stops mid-session | The userSig expired during the session | Make `tce_user_sig_provider` return a fresh signature before expiry (6.1) |
| Switching effects has no effect | The task is not `TCE_TASK_STATE_ACTIVE` | Check the `tce_client_update_effect` result; if `NOT_READY`, queue and retry |

---

## 9. Changelog

| Date | Version | Notes |
|---|---|---|
| 2026-12-30 | 1.6.0 | Added the XX model `editing_xx_2_2` (enum value `3`): supports `prompt` and preset scenarios, 1 reference image only, no prompt enhancement; output resolution is sent as WxH pixel pairs in the orientation of the captured picture (720p → `1280x720` / `720x1280`, 1080p → `1920x1088` / `1088x1920`); the prompt length limit is now 4096 characters (4K); added "mode 1: full-link quick integration": the SDK owns camera capture and result rendering (`createCameraInput` / `setVideoContainer` / `setCameraContainer`); Windows delivery supports x64 / Win32 with a demo.; added explicit orientation resolutions to `TCloudEffectResolution`: `720x1280` (portrait 720p), `1280x720` (landscape 720p), `1080x1920` (portrait 1080p), and `1920x1080` (landscape 1080p); `TCloudEffectClient` and `TCloudEffectRealtimeClient` map explicit values consistently (VU models fold them to `720p` / `1080p`; the XX model sends the matching pixel pair, with the 1080 tier aligned to `1088x1920` / `1920x1088`); the legacy `P720` / `P1080` values are deprecated but keep their existing behavior. |
| 2026-12-28 | 1.5.0 | Added prompt-based editing: `prompt`, `imageUrls` (0~2), `enhancePrompt`, `model`, `resolution`, mutually exclusive with `editingType` / `editing_type`, reference images accept http(s) URLs only, and omitting `ImageUrls` clears the reference image; the C ABI `tce_options` gains fields and `struct_size` is matched exactly, so consumers must recompile against the new header; the SDK default model is now `editing_vu_v2` (used when unset; explicit `EDITING_VU_V1` keeps legacy behavior); the realtime link defaults to the TRTC sub-instance (`useSubCloud`, default `true`) without occupying the host TRTC main instance. |
| 2026-11-26 | 1.4.1 | Docs: added the "Integration Modes and the Two Links" section, clarifying the control-plane responsibilities and the `effectUserId` hand-off, with a control-plane sequence diagram; completed the **realtime link** — scope is now described per mode, section 5 gains a realtime interface table, `userSigProvider` is documented as receiving both `anchorId` and `effectUserId`, billing covers `clearEffect()` and "the task is created on the first `updateEffect`", threading covers borrow semantics, the input-handle lifetime and the `destroyAndWait` unload requirement. No interface or behavior changes. |
| 2026-11-25 | 1.4.0 | Aligned with Web / Android / iOS 1.4.0: `user_sig_provider` is the only and mandatory credential source, control-plane requests authenticate as the effect identity, `anchor_id` and `effect_user_id` must differ, media error codes and the public enum-name converters are complete, and the effective region is logged on start. **Added the C++ primary interface (static library only)**; the C ABI remains as a compatibility layer; the troubleshooting endpoint override was removed; the demo statically links the C++ interface. |
| 2026-11-20 | 1.0.0 | First release: create, switch and end effect tasks; task state and billing boundaries; unified state/error callbacks and error-code mapping; diagnostic logging. macOS release. |

> The interface contract matches the Android / Web / iOS SDKs shipped in the same batch, so protocol
> behaviour can be compared across platforms.
