# Real-Time Editing macOS SDK (C/C++) · Integration

> **Last updated**: 2026-12-14　　**SDK version**: 1.5.0　　**Platform**: macOS 11.0 or later (C++17, system HTTP stack)

This document is for developers integrating the real-time editing capability into a macOS
app. For parameters, return values, states, and error codes, see `API.md`.

This platform shares the same interface contract and threading model as the other platforms.
Artifacts, build and linking, and the unload requirement are collected in section 3.

---

## 1. Overview

Real-time editing processes your live audio/video picture in the cloud, produces one **effect
picture**, and pushes it into your real-time communication room under a separate identity.
You subscribe to that identity and render it.

Four capabilities are available:

| Capability | `editing_type` enum member | Description |
|---|---|---|
| Style rendering | `TCE_EDITING_TYPE_STYLE_TRANSFER` | Applies the overall style of the reference image |
| Virtual try-on | `TCE_EDITING_TYPE_VIRTUAL_TRYON` | Composes clothing from the reference image onto the person |
| Subject replacement | `TCE_EDITING_TYPE_SUBJECT_REPLACEMENT` | Replaces the subject with the one in the reference image |
| Background replacement | `TCE_EDITING_TYPE_BACKGROUND_REPLACEMENT` | Replaces the background with the reference image |

In addition to the preset scenarios above, 1.5.0 lets you describe the target effect directly
with a natural-language `prompt` (recommended). `prompt` and `editingType` / `editing_type` are
mutually exclusive; see 6.2.

### 1.1 Scope

The SDK offers two integration modes (see 1.3):

| | Mode A: built-in link integration (recommended) | Mode B: self-built link integration |
|---|---|---|
| The SDK does | Effect task **plus join, publish, subscribe, and frame delivery** | The effect task only |
| Who owns RTC | The SDK (TRTC internally) | Your own RTC stack |
| You do | Capture, render, and everything after you receive a frame | Capture, join, publish, subscribe, render |

The SDK does **not** provide camera/microphone capture, device management, or any UI.
In Mode B the only hand-off is **`tce_client_get_effect_user_id(client)`**: subscribe to that
identity to receive the effect picture. In Mode A the SDK subscribes internally and you receive
frames through `setResultStreamListener`.

TRTC is not bundled with the SDK (host dependency); Mode A uses a TRTC sub-cloud instance by
default, so the host's own TRTC main instance is not occupied.

### 1.2 Requirements

| Item | Detail |
|---|---|
| OS | macOS 11.0 or later (the floor OBS 30+ supports) |
| Compiler | Xcode 14 / AppleClang or later (C++17, including ObjC++) |
| HTTP stack | System NSURLSession (Foundation) |
| Runtime | libc++ (shipped with the OS) |
| Third-party dependencies | **None** (links `-framework Foundation` only) |
| Network | Public HTTPS access (TLS 1.2 or later); the reference image must be reachable by the service; ATS already requires TLS 1.2+, no extra configuration |

### 1.3 Integration Modes and Responsibilities

The C/C++ SDK provides two entry points in the same static library. Both share one task-management
implementation; choose as needed:

| | Mode A: built-in link integration (recommended) | Mode B: self-built link integration |
|---|---|---|
| Header | `tcloudeffect_realtime.hpp` | `tcloud_effect.hpp` (and `tcloud_effect.h`) |
| The SDK handles | Task **plus join, publish, subscribe, frame pull** | Task / switch / end only |
| RTC owner | The SDK (TRTC internally) | Your own RTC |
| You do | Push frames (`pushVideoFrame`), receive frames (`setResultStreamListener`) | Join, publish, and subscribe to `effectUserId` yourself |
| Good for | Hosts that already capture and render and would rather not touch RTC APIs | Hosts that own their RTC orchestration |
| Billing | Starts when the task goes live | Same |

TRTC is a **host dependency**: Mode A requires linking TRTC (`TXLiteAVSDK_TRTC`) in the final link
step; the SDK never bundles or links it. Both modes take `userSig` from the integrator.

#### 1.3.1 Built-in Link Integration (Mode A)

The built-in link is compiled into the same static library as task management. The shipped
package already includes the real implementation (host links the TRTC SDK of the same architecture);
see section 3 for building from source:

```cpp
TCloudEffectRtcInfo rtc;
rtc.setAppId(appId).setRoomId(roomId)
   .setAnchorId(anchorId)          // publishing identity
   .setEffectUserId(effectUserId)  // effect-picture identity (also used for task-management auth)
   .setUserSigProvider([...](const std::string& uid) { return serverIssuedSig(uid); });

TCloudEffectRealtimeOptions opt(rtc);
opt.setImageUrl("")                     // empty = join and publish only; task is created on the first updateEffect
   .setVideoProfile({1280, 720, 24, 1600});

auto client = TCloudEffectRealtime::createRealtimeClient(std::move(opt));  // throws TCloudEffectError on bad input
client->setResultStreamListener({
    [](const TCloudEffectVideoFrame& f) { /* AI picture (format per frame.format: I420 / BGRA / RGBA, with linesize) */ },
    [](const TCloudEffectAudioFrame& f) { /* AI audio (interleaved s16) */ }});

// Create the external input first, then start()
auto input = client->createExternalInput({1280, 720, 24, 1600}, /*withAudio=*/true);
client->start();

// On the capture thread, every frame
TCloudEffectVideoFrame frame;
frame.data[0] = y; frame.data[1] = u; frame.data[2] = v;
frame.linesize[0] = w; frame.linesize[1] = w / 2; frame.linesize[2] = w / 2;
frame.width = w; frame.height = h; frame.format = TCloudEffectPixelFormat::I420;
input.pushVideoFrame(frame);            // the buffer is yours again as soon as this returns

client->updateEffect(imageUrl);         // switch image; the first call creates the task
client->stop();
input.deactivate();                     // later pushes become no-ops
client->destroyAndWait(3000);           // required before the host unloads the library
```

| Constraint | Detail |
|---|---|
| Built without TRTC | Compiled as a stub: `start()` fails with `MEDIA_ERROR`, task management keeps working |
| Input frame lifetime | Reusable as soon as `pushVideoFrame` returns (the SDK deep-copies) |
| Result frame lifetime | **Valid only during the callback**; copy it if you need to keep it |
| Audio uplink | Decided by `createExternalInput(profile, withAudio)`, default `false`; `pushAudioFrame` is dropped when off |
| Audio downlink | The result audio is not played locally (callback only), avoiding host-voice echo |
| TRTC version | Chosen by you; the SDK does not pin it, but headers must match the runtime |

> A CLI demo ships with the repository: `demo/realtime-cli`. It defaults to a dry run (parameter
> validation plus create/destroy — no network, no billing); `--live` actually joins, publishes, and
> creates the task (**billed**). The windowed demo under `demo/macOS` is a Mode B example.

#### 1.3.2 Self-Built Link Integration (Mode B)


| | Real-Time Editing SDK | Integrator |
|---|---|---|
| What it does | Create, switch, and end effect tasks; maintain state and billing | Capture, join, publish, subscribe, render |
| Credentials | `anchorId` / `effectUserId` + `userSigProvider` | Same |
| Hand-off | `tce_client_get_effect_user_id(client)` | Subscribe to that identity |

`anchorId` is the host identity that publishes the input stream; `effectUserId` is the effect-picture
identity. Both `userSig` values are issued by your business server and fetched per identity through `userSigProvider(userId)` (the SDK does not accept a static `userSig` field).



Join and publish with your RTC as `anchorId`, then create the effect task. After the task goes live,
subscribe to the identity returned by `tce_client_get_effect_user_id(client)`.

#### 1.3.3 Integration Sequence

Mode A (built-in link integration — room and subscription live inside the SDK):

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
    SDK->>TRTC: Join as anchorId and publish
    SDK-->>App: onStateChange(CAPTURING → CONNECTING → CREATING → LIVE)
    App->>SDK: pushVideoFrame (every frame, capture thread)
    SDK->>TRTC: Publish upstream
    SDK-->>App: onVideoFrame (AI picture)
    App->>SDK: updateEffect / clearEffect / stop
    SDK->>TRTC: Stop publishing, leave the room
```

Mode B (self-built link integration):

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
    App->>SDK: Switch effects / stop
    App->>TRTC: Stop subscribing / leave the room
```

---

## 2. Prerequisites

| Item | Description |
|---|---|
| Service enabled | No separate activation is required. A single task is capped at 5 minutes in the current version |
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
| Recommended | **C++ static linking**, especially inside an `.app` / `.bundle` |
| Built-in link (Mode A) | Shipped static library includes the real implementation; host links the TRTC SDK of the same architecture. Source builds need `-DTCE_WITH_TRTC=ON -DTRTC_ROOT=<dir>` or `build-macos.sh --with-trtc` |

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

#### C++ static linking (recommended)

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
so `destroy()` alone is even less safe), just don't expect a timeout signal from it.

- `tce_client_destroy()` does not wait for in-flight requests (see 6.5) and is **not sufficient**
  for a safe unload;
- the best practice is to call `tce_client_stop()` early so the worker is idle by unload time, which
  makes the wait a matter of milliseconds; only an in-flight request makes it run to the timeout
  (at most one read timeout, 20 s by default);
- it blocks and **must not be called from inside a callback**.

---

## 4. Quick start

> This section covers the task-management interface shared by both modes. For the full Mode A
> `start()` walkthrough (push frames in, receive frames out) see 1.3.1; in Mode B you join and
> publish yourself and subscribe to the effect picture as described in 4.1 and 4.4.

### 4.1 Order

In Mode A (built-in link integration), `start()` joins, publishes, creates the task, and subscribes.

In Mode B (self-built link integration):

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
           .setModel(TCloudEffectModel::EDITING_VU_V2)        // default is v2; may also be set explicitly
           .setImageUrls({"https://example.com/ref-1.png"})   // optional, 0~2 images
           .setEnhancePrompt(true)                            // optional
           .setResolution(TCloudEffectResolution::P1080)      // optional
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

// Option 1: prompt (recommended) — exactly one of prompt / editing_type
opt.prompt           = "Turn the background into a snowy mountain, keep the person and motion";
opt.model            = TCE_MODEL_EDITING_VU_V2;   // default is v2; may also be set explicitly
const char* refs[]   = {"https://example.com/ref-1.png"};
opt.image_urls       = refs;                       // optional, 0~2
opt.image_urls_count = 1;
opt.enhance_prompt   = 1;                          // -1 unset / 0 false / 1 true
opt.resolution       = TCE_RESOLUTION_1080P;      // optional
opt.moderation_level = TCE_MODERATION_STRICT;
opt.region           = TCE_REGION_CN;   // optional: defaults to CN, use TCE_REGION_GLOBAL overseas

// Option 2: preset scenario (legacy call still works)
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

### 4.4 Subscribing to the effect picture (Mode B)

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

**Object form (recommended, C ABI)**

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

Built-in link integration (Mode A, `tcloudeffect_realtime.hpp`):

| Interface | Description |
|---|---|
| `TCloudEffectRealtime::createRealtimeClient(options)` | Creates (assembles) the client; invalid parameters throw `TCloudEffectError` |
| `client->createExternalInput(profile, withAudio)` | External-input handle: publish profile plus whether audio goes upstream (default `false`) |
| `client->start()` | Join → wait for the first frame → publish → create task → subscribe → `LIVE` |
| `input.pushVideoFrame(frame)` / `pushAudioFrame(frame)` | Frame input (`client` has equivalent methods) |
| `client->setResultStreamListener({onVideoFrame, onAudioFrame})` | AI frames in; either field may be omitted |
| `client->updateEffect(imageUrl, editingType)` / `updateEffect(const TCloudEffectUpdateOptions&)` | Switch image / editing requirement; the first non-empty URL is what creates the task (and starts billing) |
| `client->clearEffect()` | Ends the task and billing but keeps the room and publishing |
| `client->stop()` | Stop subscribing → end task → stop publishing → leave; idempotent, non-blocking |
| `client->destroy()` / `destroyAndWait(timeoutMs)` | Release; the latter also drains already-queued tasks (required before the host unloads the library; `timeoutMs` is currently ignored and it always returns `true`) |
| `client->getState()` / `getEffectUserId()` / `getTaskId()` / `getRemainingSeconds()` / `getStats()` | Read-only information |

> The realtime state enum is **`TCloudEffectRealtimeState`** (8 states: `IDLE` / `CAPTURING` /
> `CONNECTING` / `CREATING` / `LIVE` / `ENDING` / `ENDED` / `FAILED`). It is not task management's `TCE_TASK_STATE_*` (7 states); the numbers are also a cross-platform contract — do not
> map one onto the other by hand.

Task management C++ primary interface (Mode B, self-built link integration, `tcloud_effect.hpp`):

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
- In Mode A (built-in link integration) the provider is called for **two** identities: `anchorId` for joining the
  room and `effectUserId` for task-management authentication. If your signing service is per-identity,
  make sure the provider can return both; returning only `effectUserId` shows up as `start()`
  failing with "the host identity's userSig is empty".
- In Mode B, task-management requests authenticate as the **effect identity** (`effect_user_id`), so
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

- `prompt`: a natural-language description, non-empty and at most 1000 characters; using it
  uses the default **v2 model** (`TCloudEffectModel::EDITING_VU_V2` in C++, or may be set explicitly;
  `TCE_MODEL_EDITING_VU_V2` in the C ABI).
- `editingType` / `editing_type`: a preset scenario; the server applies its built-in prompt.

`enhancePrompt` / `enhance_prompt` applies to the `prompt` path only; with a preset scenario the
server decides.

When switching (`updateEffect` / `tce_client_update_effect_ex`): set at most one of `prompt` /
`editingType`; omitting `imageUrls` / `image_urls` **clears** the reference image, `[]` also
clears, and an array replaces; the update call does not carry `model`, which is fixed at creation.

```cpp
// C++: prompt form (recommended)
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

- Billing starts when the task **goes live**: state `LIVE` in Mode A, `TCE_TASK_STATE_ACTIVE` in
  Mode B (`CREATING` / `CAPTURING` / `CONNECTING` are not billed).
- In Mode A there are two ways to stop billing: `clearEffect()` ends the task but keeps the room and
  publishing (the picture returns to the raw one), while `stop()` also tears down the subscription,
  the publishing and the room.
- In Mode A, if `imageUrl` is empty at creation and the first `updateEffect()` carries the image,
  **the task is created at that moment**: `start()` only joins and publishes, free of charge. This
  suits hosts where billing should begin only when the user picks an image (e.g. the OBS plugin).
- In Mode B, `tce_client_stop()` / `client->stop()` ends the task and stops billing; it is idempotent.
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
  usually the AppKit / Qt queue, so if you need callbacks on your UI thread, provide `opt.post`; it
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

Mode A (built-in link integration) adds four more rules:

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

Use `tce_error_is_retryable(int code)` to decide: it returns `1` for `TCE_ERROR_SERVICE_UNAVAILABLE`
and `TCE_ERROR_RESOURCE_UNAVAILABLE`.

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
| 2026-12-14 | 1.5.0 | Added prompt-based editing: `prompt`, `imageUrls` (0~2), `enhancePrompt`, `model`, `resolution`; `prompt` and `editingType` / `editing_type` are mutually exclusive; `UNSPECIFIED` removed (unset is `std::nullopt` / `0`); reference images now accept `http(s)` URLs only (`ssupload` removed); `updateEffect` gained the object form (C ABI: `tce_update_options` + `tce_client_update_effect_ex`), and omitting `ImageUrls` clears the reference image; C ABI `tce_options` gained new fields and `struct_size` is matched exactly, so consumers must recompile against the new header. |
| 2026-11-26 | 1.4.1 | Docs: completed **Mode A (realtime link)**. Scope is now described per mode; section 5 gains a realtime interface table; `userSigProvider` is documented as receiving both `anchorId` and `effectUserId`; billing covers `clearEffect()` and "the task is created on the first `updateEffect`"; threading covers borrow semantics, the input-handle lifetime and the `destroyAndWait` unload requirement. |
| 2026-11-26 | 1.4.1 | Docs: added the "Integration Modes and the Two Links" section, clarifying the control-plane responsibilities and the `effectUserId` hand-off, with a control-plane sequence diagram. No interface or behavior changes. |
| 2026-11-25 | 1.4.0 | Aligned with Web / Android / iOS 1.4.0: `user_sig_provider` is the only and mandatory credential source, control-plane requests authenticate as the effect identity, `anchor_id` and `effect_user_id` must differ, media error codes and the public enum-name converters are complete, and the effective region is logged on start. **Added the C++ primary interface (static library only)**; the C ABI remains as a compatibility layer; the troubleshooting endpoint override was removed; the demo statically links the C++ interface. |
| 2026-11-20 | 1.0.0 | First release: create, switch and end effect tasks; task state and billing boundaries; unified state/error callbacks and error-code mapping; diagnostic logging. macOS release. |

> The interface contract matches the Android / Web / iOS SDKs shipped in the same batch, so protocol
> behaviour can be compared across platforms.
