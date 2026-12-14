# Real-Time Editing SDK (C/C++) · API reference

> **Last updated**: 2026-11-26　　**SDK version**: 1.4.1　　**Platform**: Windows 7 SP1 or later / macOS 11.0 or later (C++17)

This document describes the public interfaces, parameters, return values, states, and error
codes of the Windows / macOS SDK. The **primary interface on desktop is C++** (section 2); the
C ABI (`tcloud_effect.h`) is a thin wrapper over it for OBS plugins / pure C hosts
(sections 3–8). **The built-in link integration (Mode A)** is the second C++ entry point, static library only —
see section 9. For the integration flow and best practices, see `Integration.md`.

> Enum values, the state machine, error codes and the threading model are identical on every
> platform; only the call shape (C++ methods / C functions) and the artifacts differ
> (see section 3 of `Integration.md`).

---

## 1. Interface summary

C++ primary interface (section 2):

| Interface / object | Description |
|---|---|
| `TCloudEffect::createEffectClient(options)` | Creates (assembles) a client; invalid parameters throw `TCloudEffectError` |
| `TCloudEffectClient::start()` | Starts stream creation |
| `TCloudEffectClient::updateEffect(imageUrl, editingType)` | Switches the reference image and capability |
| `TCloudEffectClient::stop()` | Sends the stop request and stops billing |
| `TCloudEffectClient::setOnStateChangeListener` / `setOnErrorListener` / `setLogger` | Registers callbacks |
| `TCloudEffectClient::getTaskId` / `getEffectUserId` / `getRemainingSeconds` | Read-only identifiers |
| `TCloudEffectClient::destroy()` / `destroyAndWait(timeoutMs)` | Releases the client; the latter waits for the internal thread |

The C ABI compatibility layer (section 3 onwards) exposes the same capabilities as `tce_*`.

Built-in link integration (Mode A, section 9, `tcloudeffect_realtime.hpp`): the SDK joins, publishes and
subscribes by itself; you only push frames in and receive frames out. It is compiled into the
**same static library** as task management and shares that implementation, so behaviour cannot
drift.

| Interface / object | Description |
|---|---|
| `TCloudEffectRealtime::createRealtimeClient(options)` | Creates (assembles) the realtime client; invalid parameters throw `TCloudEffectError` |
| `TCloudEffectRealtimeClient::createExternalInput(profile, withAudio)` | External-input handle: publish profile plus whether audio goes upstream |
| `TCloudEffectRealtimeClient::start()` / `stop()` | Start (join → create task → subscribe) / end (unsubscribe → end task → leave) |
| `TCloudEffectExternalInput::pushVideoFrame` / `pushAudioFrame` | Frame input; the client exposes equivalent methods |
| `TCloudEffectRealtimeClient::setResultStreamListener` | Receives AI video/audio frames |
| `TCloudEffectRealtimeClient::updateEffect` / `clearEffect` | Switch image (the first call creates the task) / end the task but keep publishing |

---

## 2. Importing and the C++ primary interface

Windows / macOS ship two headers and two delivery forms:

| Header | Language | Linking | Exported surface |
|---|---|---|---|
| `tcloud_effect.hpp` | C++17 | **Static library**: `tcloud_effect_static.lib` / `libtcloud_effect.a` | `TCloudEffect*` classes (primary) |
| `tcloud_effect.h` | C99 | DLL: `tcloud_effect.dll`; static linking also possible | `tce_*` C ABI (compatibility) |

> ⚠️ The C++ interface is **only** available from the static library; the DLL exports only the
> C ABI. Do not use this header with the DLL, and do not link the static library and the DLL
> import library into the same host. The C++ interface requires the same toolchain and runtime
> library as your application (MSVC `/MD` or `/MDd`; libc++ on macOS).

The C++ interface mirrors the Web / Android / iOS task-management API word for word. Sections 3–8
are the C ABI reference for pure C hosts (OBS plugins, etc.).

### 2.1 Creating: `TCloudEffect::createEffectClient(options)`

```cpp
#include "tcloud_effect.hpp"

TCloudEffectRtcInfo rtc;
rtc.setAppId(appId)
   .setRoomId(roomId)
   .setAnchorId(anchorId)                 // host identity (what the service pulls)
   .setEffectUserId(effectUserId)         // effect identity: subscribe to it; also authenticates control requests
   .setUserSigProvider([](const std::string& userId) {
       return sigCache.get(userId);       // cached lookup, never a network call here
   });

TCloudEffectOptions options;
options.setRtcInfo(std::move(rtc))
       .setImageUrl(imageUrl)
       .setEditingType(TCloudEffectEditingType::VIRTUAL_TRYON)
       .setModerationLevel(TCloudEffectModerationLevel::STRICT)
       .setRegion(TCloudEffectRegion::CN);   // optional; defaults to mainland China

std::unique_ptr<TCloudEffectClient> client =
    TCloudEffect::createEffectClient(std::move(options));   // synchronous; state = IDLE
```

Invalid parameters **throw `TCloudEffectError`** synchronously
(`getCode() == INVALID_REQUEST`; `SIGNATURE_INVALID` when the provider cannot produce a
signature), without firing any listener. Runtime failures still only go through
`setOnErrorListener`.

### 2.2 `TCloudEffectOptions` / `TCloudEffectRtcInfo`

`TCloudEffectOptions`:

| Member | Description |
|---|---|
| `setRtcInfo(value)` | Room and identity information, see below |
| `setImageUrl(url)` | Reference image: a public `http(s)` URL or `ssupload:?id=…`; **no base64** |
| `setEditingType(type)` | Editing scenario; must not be `UNSPECIFIED` at creation |
| `setModerationLevel(level)` | `STRICT` (default) / `OFF` |
| `setRegion(region)` | `CN` (default) / `GLOBAL` |
| `setCallbackDispatcher(fn)` | Marshals callbacks onto your thread; see 2.4 |

All setters return the object itself (fluent); matching `getXxx()` accessors exist.

`TCloudEffectRtcInfo`:

| Member | Required | Description |
|---|---|---|
| `setAppId` | Yes | The SDKAppID of your RTC application (digit string) |
| `setRoomId` | Yes | Room ID, `[A-Za-z0-9_-]{1,32}` |
| `setAnchorId` | Yes | Host identity: the service pulls this stream; must differ from `effectUserId` |
| `setEffectUserId` | Yes | Effect picture identity: subscribe to it; **control requests authenticate as it** |
| `setUserSigProvider` | Yes | `std::function<std::string(const std::string&)>`, fetched per userId |

> ⚠️ The provider is called before **every request** (keep-alive every 10 seconds). It must be
> thread-safe, non-blocking and return a cached value. Returning an empty string fails that
> request with `SIGNATURE_INVALID`. The signature your RTC layer needs for the host identity is
> your own responsibility; task management only ever calls the provider with the effect
> identity.

### 2.3 `TCloudEffectClient`

| Method | Description |
|---|---|
| `start()` | Starts creating the task; repeated calls have no effect. Success = `ACTIVE` on `onStateChange` (billing starts) |
| `updateEffect(imageUrl, editingType)` | Switches image/scenario; returns `TCloudEffectUpdateResult` (local acceptance only) |
| `stop()` | Ends the task and stops billing; completion is `ENDED`; idempotent |
| `setOnStateChangeListener(fn)` | `fn(TCloudEffectTaskState)`, new states only; empty function clears |
| `setOnErrorListener(fn)` | `fn(const std::string& message, const TCloudEffectError& error)`, the only error channel |
| `setLogger(fn)` | Diagnostic log `fn(const std::string&)` |
| `getTaskId()` | Task id; empty before creation |
| `getEffectUserId()` | Effect picture identity (subscribe to it) |
| `getRemainingSeconds()` | Seconds left in this session; **0 before creation, not "unlimited"** |
| `destroy()` | Non-blocking release; no callback afterwards; the destructor does the same; idempotent |
| `destroyAndWait(timeoutMs)` | Releases and waits for the internal thread; required before unloading the module |

Set listeners/logging before `start()`. The C++ interface **has no state snapshot**; keep the
last state yourself in `onStateChange`.

`TCloudEffectUpdateResult`: `ACCEPTED` (sent) / `NOT_READY` (task not ACTIVE; queue and retry) /
`REJECTED` (local validation failed) / `RELEASED` (task ended).

### 2.4 Callback threading and the dispatcher

Callbacks run on the SDK worker thread by default. To marshal them onto a UI thread, pass a
dispatcher through `TCloudEffectOptions::setCallbackDispatcher`:

```cpp
options.setCallbackDispatcher([](std::function<void()> task) {
    PostToUiThread(std::move(task));   // must run exactly once
});
```

After `destroy()`, tasks already dispatched become no-ops (the host must still execute them
once to release resources).

### 2.5 Lifecycle and unload

1. `createEffectClient(options)` — assembles only, does not start
2. `setOnStateChangeListener` / `setOnErrorListener` / `setLogger`
3. `start()` — asynchronous; `ACTIVE` means live (billing starts)
4. `updateEffect(...)` / `stop()`
5. `destroy()` (or the destructor); when the host unloads the library (e.g. an OBS plugin),
   call `destroyAndWait(timeoutMs)` before unloading.

### 2.6 Error object

```cpp
class TCloudEffectError : public std::exception {
  TCloudEffectErrorCode getCode() const;
  const std::string& getMessage() const;   // one sentence, safe to log
  const std::string& getDetail() const;    // troubleshooting only, never show to end users
  bool isRetryable() const;                // SERVICE_UNAVAILABLE / RESOURCE_UNAVAILABLE
  const char* what() const noexcept;
};
```

### 2.7 Enums and name converters

Enum values match Web / Android / iOS exactly (see section 8). The C++ types are `enum class`
with `UPPER_SNAKE` members. Name converters match Web / iOS:

```cpp
TCloudEffectTaskStateName(TCloudEffectTaskState::ACTIVE);              // "active"
TCloudEffectEditingTypeName(TCloudEffectEditingType::VIRTUAL_TRYON);   // "virtual_tryon"
TCloudEffectModerationLevelName(TCloudEffectModerationLevel::OFF);     // "off"
TCloudEffectRegionName(TCloudEffectRegion::GLOBAL);                    // "global"
TCloudEffectUpdateResultName(TCloudEffectUpdateResult::NOT_READY);     // "NOT_READY"
TCloudEffectErrorCodeName(TCloudEffectErrorCode::MEDIA_ERROR);         // "MEDIA_ERROR"
TCloudEffect::getVersion();                                            // "1.4.1"
```

---

> **Sections 3–8 document the C ABI compatibility layer** (`tcloud_effect.h`). C++ hosts only
> need section 2; read on for cross-language / pure C integration.

## 3. `tce_client_create(options)`

### 3.1 Description

```c
TCE_API tce_client* TCE_CALL tce_client_create(const tce_options* options);
```

Creates an effect client (**assembles only, does not start**). Invalid parameters **return `NULL`
synchronously**, without calling any listener.

Order:

1. `tce_client_set_state_listener(...)` / `tce_client_set_error_listener(...)` / `tce_client_set_log_listener(...)` (optional)
2. `tce_client_start(client)`

See 4.1 for these functions.

**Billing starts when the task is `TCE_TASK_STATE_ACTIVE`**; failures are reported through the
error listener.

**Stream creation is asynchronous**: after `tce_client_start()`, the service still initializes the
effect pipeline. During that time the task state is `TCE_TASK_STATE_INITIALIZING`
(`initializing` from `tce_task_state_name()`), which is normal — do not call the create API again
while it is in progress.

### 3.2 Parameters (`tce_options`)

> ⚠️ **Zero-initialise first** (`tce_options opt = {};` or `memset`), then set only the fields you
> need; anything left at 0 / `NULL` takes its default.

| Field | Type | Required | Description |
|---|---|---|---|
| `struct_size` | `size_t` | Yes | Must be **exactly** `sizeof(tce_options)`; it is the ABI handshake and any mismatch fails creation |
| `rtc_info` | `tce_rtc_info` | Yes | Room and identity information, see 3.3 |
| `image_url` | `const char*` | Yes | Reference image; a publicly reachable `http(s)` URL or an `ssupload:?id=…` reference |
| `editing_type` | `int` | Yes | Editing scenario, see 3.5; must not be `TCE_EDITING_TYPE_UNSPECIFIED` |
| `moderation_level` | `int` | No | Content moderation level, see 3.6; defaults to `TCE_MODERATION_STRICT` |
| `region` | `int` | No | Service region, see 3.8; defaults to `TCE_REGION_CN` |
| `user_sig_provider` | `tce_user_sig_provider` | Yes | Fetches a userSig on demand, see 3.4. **Static userSigs are no longer accepted** |
| `user_sig_user_data` | `void*` | No | Context pointer passed to `user_sig_provider` |
| `post` | `tce_post_fn` | No | Callback dispatcher, used to marshal callbacks onto your thread; see 6.3 |
| `post_user_data` | `void*` | No | Context pointer passed to `post` |

**Note**: the service endpoint is built into the SDK and needs no configuration; use `region` to
select the mainland China or global backend. Every request authenticates with the application ID
and the **effect identity** (`effect_user_id`) plus its userSig; the host identity is no longer used
for task-management authentication.

**Creation fails** (returns `NULL`) when: `struct_size` is too small; `app_id` is empty; `room_id` /
`anchor_id` / `effect_user_id` are empty or malformed; `anchor_id` equals `effect_user_id`;
`user_sig_provider` is not set or returns an empty signature for the effect identity; `image_url`
is invalid; `editing_type` is out of range or `UNSPECIFIED`.

### 3.3 `tce_rtc_info`

| Field | Type | Required | Description |
|---|---|---|---|
| `app_id` | `const char*` | Yes | The SDKAppID of your RTC application (digit string) |
| `room_id` | `const char*` | Yes | Room ID. Must be a string |
| `anchor_id` | `const char*` | Yes | Host identity — the identity you publish under. The service pulls this stream as its input |
| `effect_user_id` | `const char*` | Yes | Identity of the effect picture inside the room. You choose it; subscribe to it to receive the picture. **Control requests also authenticate as this identity** |

**Note**: `room_id`, `anchor_id`, and `effect_user_id` accept only letters, digits, underscore, and
hyphen, up to 32 characters. There is exactly one source for userSigs: `user_sig_provider`, queried
per `user_id` (task management only ever calls it with `effect_user_id`). The signature your RTC
layer needs to join/publish as the host identity is your own responsibility.

> **Important**
> `anchor_id` and `effect_user_id` must be different values and must not be swapped. If they are
> equal or swapped, the task goes live and billing starts, but the backend automatically closes
> the session after about 15 seconds without a video uplink, and no effect picture arrives.

### 3.4 `tce_user_sig_provider`

```c
typedef const char* (TCE_CALL *tce_user_sig_provider)(void* user_data, const char* user_id);
```

The **only** source of userSig. The SDK calls it once when creating the task and once **before
every request** (the keep-alive ticks every 10 seconds). The `user_id` argument is the identity the
request will use — task management always passes `effect_user_id`.

> **Important**
> - The implementation must be thread-safe: it is called on the SDK's internal thread, **not the
>   UI thread**.
> - It must not block and must not call back into this SDK.
> - The returned pointer only needs to stay valid until the call returns; the SDK copies it.
>   Returning `NULL` or `""` fails that request with `TCE_ERROR_SIGNATURE_INVALID`.
> - **Do not wait for `SIGNATURE_INVALID` before rotating the userSig.** Once it expires,
>   keep-alive requests fail and the service automatically ends the task and stops billing;
>   the only option then is to create a new task.

```cpp
static const char* TCE_CALL provide_sig(void* user_data, const char* user_id) {
    SigCache* cache = static_cast<SigCache*>(user_data);
    return cache->get(user_id);          // return a cached value, never fetch here
}

opt.user_sig_provider  = &provide_sig;
opt.user_sig_user_data = &sig_cache;
```

### 3.5 `editing_type` values

| Enum member | Code | Description |
|---|---|---|
| `TCE_EDITING_TYPE_STYLE_TRANSFER` | `1` | Style transfer |
| `TCE_EDITING_TYPE_VIRTUAL_TRYON` | `2` | Virtual try-on |
| `TCE_EDITING_TYPE_SUBJECT_REPLACEMENT` | `3` | Subject replacement |
| `TCE_EDITING_TYPE_BACKGROUND_REPLACEMENT` | `4` | Background replacement |
| `TCE_EDITING_TYPE_UNSPECIFIED` | `0` | API sentinel: invalid on create; means "keep current" in `tce_client_update_effect` |

### 3.6 `moderation_level` values

| Enum member | Code | Description |
|---|---|---|
| `TCE_MODERATION_STRICT` | `0` | Strict moderation (default) |
| `TCE_MODERATION_OFF` | `1` | Moderation off |

**Note**: `TCE_MODERATION_OFF` may be adjusted to strict by the service; the moderation policy
actually in effect is decided by the service. The field is an `int`; an out-of-range value fails
creation (consistent with Web / Android / iOS).

### 3.7 Example

```cpp
tce_options opt = {};
opt.struct_size = sizeof(opt);

opt.rtc_info.app_id          = "1400000000";
opt.rtc_info.room_id         = "room_123";
opt.rtc_info.anchor_id       = "push_room_123";
opt.rtc_info.effect_user_id  = "ai_room_123_a1b2";

opt.image_url        = "https://example.com/ref.png";
opt.editing_type     = TCE_EDITING_TYPE_VIRTUAL_TRYON;
opt.moderation_level = TCE_MODERATION_STRICT;

// The only credential source: per-userId lookup (cached, non-blocking)
opt.user_sig_provider  = &provide_sig;
opt.user_sig_user_data = &sig_cache;

// create only assembles; set listeners/logging first, then start
tce_client* client = tce_client_create(&opt);
if (client == nullptr) {
    return;   // invalid parameters; no callback was fired
}

tce_client_set_state_listener(client, &on_state, nullptr);
tce_client_set_error_listener(client, &on_error, nullptr);
tce_client_start(client);
```

### 3.8 `region` values

| Enum member | Code | Description |
|---|---|---|
| `TCE_REGION_CN` | `0` | Mainland China (default) |
| `TCE_REGION_GLOBAL` | `1` | Global |

**Note**: the region only selects which backend the SDK talks to; it is not a request field.
Out-of-range values fall back to `TCE_REGION_CN`.

---

## 4. The `tce_client` handle

### 4.1 Listeners, logging, and start

Listeners and logging are set on the handle; call `tce_client_start()` after setting them:

| Function | Description |
|---|---|
| `tce_client_set_state_listener(client, fn, user_data)` | State listener; `TCE_TASK_STATE_ACTIVE` means live and billing has started. Pass `NULL` to clear |
| `tce_client_set_error_listener(client, fn, user_data)` | Reports errors from both the creation and running phases. Pass `NULL` to clear |
| `tce_client_set_log_listener(client, fn, user_data)` | Diagnostic logs. Pass `NULL` to clear |
| `tce_client_start(client)` | Starts stream creation and returns `0`; idempotent; returns `-1` for a `NULL` handle or an internal failure |

```c
typedef void (TCE_CALL *tce_state_listener)(void* user_data, int state);
typedef void (TCE_CALL *tce_error_listener)(void* user_data, int code,
                                            const char* message, const char* detail);
typedef void (TCE_CALL *tce_log_listener)(void* user_data, const char* message);
```

> Each log entry is a single line of text. Once the task has been created, every line is prefixed
> with `[taskId=<id>]`, so the create / query / keep-alive / command entries of one task can be
> correlated and matched against server-side logs. Lines emitted before the task exists (for
> example validation hints) carry no prefix.

### 4.2 Read-only information

| Function | Return type | Description |
|---|---|---|
| `tce_client_get_task_id(client)` | `const char*` | Task identifier, an opaque string used only for pass-through and troubleshooting; `""` before creation |
| `tce_client_get_effect_user_id(client)` | `const char*` | Identity of the effect picture inside the room; subscribe to it to receive the picture |
| `tce_client_get_remaining_seconds(client)` | `long long` | Seconds remaining. It is `0` before the task goes live, which does **not** mean there is no limit |
| `tce_client_get_state(client)` | `int` | Current task state, see section 5 |

> - The returned strings are **valid until `tce_client_destroy()`**; copy them if you need to keep
>   them longer.
> - For a `NULL` handle the first three return `""`, `""`, `0`, and `tce_client_get_state` returns
>   `TCE_TASK_STATE_IDLE`.

The current state and errors are also available through the state / error listeners; if you need
to display them, keep the latest value in the callback.

### 4.3 `tce_client_update_effect(client, imageUrl, editingType)`

Switches the reference image and the capability. Both are sent in the same request; either one
may be omitted.

```c
TCE_API int TCE_CALL tce_client_update_effect(tce_client* client,
                                              const char* image_url,
                                              int editing_type);
```

**Parameters**

| Parameter | Type | Required | Description |
|---|---|---|---|
| `image_url` | `const char*` | No | New reference image, same rules as 3.2; pass `NULL` or `""` to keep the current one |
| `editing_type` | `int` | No | New editing scenario, same values as 3.5; pass `0` (`TCE_EDITING_TYPE_UNSPECIFIED`) to keep the current one |

**Return value**

| Value | Code | Description |
|---|---|---|
| `TCE_UPDATE_ACCEPTED` | `0` | Request sent. Does not mean it has taken effect |
| `TCE_UPDATE_NOT_READY` | `1` | The task is not `TCE_TASK_STATE_ACTIVE`; queue and retry |
| `TCE_UPDATE_REJECTED` | `2` | Local validation failed (invalid image, out-of-range `editing_type`, or a `NULL` handle) |
| `TCE_UPDATE_RELEASED` | `3` | The task has ended or is in a terminal state |

The checks run in this order: terminal state (`RELEASED`) → local validation of the image and
`editing_type` (`REJECTED`) → task is live (`NOT_READY`) → send (`ACCEPTED`).

> **Important**
> `TCE_UPDATE_ACCEPTED` only means the request was accepted. The switch result is not reported
> through a separate callback; failures are reported through the error listener. Do not resend
> just because no receipt arrived — that triggers the switch twice. The switch has taken effect
> when **the picture changes**. This function is safe to call from inside a callback.

```cpp
int result = tce_client_update_effect(client, "https://example.com/ref2.png", 0);
if (result == TCE_UPDATE_NOT_READY) {
    // not live yet, or already ended — retry later
}
```

### 4.4 `tce_client_stop(client)`

Ends the effect task and stops billing. It is idempotent, non-blocking, and returns nothing.
Completion is observable through the state listener receiving `TCE_TASK_STATE_ENDED`. A `NULL`
handle is a no-op.

```c
tce_client_stop(client);
```

**Note**: `tce_client_stop()` returns immediately, meaning the stop request was sent. If it could
not be delivered, the service ends the task and stops billing once the keep-alive timeout elapses.
This function is safe to call from inside a callback.

> `tce_client_stop()` only stops the task and **does not free the handle**; free it with
> `tce_client_destroy()` (4.5).

### 4.5 `tce_client_destroy(client)`

```c
TCE_API void TCE_CALL tce_client_destroy(tce_client* client);
```

Destroys the handle and releases resources. Non-blocking. Note:

- Passing `NULL` is a no-op;
- **do not call it twice on the same handle**, and do not use the handle afterwards (including the
  strings returned by 4.2);
- after it returns **no further callback runs**, even ones already sitting in your `opt.post`
  queue (they become no-ops);
- it does not wait for in-flight requests: the underlying thread may outlive the call by up to one
  request timeout (about 20 s). Use `tce_client_destroy_and_wait()` (4.6) when you need the thread
  reclaimed before unloading the library.

> ⚠️ Prefer calling `tce_client_destroy()` outside a callback (the header only documents `stop`
> and `update_effect` as safe inside a callback).

### 4.6 `tce_client_destroy_and_wait(client, timeoutMs)`

```c
TCE_API int TCE_CALL tce_client_destroy_and_wait(tce_client* client, int timeout_ms);
```

Destroys the handle and **blocks** until the internal worker thread has exited. Same semantics as
4.5, plus the guarantee that nothing of this library runs afterwards.

| | `tce_client_destroy()` | `tce_client_destroy_and_wait()` |
|---|---|---|
| Blocking | No | Yes, up to `timeout_ms` |
| Library code still running on return | Possibly, up to one request timeout | No, when it returns 1 |
| Needed by | Ordinary exit on Windows | A host that `dlclose`s the library, e.g. an OBS plugin |

- Returns `1`: the worker thread is fully reclaimed and unloading the library is safe;
- Returns `0`: the wait timed out and requests are still in flight. Do **not** unload the library
  then — the thread would keep running in unmapped pages and crash;
- `timeout_ms` of 0 checks without waiting; `NULL` returns 1;
- **must be called outside a callback** (it blocks).

> Call `tce_client_stop()` before unloading so the thread is already idle; the wait is then usually
> a matter of milliseconds and only runs to the timeout when a request happens to be in flight.

---

## 5. Task states

### 5.1 Client-side state (`tce_client_get_state` / state listener)

| Enum member | Code | Description |
|---|---|---|
| `TCE_TASK_STATE_IDLE` | `0` | Not started |
| `TCE_TASK_STATE_CREATING` | `1` | Creating the task |
| `TCE_TASK_STATE_INITIALIZING` | `2` | Created, still initializing, not live yet |
| `TCE_TASK_STATE_ACTIVE` | `3` | Live and billing |
| `TCE_TASK_STATE_ENDING` | `4` | Ending |
| `TCE_TASK_STATE_ENDED` | `5` | Ended |
| `TCE_TASK_STATE_FAILED` | `6` | Failed; the reason is in the `code` / `message` passed to the error listener |

**Note**: `TCE_TASK_STATE_ACTIVE` means the task is live and billing has started (billing happens
in this state alone); it does **not** mean the effect picture has been rendered successfully. The
task may reach `TCE_TASK_STATE_ENDED` because the per-session limit was reached (currently
**5 minutes** by default) or the keep-alive timeout elapsed. To continue, create a new task.

> `tce_client_get_state` is a **C-wrapper convenience projection**: the cached value is updated
> when the state callback is delivered to you — with `tce_options.post`, when your posted task
> runs. The C++ interface has no snapshot; keep the last state in your `onStateChange` listener.

- Use `tce_task_is_billable(state)` to tell whether the state is billing;
- use `tce_task_state_name(state)` for the state name in logs (`""` for unknown values).

---

## 6. The `tce_client_set_error_listener` callback

Errors from both the creation and the running phase are reported through this callback. It is
**the only error channel**.

### 6.1 Signature

```c
typedef void (TCE_CALL *tce_error_listener)(void* user_data, int code,
                                            const char* message, const char* detail);
```

| Parameter | Type | Description |
|---|---|---|
| `code` | `int` | Error code (a `tce_error_code` value), see section 7 |
| `message` | `const char*` | Human-readable description, safe to write into logs |
| `detail` | `const char*` | Raw information (may contain server text) for troubleshooting only; do not show it to end users |

**Note**: a failed switch and an abnormal task end are both asynchronous events, and are likewise
reported through this callback. The strings are valid only for the duration of the call; copy them
if you need to keep them.

### 6.2 Checking retryability

```c
if (tce_error_is_retryable(code)) {
    // retry later
}
```

Returns `1` for `TCE_ERROR_SERVICE_UNAVAILABLE` and `TCE_ERROR_RESOURCE_UNAVAILABLE`, `0`
otherwise (including unknown codes).

### 6.3 Callback thread

By default callbacks run **inline on the SDK's internal worker thread**. If you need a specific
thread (UI thread, game loop), supply `opt.post`:

```c
typedef void (TCE_CALL *tce_task_fn)(void* task_user_data);
typedef void (TCE_CALL *tce_post_fn)(void* user_data, tce_task_fn task, void* task_user_data);
```

`post` must invoke `task(task_user_data)` **exactly once** on the thread you choose; ownership
passes with the pointer.

---

## 7. Error codes

| Code | Value | Description | Suggested action |
|---|---|---|---|
| `TCE_ERROR_INVALID_REQUEST` | `2` | Invalid parameters: missing required fields, bad format, unsupported `editing_type`, invalid image URL | Fix the parameters and retry; do not retry the identical request |
| `TCE_ERROR_SIGNATURE_INVALID` | `1` | Authentication failed: the userSig is invalid or expired, or the request timestamp deviates too far from the service | Check that `tce_user_sig_provider` returns a valid signature for the **effect** identity; check the system clock if needed |
| `TCE_ERROR_CONCURRENCY_LIMIT` | `3` | Too many concurrent tasks | End some tasks and retry |
| `TCE_ERROR_SESSION_NOT_FOUND` | `5` | The task does not exist; it may have ended or been reclaimed | Create a new task |
| `TCE_ERROR_RESOURCE_UNAVAILABLE` | `4` | The effect resource is temporarily unavailable, or the task ended before going live | Retry later / create a new task |
| `TCE_ERROR_SERVICE_UNAVAILABLE` | `0` | The service is temporarily unavailable. Every unrecognized error falls back to this code | Retry later |

**Note**: the table lists the error codes this version may produce. Unrecognized server errors are
mapped to `TCE_ERROR_SERVICE_UNAVAILABLE`. The enum also carries
`TCE_ERROR_CAMERA_PERMISSION_DENIED` (`6`) and `TCE_ERROR_MEDIA_ERROR` (`7`), which belong to media /
realtime paths and are **never produced by this SDK's task-management interface**; their values are kept identical
to the Web / Android / iOS contract.

---

## 8. Enums and types

| Type / function | Description |
|---|---|
| `tce_task_state` | Client-side task state (numeric values are the cross-platform contract) |
| `tce_editing_type` | Editing scenario enum (numeric contract) |
| `tce_moderation_level` | Content moderation level enum (numeric contract) |
| `tce_region` | Service region enum (numeric contract) |
| `tce_update_result` | Return values of `tce_client_update_effect` |
| `tce_error_code` | Error code enum |
| `tce_options` / `tce_rtc_info` | Creation parameter structs (zero-initialise before use) |
| `tce_client` | Opaque handle |
| `tce_state_listener` / `tce_error_listener` / `tce_log_listener` | Callback function types |
| `tce_user_sig_provider` | userSig provider function type |
| `tce_post_fn` / `tce_task_fn` | Callback dispatcher and deferred task types |
| `tce_task_is_billable(int state)` | Whether the state is billing |
| `tce_error_is_retryable(int code)` | Whether the error code is worth retrying |
| `tce_task_state_name(int state)` | State → name (`active`, …); `""` for unknown |
| `tce_editing_type_name(int editing_type)` | Editing scenario → name (`virtual_tryon`, …); `""` for unknown or `UNSPECIFIED` |
| `tce_moderation_level_name(int level)` | Moderation level → name (`strict` / `off`); `""` for unknown |
| `tce_region_name(int region)` | Service region → name (`cn` / `global`); `""` for unknown |
| `tce_update_result_name(int result)` | Update result → name (`ACCEPTED`, …); `""` for unknown |
| `tce_error_code_name(int code)` | Error code → name (`SERVICE_UNAVAILABLE`, …); `""` for unknown |
| `tce_version(void)` | Library version, e.g. `"1.4.1"` |

---

## 9. Built-in link integration (Mode A)

Header `tcloudeffect_realtime.hpp`, naming identical to task management (global namespace,
`TCloudEffect` prefix). It mirrors the Android / iOS realtime API word for word, and the state
enum values are a cross-platform contract.

> **Static library only**; build with `-DTCE_WITH_TRTC=ON -DTRTC_ROOT=<TRTC SDK directory>`.
> Without it the link compiles as a stub: task management keeps working and `start()` fails
> with `MEDIA_ERROR`.

### 9.1 Entry points

```cpp
static std::unique_ptr<TCloudEffectRealtimeClient> createRealtimeClient(
    TCloudEffectRealtimeOptions options);      // throws TCloudEffectError on bad input

static const char* getVersion();               // e.g. "1.4.1"
```

Creation is **synchronous**, only assembles, does not start, and triggers **no callbacks**.
Validation matches task management: `appId` / `roomId` / `anchorId` / `effectUserId` are
required, `anchorId ≠ effectUserId`, and `userSigProvider` must be present.

### 9.2 `TCloudEffectRealtimeOptions`

The constructor **requires** a `TCloudEffectRtcInfo` (it carries `userSigProvider`, shared by the
room and task management):

```cpp
TCloudEffectRealtimeOptions opt(rtc);          // the only required input
opt.setImageUrl("https://…/ref.png")           // empty = join and publish first, task on updateEffect
   .setEditingType(TCloudEffectEditingType::VIRTUAL_TRYON)
   .setModerationLevel(TCloudEffectModerationLevel::STRICT)
   .setRegion(TCloudEffectRegion::CN)          // optional; CN is the default
   .setVideoProfile({1280, 720, 24, 1600});
```

| Method | Default | Description |
|---|---|---|
| `setImageUrl(std::string)` | `""` | An empty string means no reference image is preset |
| `setEditingType(...)` | `VIRTUAL_TRYON` | Same enum as task management |
| `setModerationLevel(...)` | `STRICT` | Only `STRICT` / `OFF` |
| `setRegion(...)` | `CN` | Same as task management and Android / iOS; pass `GLOBAL` explicitly for overseas services |
| `setVideoProfile(...)` | `1280×720@24`, 1600 kbps | Publish parameters; `bitrate = 0` lets TRTC adapt |
| `setCallbackDispatcher(...)` | unset | Same type as task management's `CallbackDispatcher`; when unset, callbacks run on the library's worker thread |

Read-only accessors: `getRtcInfo()` / `getImageUrl()` / `getEditingType()` /
`getModerationLevel()` / `getRegion()` / `getVideoProfile()` / `getCallbackDispatcher()`.

### 9.3 `createExternalInput(profile, withAudio = false)`

```cpp
TCloudEffectExternalInput createExternalInput(const TCloudEffectVideoProfile& profile,
                                             bool withAudio = false);
```

| Point | Detail |
|---|---|
| When | Call **before** `start()`; `start()` uses this profile and audio switch |
| `withAudio` | Default `false`, as on Android: no microphone takeover unless asked. When `false`, `pushAudioFrame` is dropped |
| Ownership | The handle does **not** own the client; the client must outlive it |
| Empty handle | A default-constructed handle has `isActive() == false`, pushes are no-ops, safe as a member |

`TCloudEffectExternalInput` methods:

| Method | Description |
|---|---|
| `pushVideoFrame(const TCloudEffectVideoFrame&)` | Pushes one frame; the buffer is reusable on return (the SDK deep-copies) |
| `pushAudioFrame(const TCloudEffectAudioFrame&)` | Pushes one audio frame; only effective with `withAudio = true` |
| `deactivate()` | Stops pushing; later pushes are no-ops and the handle can be destroyed safely |
| `isActive()` | Whether the handle is bound to a client |

### 9.4 `TCloudEffectRealtimeClient`

**Listeners (must be registered before `start()`)**

| Method | Description |
|---|---|
| `setOnStateChangeListener(OnStateChangeListener)` | `void(TCloudEffectRealtimeState)` |
| `setOnErrorListener(OnErrorListener)` | `void(const std::string& message, const TCloudEffectError&)`, same signature as task management |
| `setLogger(Logger)` | `void(const std::string&)`, in-library log lines |
| `setResultStreamListener(TCloudEffectResultStreamListener)` | `{onVideoFrame, onAudioFrame}`; either field may be omitted, and with neither the link still runs but delivers nothing |

**Lifecycle**

| Method | Description |
|---|---|
| `start(const TCloudEffectVideoProfile& = {})` | Asynchronous: join (`anchorId`) → wait for the first frame → publish → create task → subscribe `effectUserId` → `LIVE`. An explicit `profile` overrides the publish parameters |
| `stop()` | Unsubscribe → end task (stop billing) → stop publishing → leave. Idempotent, non-blocking |
| `destroy()` | Releases without waiting; no callback afterwards |
| `destroyAndWait(int timeoutMs)` → `bool` | Releases and synchronously drains already-queued tasks (it pushes a fence task); **required before the host unloads the library**. ⚠️ `timeoutMs` is currently ignored and it **always returns `true`** — unlike task management's `TCloudEffectClient::destroyAndWait`, which really waits for the thread and returns `false` on timeout |

**Data input**

| Method | Description |
|---|---|
| `pushVideoFrame(const TCloudEffectVideoFrame&)` | The first frame moves the state from `IDLE` to `CAPTURING`; safe to call on the capture thread |
| `pushAudioFrame(const TCloudEffectAudioFrame&)` | Interleaved s16; dropped when audio is off |

**Control**

| Method | Description |
|---|---|
| `updateEffect(imageUrl, editingType = UNSPECIFIED)` → `TCloudEffectUpdateResult` | Switch image / capability. **Queued while not `LIVE`**. Special case: `imageUrl` empty at creation and the first call carries a URL → the task is created **at that moment** (billing starts then) |
| `clearEffect()` | Ends the effect task but keeps the room and publishing; the picture returns to raw and billing stops |

**Read-only**

| Method | Description |
|---|---|
| `getState()` | State snapshot (the built-in link **has** one, unlike task management) |
| `getEffectUserId()` | Effect-picture identity (the library already subscribes to it) |
| `getTaskId()` | Task identifier; `""` before the task exists |
| `getRemainingSeconds()` | Seconds remaining; `0` before going live |
| `getStats()` → `Stats` | `sentFrames` / `droppedFrames` / `resultFrames` / `rttMs` / `lossPermille` |

### 9.5 Frames and profile structures

```cpp
enum class TCloudEffectPixelFormat : int { I420 = 0, NV12 = 1, BGRA = 2 };

struct TCloudEffectVideoFrame {
    const uint8_t* data[4];    // I420: Y/U/V planes; NV12: Y + interleaved UV; BGRA: one plane
    uint32_t linesize[4];      // bytes per plane row; 0 means "equal to width"
    uint32_t width, height;
    TCloudEffectPixelFormat format = TCloudEffectPixelFormat::I420;
    int64_t timestampMs;       // monotonic ms; 0 on input means the library stamps it
};

struct TCloudEffectAudioFrame {  // interleaved s16 PCM
    const int16_t* samples;
    uint32_t framesPerChannel;   // = total samples / channels
    uint32_t sampleRate = 48000;
    uint32_t channels = 2;
    int64_t timestampMs;
};

struct TCloudEffectVideoProfile { uint32_t width = 1280, height = 720, frameRate = 24, bitrate = 1600; };
```

**Input and output share these structures**; the difference is lifetime:

- **Input**: the library copies, so the buffer is yours again as soon as `pushVideoFrame` returns.
- **Output**: **borrow semantics** — valid only during the callback; the pointers die on return, so
  copy anything you keep.

### 9.6 State machine `TCloudEffectRealtimeState`

| Enum member | Value | Description |
|---|---|---|
| `IDLE` | `0` | Not started |
| `CAPTURING` | `1` | First local frame received |
| `CONNECTING` | `2` | Joining / starting to publish |
| `CREATING` | `3` | Creating the effect task |
| `LIVE` | `4` | Task live and subscribed — **billing starts here** |
| `ENDING` | `5` | Ending |
| `ENDED` | `6` | Ended |
| `FAILED` | `7` | Failed; reason in the error listener |

- `LIVE` only means the task is live and the subscription exists; it does **not** guarantee the
  first frame has reached the host.
- Use `TCloudEffectRealtimeStateName(state)` for names (`"live"` etc., `""` when unknown).
- It is **not** task management's `TCE_TASK_STATE_*` (7 states); do not map one onto the other.

### 9.7 Logging and errors

```cpp
// Route in-library logs to the host logger (OBS uses blog); nullptr restores stderr
void TCloudEffectRealtimeSetLogSink(void (*sink)(int level, const char* message));
// level: 0 = info, 1 = warn, 2 = error
```

Error types and codes are shared with task management (`TCloudEffectError`, `TCE_ERROR_*`).
This link additionally produces `TCE_ERROR_MEDIA_ERROR` (publish/subscribe failures, and `start()`
failing in a stub build).

### 9.8 Differences from self-built link integration (cheat sheet)

| | Built-in link integration (Mode A) | Self-built link integration (Mode B) |
|---|---|---|
| Header | `tcloudeffect_realtime.hpp` | `tcloud_effect.hpp` / `.h` |
| Who joins and publishes | The SDK | You |
| State enum | `TCloudEffectRealtimeState` (8 states, incl. `CAPTURING` / `LIVE`) | `TCE_TASK_STATE_*` (7 states) |
| State snapshot | `getState()` exists | None in C++ (track it yourself) |
| End task but stay in the room | `clearEffect()` | — |
| TRTC at link time | Optional (falls back to a stub) | Not needed |
| Delivery form | Static library only | Static library + dll/dylib (C ABI) |

---

## 10. Changelog

| Date | Version | Notes |
|---|---|---|
| 2026-11-26 | 1.4.1 | Docs: added section 9 "Realtime link (Mode A)" — entry points, options, external-input handle, client methods, frame structures, the 8-state machine, logging and errors, and a control-plane comparison; section 1 gains a realtime entry table. No interface or behavior changes. |
| 2026-11-26 | 1.4.1 | Docs: added the "Integration Modes and the Two Links" section, clarifying the control-plane responsibilities and the `effectUserId` hand-off, with a control-plane sequence diagram. No interface or behavior changes. |
| 2026-11-25 | 1.4.0 | Aligned with Web / Android / iOS 1.4.0: static userSigs removed (`user_sig_provider` is required), control-plane requests authenticate as the effect identity, `anchor_id` and `effect_user_id` must differ, media error codes and the public enum-name converters are complete, and the effective region is logged on start. **Added the C++ primary interface (static library only)**; the `tce_*` C ABI remains as a thin wrapper; the troubleshooting endpoint override was removed; the demo now statically links the C++ interface. |
| 2026-11-20 | 1.0.0 | First release: public C ABI (`tcloud_effect.h`), task state machine, polling and keep-alive, state/error/log callbacks, error-code mapping, and diagnostic logging. Supported on Windows and macOS. |

> The interface contract matches the Android / Web / iOS SDKs shipped in the same batch, so protocol
> behaviour can be compared across platforms.
