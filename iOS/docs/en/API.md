# Real-Time Editing SDK for iOS · API reference

> **Last updated**: 2026-12-30　　**SDK version**: 1.6.0　　**Platform**: iOS 12.0 or later

This document describes the public interfaces, parameters, return values, states, and error
codes of the SDK. For the integration flow and best practices, see `Integration.md`.

---

## 1. Interface summary

| Interface / object | Description |
|---|---|
| `+[TCloudEffectRealtime createRealtimeClient:]` | **Built-in link integration**: input camera + microphone; the AI-processed video + audio is rendered into `videoContainer` (see section 10) |
| `+[TCloudEffect createEffectClient:]` | **Self-built link integration**: creates the task only; RTC is yours |
| `-[TCloudEffectClient start]` | Starts stream creation |
| `-[TCloudEffectClient updateEffectWithOptions:]` | Switches the editing requirement and reference images (object form, recommended) |
| `-[TCloudEffectClient updateEffect:editingType:]` | Switches the reference image and editing scenario (legacy positional form) |
| `-[TCloudEffectClient stop]` | Sends the stop request and stops billing |
| Read-only properties of `TCloudEffectClient` | Task identifier, state, and billing information |
| `client.onStateChangeListener` | Receives task state changes |
| `client.onErrorListener` | Receives errors from both creation and runtime |

---

## 2. Importing

```objc
#import <TCloudEffect/TCloudEffect.h>
```

This umbrella header exposes every public type: `TCloudEffect`, `TCloudEffectClient`,
`TCloudEffectOptions`, `TCloudEffectRtcInfo`, `TCloudEffectError`, and the enums.

---

## 3. `+[TCloudEffect createEffectClient:]`

### 3.1 Description

Creates an effect task and **returns an unstarted client synchronously** (returns `nil` for
invalid parameters, without calling any listener).

Order:

1. `[client setOnStateChangeListener:...]` / `[client setOnErrorListener:...]` / `[client setLogger:...]` (optional)
2. `[client start]`

See 4.1 for these methods.

**Billing starts when the task reaches `TCloudEffectTaskStateActive`**; failures are reported
through `setOnErrorListener:`. The returned client is used to query state, switch effects, and
end the task.

**Stream creation is asynchronous**: after `start`, the service still initializes the
effect pipeline. During that time the task state is `TCloudEffectTaskStateInitializing`, which is
normal — do not call the create API again while it is in progress.

### 3.2 Parameters

| Parameter | Type | Required | Description |
|---|---|---|---|
| `rtcInfo` | `TCloudEffectRtcInfo` | Yes | Room and identity information, see 3.3 |
| `prompt` | NSString | **Exactly one of** `prompt` / `editingType` | Natural-language description of the target effect; non-empty, at most 4096 characters, see 3.5.3 |
| `editingType` | `TCloudEffectEditingType` | **Exactly one of** `prompt` / `editingType` | Editing scenario, see 3.5. Leave it unset when using `prompt` |
| `imageUrls` | NSArray<NSString *> | No | Reference images: up to 2 for VU V2, up to 1 for VU V1 and the XX model (`editing_xx_2_2`); each must be a publicly reachable `http(s)` image URL of at most 2048 characters. http(s) only: `ssupload:` / base64 / blob / file are not accepted. Mutually exclusive with `imageUrl` |
| `imageUrl` | NSString | No | Legacy single reference image; do not set it together with `imageUrls` |
| `enhancePrompt` | NSNumber * | No | Prompt enhancement; `nil` = unset (the server default applies, on). **Applies to the `prompt` path only**; not offered by `editing_xx_2_2` (ignored and not sent) |
| `model` | `TCloudEffectModel` | No | Backend model, see 3.5.1; defaults to `TCloudEffectModelEditingVuV2` when unset; only explicit `TCloudEffectModelEditingVuV1` rejects `prompt` |
| `resolution` | `TCloudEffectResolution` | No | Output resolution, see 3.5.2. Not calling `setResolution:` means "do not send" (`getResolution` returns `NSNumber *`, `nil` = unset); the server decides (720p) |
| `moderationLevel` | `TCloudEffectModerationLevel` | No | Content moderation level, see 3.6; defaults to `TCloudEffectModerationLevelStrict` |
| `region` | `TCloudEffectRegion` | No | Service region. Defaults to `TCloudEffectRegionCN`; overseas services must explicitly set `TCloudEffectRegionGlobal` |
| `callbackQueue` | dispatch_queue_t | No | Queue for callbacks; defaults to the main queue |

These fields can also be set one by one with the matching fluent methods (`setRtcInfo:` /
`setPrompt:` / `setEditingType:` / `setImageUrls:` / `setImageUrl:` / `setEnhancePrompt:` /
`setModel:` / `setResolution:` / `setModerationLevel:` / `setRegion:`). Every fluent method
returns the options object, so calls can be chained.

> **Mutual exclusion**: set exactly one of `prompt` / `editingType`; `imageUrl` and
> `imageUrls` cannot be set together. The default model is `TCloudEffectModelEditingVuV2`, so `prompt` can be used directly; only explicit `TCloudEffectModelEditingVuV1` rejects `prompt`.

**Note**: the service endpoint is built into the SDK and needs no configuration; use `region`
to select the mainland China or global backend. Every request authenticates with the
application ID, the effect identity (reusing `effectUserId`), and its userSig passed in `rtcInfo`.

**`region` values**

| Enum | Value | Description |
|---|---|---|
| `TCloudEffectRegionCN` | `0` | Mainland China (default) |
| `TCloudEffectRegionGlobal` | `1` | Global |

### 3.3 `TCloudEffectRtcInfo`

| Property | Type | Required | Description |
|---|---|---|---|
| `appId` | NSString | Yes | The SDKAppID of your RTC application |
| `roomId` | NSString | Yes | Room ID. Must be a string |
| `anchorId` | NSString | Yes | Host identity — the identity you publish under. The service pulls this stream as its input |
| `effectUserId` | NSString | Yes | Identity of the effect picture inside the room. You choose it; subscribe to it to receive the picture |
| `userSigProvider` | `TCloudEffectUserSigProvider` | Yes | Fetches a userSig on demand, see 3.4 |

**Note**: `roomId`, `anchorId`, and `effectUserId` accept only letters, digits, underscore, and
hyphen, up to 32 characters. **Static userSig properties are no longer accepted**: a long-lived
bearer credential in client config means a leak impersonates the host. Supply short-lived
signatures through `userSigProvider` instead.

> **Important**
> `anchorId` and `effectUserId` must be different values: when they are equal, `createEffectClient`
> returns `nil` (creation fails; no task, no billing). They must not be swapped either: a swapped
> pair is not rejected at creation, but the task goes live and billing starts, and if no video
> uplink arrives within about 15 seconds, the backend automatically closes the session and no
> effect picture arrives.

### 3.4 `TCloudEffectUserSigProvider`

```objc
typedef NSString * _Nonnull (^TCloudEffectUserSigProvider)(NSString *userId);
```

Use it when the userSig is signed by your own server with a short lifetime. It is called once
**before every request** and receives the identity as `userId`:

- `effectUserId` — the authentication identity of every request envelope, and the effect identity used for `RtcInfo.Token` at task creation
- `anchorId` — used only by the built-in link to join the RTC room; task management uses it only as `RtcInfo.SubUserId`

> **Important**
> - It is called on the SDK's internal serial queue, **not the main thread**. Make it
>   thread-safe and non-blocking.
> - It must return a non-empty string; otherwise the request fails with `SIGNATURE_INVALID`.
> - Return a **short-lived** signature (5–10 minutes recommended), cached locally and refreshed
>   before expiry; do not start network requests inside the block.
> - **Do not wait for `SIGNATURE_INVALID` before rotating the userSig.** Once it expires,
>   keep-alive requests fail and the service automatically ends the task and stops billing;
>   the only option then is to create a new task.

```objc
rtc.userSigProvider = ^NSString *(NSString *userId) {
    return cachedSigFor(userId);
};
```

### 3.5 `editingType` values

| Enum member | Code | Description |
|---|---|---|
| `TCloudEffectEditingTypeStyleTransfer` | `1` | Style rendering |
| `TCloudEffectEditingTypeVirtualTryon` | `2` | Virtual try-on |
| `TCloudEffectEditingTypeSubjectReplacement` | `3` | Subject replacement |
| `TCloudEffectEditingTypeBackgroundReplacement` | `4` | Background replacement |

> **Leaving `editingType` unset**: at creation it means "use `prompt`"; in `updateEffect` it
> means "keep the current value" (use `updateEffectWithOptions:` without setting `editingType`).

#### 3.5.1 `model` values

Defaults to `TCloudEffectModelEditingVuV2` when unset; explicitly switch to `TCloudEffectModelEditingVuV1` or `TCloudEffectModelEditingXx22` as needed.

| Enum member | Code | Wire name | Description |
|---|---|---|---|
| `TCloudEffectModelEditingVuV1` | `1` | `editing_vu_v1` | Legacy VU V1 model; does not support `prompt`; supports 1 reference image only |
| `TCloudEffectModelEditingVuV2` | `2` | `editing_vu_v2` | VU V2 model (default); supports `prompt`, prompt enhancement, and 0~2 reference images |
| `TCloudEffectModelEditingXx22` | `3` | `editing_xx_2_2` | XX model; supports `prompt` and preset scenarios, at most 1 reference image, no prompt enhancement, pixel-pair output resolution |

> `model` is passed to `setModel:` as a `TCloudEffectModel`; when unset it defaults to `TCloudEffectModelEditingVuV2` and sends `Model=editing_vu_v2`;
> only explicit `TCloudEffectModelEditingVuV1` rejects `prompt` locally.
>
> ⚠️ Reference image limit: `TCloudEffectModelEditingVuV2` supports **0~2** images; `TCloudEffectModelEditingVuV1` and `TCloudEffectModelEditingXx22` support **at most 1** image (more than 1 is rejected locally).
>
> ⚠️ `TCloudEffectModelEditingXx22` (XX model) **does not offer prompt enhancement**: even if `enhancePrompt` is set (including in `updateEffectWithOptions:`), the SDK ignores it and omits the enhancement field. Clearing the reference image via `nil` or an empty array in `updateEffectWithOptions:` is supported.
>
> On VU V1, `updateEffectWithOptions:` supports at most 1 reference image, and `prompt` is rejected locally; clearing the reference image via the update call is not supported on VU V1.

#### 3.5.2 `resolution` values

| Enum member | Code | Description |
|---|---|---|
| `TCloudEffectResolution720x1280` | `3` | Portrait 720p (recommended) |
| `TCloudEffectResolution1280x720` | `4` | Landscape 720p (recommended) |
| `TCloudEffectResolution1080x1920` | `5` | Portrait 1080p (recommended) |
| `TCloudEffectResolution1920x1080` | `6` | Landscape 1080p (recommended) |
| `TCloudEffectResolutionP720` (deprecated) | `1` | 720p (legacy; prefer `720x1280` or `1280x720`) |
| `TCloudEffectResolutionP1080` (deprecated) | `2` | 1080p (legacy; prefer `1080x1920` or `1920x1080`) |

> `resolution` is passed to `setResolution:` as a `TCloudEffectResolution`; when unset,
> `getResolution` returns `nil`, meaning the field is not sent and the server decides
> (720p default).
>
> **Per-model wire mapping**:
> - **VU models (`editing_vu_v1` / `editing_vu_v2`)**: the four explicit orientation values fold to `720p` / `1080p`.
> - **XX model (`editing_xx_2_2`)**: outputs `WxH` pixel pairs — `720x1280` / `1280x720` are sent as-is, while `1080x1920` → `1088x1920` and `1920x1080` → `1920x1088` (aligned to multiples of 16).
> - **Legacy `TCloudEffectResolutionP720` / `TCloudEffectResolutionP1080` compatibility**: under the XX model, `TCloudEffectRealtime` converts them according to the capture orientation (720p → `1280x720` / `720x1280`, 1080p → `1920x1088` / `1088x1920`), while standalone `TCloudEffect` treats them as landscape (`1280x720` / `1920x1088`).

#### 3.5.3 `prompt` rules

- Non-empty string, at most 4096 characters;
- The default model is `TCloudEffectModelEditingVuV2` and supports `prompt` (`TCloudEffectModelEditingXx22` supports it too); only explicit `TCloudEffectModelEditingVuV1` is rejected locally (see 3.5.1);
- At creation, set exactly one of `prompt` / `editingType`; setting both or neither returns `nil`;
- `enhancePrompt` applies to the `prompt` path only; with `editingType` the server decides; `TCloudEffectModelEditingXx22` does not offer prompt enhancement and ignores it when set.

### 3.6 `moderationLevel` values

| Enum member | Code | Description |
|---|---|---|
| `TCloudEffectModerationLevelStrict` | `0` | Strict moderation (default) |
| `TCloudEffectModerationLevelOff` | `1` | Moderation off |

**Note**: `Off` may be adjusted to `Strict` by the service; the moderation policy actually in
effect is decided by the service.

### 3.7 Example

```objc
TCloudEffectRtcInfo *rtc = [[TCloudEffectRtcInfo alloc]
    initWithAppId:@"1400000000"
           roomId:@"room_123"
         anchorId:@"push_room_123"
     effectUserId:@"ai_room_123_a1b2"
  userSigProvider:^NSString *(NSString *userId) {
      return cachedSigFor(userId);
  }];

// Option 1: natural-language prompt (recommended)
TCloudEffectOptions *options = [[TCloudEffectOptions alloc] init];
options.rtcInfo = rtc;
[options setPrompt:@"Turn the background into a snowy mountain, keep the person and motion"];
[options setModel:TCloudEffectModelEditingVuV2];   // default is v2; may also be set explicitly
[options setImageUrls:@[@"https://example.com/ref-1.png"]]; // optional, 0~2 images
[options setEnhancePrompt:@YES];                   // optional
[options setResolution:TCloudEffectResolution1080x1920]; // optional
options.moderationLevel = TCloudEffectModerationLevelStrict;

// Option 2: preset scenario (legacy call still works)
TCloudEffectOptions *legacyOptions = [[TCloudEffectOptions alloc]
    initWithRtcInfo:rtc
           imageUrl:@"https://example.com/ref.png"
        editingType:TCloudEffectEditingTypeVirtualTryon
    moderationLevel:TCloudEffectModerationLevelStrict];

// create only assembles; set listeners/logging first, then start
TCloudEffectClient *client = [TCloudEffect createEffectClient:options];
[client setOnStateChangeListener:^(TCloudEffectTaskState state) {
    if (state == TCloudEffectTaskStateActive) { /* live = billing starts */ }
}];
[client setOnErrorListener:^(NSString *message, TCloudEffectError *error) {
    NSLog(@"[effect] %@ %ld", message, (long)error.code);
}];
[client start];
```

---

## 4. The `TCloudEffectClient` object

### 4.1 Listeners, logging, and start

Listeners and logging are set on the client; call `start` after setting them:

| Method | Description |
|---|---|---|
| `setOnStateChangeListener:` | State listener; `TCloudEffectTaskStateActive` means live and billing has started. Set before `start` |
| `setOnErrorListener:` | Reports errors from both the creation and running phases. Set before `start` |
| `setLogger:` | Diagnostic logs. Set before `start` |
| `start` | Starts stream creation; idempotent |

> Each log entry is a single line of text. Once the task has been created, every line is prefixed with `[taskId=<id>]`, so the create / query / keep-alive / command entries of one task can be correlated and matched against server-side logs. Lines emitted before the task exists (for example validation hints) carry no prefix.

### 4.2 Read-only properties

| Property | Type | Description |
|---|---|---|
| `taskId` / `getTaskId` | NSString | Task identifier, an opaque string used only for pass-through and troubleshooting |
| `effectUserId` / `getEffectUserId` | NSString | Identity of the effect picture inside the room |
| `remainingSeconds` / `getRemainingSeconds` | NSTimeInterval | Seconds remaining. It is `0` before the task goes live, which does **not** mean there is no limit |

> The current state and errors are obtained through the `onStateChangeListener` /
> `onErrorListener` callbacks. If you need to display them, keep the latest value in the callback.

### 4.3 `updateEffectWithOptions:` / `updateEffect:editingType:`

Updates the editing effect and reference images. The object form is recommended; the legacy
positional form is still supported.

**Object form (recommended)**

```objc
TCloudEffectUpdateOptions *update = [[TCloudEffectUpdateOptions alloc] init];
[update setPrompt:@"Add cyberpunk neon lighting while keeping the person and motion"];
[update setImageUrls:@[@"https://example.com/ref-2.png"]];
[update setEnhancePrompt:@YES];
TCloudEffectUpdateResult result = [client updateEffectWithOptions:update];
```

Fields of `TCloudEffectUpdateOptions`:

| Field | Type | Required | Description |
|---|---|---|---|
| `prompt` | NSString | **Exactly one of** `prompt` / `editingType` | New full editing requirement; non-empty, at most 4096 characters |
| `editingType` | `TCloudEffectEditingType` | **Exactly one of** `prompt` / `editingType` | New preset scenario, same values as 3.5; unset keeps the current one |
| `imageUrls` | NSArray<NSString *> | No | New reference images: up to 2 for VU V2, up to 1 for VU V1 and the XX model; each a publicly reachable `http(s)` URL of at most 2048 characters. **Unset (`nil`) = use no reference image for this update (the server clears it)**; an empty array also clears explicitly; an array replaces (clearing is not supported on VU V1) |
| `enhancePrompt` | NSNumber * | No | Applies to the `prompt` path only; not offered by `editing_xx_2_2` (ignored and not sent) |

Rules:

- Set at most one of `prompt` / `editingType`;
- If neither is set, the last applied editing requirement is reused (legacy compatibility);
- Leaving `imageUrls` unset **clears** the reference image — this differs from the old
  "unset = keep the current image" behavior;
- The update call does not carry `model`; the model is fixed when the task is created.

**Positional form (legacy compatibility)**

```objc
TCloudEffectUpdateResult result = [client updateEffect:newImageUrl
                                                       editingType:TCloudEffectEditingTypeStyleTransfer];
```

| Parameter | Type | Required | Description |
|---|---|---|---|
| `imageUrl` | NSString | No | New single reference image; `nil` omits the field (the server clears it) |
| `editingType` | `TCloudEffectEditingType` | No | New preset scenario. This form cannot express "keep the current"; use the object form without setting `editingType` for that |

**Return value**

| Value | Description |
|---|---|
| `TCloudEffectUpdateResultAccepted` | Request sent. Does not mean it has taken effect |
| `TCloudEffectUpdateResultNotReady` | The task is not `TCloudEffectTaskStateActive`; queue and retry |
| `TCloudEffectUpdateResultRejected` | Local validation failed (invalid editing requirement or reference image) |
| `TCloudEffectUpdateResultReleased` | The task has ended or is in a terminal state |

> **Important**
> `TCloudEffectUpdateResultAccepted` only means the request was accepted. The switch result is
> not reported through a separate callback; failures are reported through
> `setOnErrorListener:`. Do not resend just because no receipt arrived — that triggers the
> switch twice. The switch has taken effect when **the picture changes**.

```objc
TCloudEffectUpdateResult result = [client updateEffect:@"https://example.com/ref2.png"
                                                       editingType:TCloudEffectEditingTypeStyleTransfer];
if (result == TCloudEffectUpdateResultNotReady) {
    // not live yet, or already ended — retry later
}
```

### 4.4 `stop`

Ends the effect task and stops billing. It may be called repeatedly and has no return value.
Completion is observable through `onStateChangeListener` receiving
`TCloudEffectTaskStateEnded`.

```objc
[client stop];
```

**Note**: `stop` returns immediately, meaning the stop request was sent. If it could not be
delivered, the service ends the task and stops billing once the keep-alive timeout elapses.

---

## 5. Task states

### 5.1 Client-side state (`setOnStateChangeListener:`)

| Enum member | Code | Description |
|---|---|---|
| `TCloudEffectTaskStateIdle` | `0` | Not started |
| `TCloudEffectTaskStateCreating` | `1` | Creating the task |
| `TCloudEffectTaskStateInitializing` | `2` | Created, still initializing, not live yet |
| `TCloudEffectTaskStateActive` | `3` | Live and billing |
| `TCloudEffectTaskStateEnding` | `4` | Ending |
| `TCloudEffectTaskStateEnded` | `5` | Ended |
| `TCloudEffectTaskStateFailed` | `6` | Failed; the reason is in the `error` passed to `setOnErrorListener:` |

**Note**: `TCloudEffectTaskStateActive` means the task is live and billing has started (billing
happens in this state alone); it does **not** mean the effect picture has been rendered
successfully. The task may reach `TCloudEffectTaskStateEnded` because the per-session limit was
reached (currently **5 minutes** by default) or the keep-alive timeout elapsed. To continue,
create a new task. For the string form in logs, use `TCloudEffectTaskStateName(state)`.

---

## 6. The `TCloudEffectOnErrorListener` callback

Errors from both the creation and running phases are reported through `setOnErrorListener:`.
It is delivered on the main queue by default; set `TCloudEffectOptions.callbackQueue` to use another queue.

```objc
[client setOnErrorListener:^(NSString *message, TCloudEffectError *error) {
    NSLog(@"[effect] %@ %ld", message, (long)error.code);
}];
```

| Parameter | Type | Description |
|---|---|---|
| `message` | NSString | Human-readable description, safe to write into logs |
| `error` | `TCloudEffectError` | Error object; subclasses `NSError`, so Swift / `NSError` interop is preserved |

Members of `TCloudEffectError`:

| Member | Type | Description |
|---|---|---|
| `code` | `TCloudEffectErrorCode` | Neutral error code |
| `message` | NSString | One-line description for the integrator |
| `detail` | NSString \| nil | Raw information for troubleshooting; do not show it to end users |
| `isRetryable` | BOOL | Whether retrying is advised |

```objc
TCloudEffectErrorCode code = error.code;
BOOL retryable = error.isRetryable;
NSString *detail = error.detail;   // troubleshooting only
```

**Note**: a failed switch and an abnormal task end are both asynchronous events, and are
likewise reported through this callback.

---

**How `TCloudEffectError` and `TCloudEffectErrorCode` relate**: `TCloudEffectError` is the
**error object**, passed as the second argument to the error callback.
`TCloudEffectErrorCode` is the **error-code enum**, obtained from `error.code` and used to
determine the specific cause.

## 7. Error codes

| Code | Value | Description | Suggested action |
|---|---|---|---|
| `INVALID_REQUEST` | `2` | Invalid parameters: missing required fields, bad format, unsupported `editingType`, invalid image URL | Fix the parameters and retry; do not retry the identical request |
| `SIGNATURE_INVALID` | `1` | Authentication failed: the userSig is invalid or expired, or the request timestamp deviates too far from the service | Check that `userSigProvider` returns a valid signature for the **host** identity and is not empty; check the device clock if needed |
| `CONCURRENCY_LIMIT` | `3` | Too many concurrent tasks | End some tasks and retry |
| `SESSION_NOT_FOUND` | `5` | The task does not exist; it may have ended or been reclaimed | Create a new task |
| `RESOURCE_UNAVAILABLE` | `4` | The effect resource is temporarily unavailable, or the task ended before going live | Retry later / create a new task |
| `SERVICE_UNAVAILABLE` | `0` | The service is temporarily unavailable. Every unrecognized error falls back to this code | Retry later |

**Note**: the table lists the error codes this version may produce. Unrecognized errors are
reported as `SERVICE_UNAVAILABLE`.

---

## 8. Enums and helper functions

| Name | Description |
|---|---|
| `TCloudEffectUpdateResult` | Return values of `updateEffect` |
| `TCloudEffectErrorCode` | Error code enum |
| `TCloudEffectError` | Error object (subclasses `NSError`): `code` / `message` / `detail` / `isRetryable` |
| `TCloudEffectTaskState` | Client-side task state enum (numeric); `TCloudEffectTaskStateName()` gives the state name |
| `TCloudEffectEditingType` | Editing scenario enum (numeric); `TCloudEffectEditingTypeName()` gives the scenario name |
| `TCloudEffectModel` | Backend model enum (numeric); `TCloudEffectModelName()` gives the model name |
| `TCloudEffectResolution` | Output resolution enum (numeric); `TCloudEffectResolutionName()` gives the resolution name |
| `TCloudEffectModerationLevel` | Content moderation level enum (numeric); `TCloudEffectModerationLevelName()` gives the level name |
| `TCloudEffectRegion` | Service region enum (numeric); `TCloudEffectRegionName()` gives the region name |
| `TCloudEffectErrorCodeName()` | Error code → error code name |

---

## 10. Realtime — `+[TCloudEffectRealtime createRealtimeClient:]`

### 10.1 Description

Built-in link integration is the high-level entry point: you provide a camera + microphone, and the SDK internally
joins the room, publishes, creates the effect task, subscribes to the effect picture, and renders
the AI-processed **video + audio** into the containers you provide. You do not need to touch TRTC.

Built-in link integration internally reuses **task management** (`+[TCloudEffect createEffectClient:]`, sections
3–7); the two share the same room identities and reference-image concepts.

### 10.2 `TCloudEffectRealtimeOptions`

Same fields as task management's `TCloudEffectOptions`, plus two render containers:

| Property / method | Description |
|---|---|
| `rtcInfo` | Room and identity info (`TCloudEffectRtcInfo`); required |
| `prompt` | Prompt; **exactly one of** `prompt` / `editingType`, see 3.5.3 |
| `editingType` | Preset scenario; **exactly one of** `prompt` / `editingType`, see 3.5 |
| `imageUrls` | Reference image array (0~2 for VU V2, at most 1 for VU V1 and the XX model, http(s) only); mutually exclusive with `imageUrl` |
| `imageUrl` | Legacy single reference image; optional |
| `enhancePrompt` | `NSNumber *`; prompt enhancement, `nil` = unset; applies to the prompt path only; not offered by `editing_xx_2_2` (ignored) |
| `model` | `NSNumber *` (wrapping `TCloudEffectModel`); defaults to `TCloudEffectModelEditingVuV2`, switchable to `TCloudEffectModelEditingVuV1` / `TCloudEffectModelEditingXx22`; only explicit `V1` rejects `prompt`, see 3.5.1 |
| `resolution` | `NSNumber *` (wrapping `TCloudEffectResolution`); supports the 4 explicit orientation values and legacy values, see 3.5.2 |
| `moderationLevel` | Moderation level, see 3.6; defaults to `Strict` |
| `region` | Service region, see 3.2; defaults to `CN`; overseas services must explicitly set `TCloudEffectRegionGlobal` |
| `useSubCloud` | `BOOL`; whether to use a TRTC sub-cloud instance. Defaults to `YES` so the host's own TRTC main instance is untouched; set `NO` only when the host does not use the TRTC main instance |
| `videoContainer` | **Container for the AI result** (`UIView`; same meaning as `videoContainer` on Web and `ViewGroup` on Android) |
| `cameraContainer` | Local camera preview container; optional |
| `callbackQueue` | Callback queue; defaults to the main queue |

These fields can also be set one by one with the matching fluent methods: `setRtcInfo:` /
`setPrompt:` / `setEditingType:` / `setImageUrls:` / `setImageUrl:` / `setEnhancePrompt:` /
`setModel:` / `setResolution:` / `setModerationLevel:` / `setRegion:`. Every fluent method
returns the options object, so calls can be chained.

> `prompt` and `editingType` are mutually exclusive; `imageUrl` and `imageUrls` cannot be set
> together; the default model is v2 (only the explicit legacy model rejects `prompt`).

### 10.3 `TCloudEffectRealtimeClient`

> **Synchronous, state-driven**: `createCameraInput:` / `start` both return the client synchronously.
> Success is observed through `onStateChangeListener` (`Capturing` / `Live`); failures go only
> through `onErrorListener`.
> `[[client createCameraInput:profile] start]` can be chained because `start` waits for capture.
> Misuse (bad `profile`, `start` without capture, repeated `start`) is reported as
> `INVALID_REQUEST` and never throws.

| Method | Description |
|---|---|
| `createCameraInput:` | Captures camera + microphone and previews into `cameraContainer`; success → `Capturing`, failure → `onError` |
| `createExternalInput:withAudio:` | Uses host-pushed frames instead of the camera / microphone; returns a handle and enters `Capturing` on the first frame |
| `setResultStreamListener:` | Per-frame result-stream callback; **setting it stops the SDK from rendering the result into `videoContainer`** |
| `start` | Join → publish → create task → subscribe; returns the client; `Live` arrives through the state listener |
| `stop` | Ends the pipeline and stops billing (idempotent) |
| `updateEffectWithOptions:` | Object form to switch the editing requirement / reference images; `NotReady` before the task exists |
| `updateEffect:editingType:` | Legacy positional form to switch the reference image / editing type; `NotReady` before the task exists |
| `onStateChangeListener` | Realtime state listener (`TCloudEffectRealtimeOnStateChangeListener`), see 10.4 |
| `onErrorListener` | Sole error channel, see section 6 |
| `logger` | Diagnostic logging |
| `state` / `getState` | Current realtime state snapshot |
| `effectUserId` / `getEffectUserId` | Identity of the effect picture in the room |
| `taskId` / `getTaskId`, `remainingSeconds` / `getRemainingSeconds` | Task id / seconds remaining (empty / 0 before creation) |

`TCloudEffectVideoProfile` carries `width` / `height` / `frameRate` / `bitrate` (kbps).
⚠️ TRTC only accepts fixed resolution tiers; the SDK maps `width` / `height` to the closest tier.

> ⚠️ `width` / `height` determine the **encoded orientation**: use `720×1280` (width < height) for portrait live, `1280×720` for landscape. The local preview is rotated by TRTC to the device orientation and may still look portrait, while the upstream/AI receives the encoded orientation; check this first when the local preview is portrait but the effect picture is landscape.


#### External input (custom capture)

`createExternalInput:withAudio:` uses host-generated frames instead of the camera / microphone:

```objc
id<TCloudEffectExternalInput> input =
    [rt createExternalInput:[[TCloudEffectVideoProfile alloc] initWithWidth:640
                                                                    height:360
                                                                 frameRate:24
                                                                   bitrate:800]
                  withAudio:NO];
[input pushVideoFrame:pixelBuffer timestampMs:0];   // NV12 or 32BGRA CVPixelBuffer
[rt start];
```

| Type / method | Description |
|---|---|
| `createExternalInput:` | Video only; no camera or microphone permission required |
| `createExternalInput:withAudio:` | `withAudio:YES` enables custom audio and checks microphone permission |
| `pushVideoFrame:timestampMs:` | Accepts NV12 (420 bi-planar) or 32BGRA `CVPixelBuffer`; other formats are dropped and logged |
| `pushAudioFrame:sampleRate:channels:timestampMs:` | 16-bit little-endian PCM, 1 or 2 channels |
| `stop` | The handle stops forwarding frames after the session ends |

- **The first frame drives readiness**: `Capturing` starts only after the first accepted video frame;
  no frame within 10 seconds → `MEDIA_ERROR`.
- **No automatic preview**: TRTC does not render custom frames into `cameraContainer`; render your own
  source if you need a local preview.

#### Result stream

```objc
id<TCloudEffectResultStreamListener> listener = ...;
[rt setResultStreamListener:listener];

- (void)onVideoFrame:(CVPixelBufferRef)pixelBuffer timestampMs:(uint64_t)timestampMs;
- (void)onAudioFrame:(NSData *)pcm sampleRate:(int)sr channels:(int)ch timestampMs:(uint64_t)ts;
```

- **Setting it stops auto-rendering**: TRTC's custom rendering replaces the built-in renderer, so the
  result is no longer attached to `videoContainer`; render the frames yourself if you need a preview.
  Set it to `nil` to restore auto-rendering.
- **Frames are borrowed**: they are invalid after the callback returns; copy before using
  asynchronously.
- Callbacks run on the TRTC internal queue, not the main thread; do not block.
- Video frames are NV12 `CVPixelBuffer`; audio is PCM, and the actual `sampleRate` / `channels` are
  passed in the callback.
- Only the `effectUserId` stream is delivered.

### 10.4 Realtime state — `TCloudEffectRealtimeState`

| State | Value | Description |
|---|---|---|
| `Idle` | `0` | Not started |
| `Capturing` | `1` | Local picture captured (preview) |
| `Connecting` | `2` | Joining the room and publishing |
| `Creating` | `3` | Creating the effect task |
| `Live` | `4` | Task is live (**billing starts**); the result stream is subscribed in the background — success does not change state, timeout is reported as `MEDIA_ERROR` via the error listener |
| `Ending` | `5` | Stopping |
| `Ended` | `6` | Ended |
| `Failed` | `7` | Failed |

### 10.5 Permissions and containers

- **The host requests permissions**: camera mode needs camera + microphone authorization; the SDK
  reports `onError(CAMERA_PERMISSION_DENIED)` when missing. External input does not require camera
  permission; with `withAudio:NO` it does not require microphone permission either.
- In camera mode both the local preview and the result are rendered by the SDK into the `UIView`
  you provide. **External input is not previewed automatically**; render your own source if needed.
- **The result audio is not played locally by default**: after subscribing, the SDK sets the remote
  volume to 0 so the host does not hear their own delayed voice (echo). Capture and publishing are
  unaffected; the SDK does not expose a switch.
- Built-in link integration requires the host to declare `TXLiteAVSDK_TRTC` in its Podfile (the SDK does not bundle it).

### 10.6 Example

```objc
TCloudEffectRealtimeOptions *options = [[TCloudEffectRealtimeOptions alloc] init];
options.rtcInfo = rtcInfo;
[options setPrompt:@"Turn the background into a snowy mountain, keep the person and motion"];
[options setModel:TCloudEffectModelEditingVuV2];   // default is v2; may also be set explicitly
[options setImageUrls:@[@"https://example.com/ref-1.png"]]; // optional, 0~2 images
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
```

---

## 11. Changelog

| Date | Version | Notes |
|---|---|---|
| 2026-12-30 | 1.6.0 | Added the XX model `TCloudEffectModelEditingXx22` (`editing_xx_2_2`, enum value `3`): supports natural-language prompts and preset scenarios, accepts at most 1 reference image, and does not offer prompt enhancement (`enhancePrompt` is ignored and omitted); added 4 explicit orientation values to `TCloudEffectResolution` (`720x1280` / `1280x720` / `1080x1920` / `1920x1080`), deprecating legacy `P720` / `P1080` while preserving compatibility (under the XX model, resolutions map to `1280x720` / `720x1280` / `1920x1088` / `1088x1920` by orientation); increased prompt length limit to `4096` characters. |
| 2026-12-14 | 1.5.0 | Added `prompt` / `imageUrls` / `enhancePrompt` / `model` / `resolution`; `prompt` and `editingType` are mutually exclusive; removed `TCloudEffectEditingTypeUnspecified`; reference images now accept http(s) URLs only (removed `ssupload:`); `updateEffect` gained the object form `TCloudEffectUpdateOptions` / `updateEffectWithOptions:`, and leaving `imageUrls` unset clears the reference image. |
| 2026-11-26 | 1.4.1 | Docs: added the "Integration Modes and the Two Links" section, clarifying the responsibilities and hand-off between the control plane and the realtime link, with sequence diagrams for Mode A / Mode B. No interface or behavior changes. |
| 2026-11-20 | 1.4.0 | Added the realtime entry `TCloudEffectRealtime`: TRTC built in, input camera + microphone to render the AI-processed video + audio into `videoContainer`; the result audio is not played locally by default (volume set to 0 to avoid echo); added `TCloudEffectVideoProfile`, `TCloudEffectRealtimeState` and error codes `CAMERA_PERMISSION_DENIED` / `MEDIA_ERROR`; **breaking change**: removed the static `anchorUserSig` / `effectUserSig` fields and setters — a short-lived signature must now be supplied through `userSigProvider`; control-plane envelope auth now uses `effectUserId` (host signatures no longer leave the client); added Android / iOS external input `createExternalInput` (custom capture).; added result-stream listener `setResultStreamListener` (video/audio; disables auto-rendering) |
| 2026-11-17 | 1.3.0 | Diagnostics: task logs carry a `[taskId=…]` prefix; failure logs include the error code and RequestId; `setLogger` now receives task-layer logs as well. |
| 2026-11-10 | 1.2.0-beta | Beta release: create, switch and end effect tasks, with unified state, error-code and update-result enums. |
| 2026-10-22 | 1.0.0 | First release |
