# Real-Time Editing SDK for iOS — Demo

A self-contained iOS project that verifies the `sdk/TCloudEffect.xcframework` from this
delivery package. The home menu follows the integration modes in the docs, then picks an input:

| Entry | API | Who owns the audio/video link |
|---|---|---|
| Mode A: Built-in Link Integration (Recommended) | `TCloudEffectRealtime` | SDK built-in RTC |
| Mode B: Self-Built Link Integration | `TCloudEffect` | Your own TRTC |

Both inputs are available under Mode A: SDK capture (camera + mic) (`createCameraInput:`),
or external input / custom capture (`createExternalInput:`, where the demo captures frames
and pushes them).

All three pages share one config card. The default model is `editing_vu_v2`, switchable to
`editing_vu_v1` and `editing_xx_2_2`. VU V2 supports prompts, prompt enhancement, output resolution
and 0~2 reference images; VU V1 supports a single reference image plus a preset scenario only;
`editing_xx_2_2` (XX model) supports prompts, preset scenarios, and output resolution, accepts at
most 1 reference image, does not offer prompt enhancement, and maps output resolution to `WxH`
pixel pairs by capture orientation (720p → `1280x720` / `720x1280`, 1080p → `1920x1088` / `1088x1920`).

## Requirements

- Xcode 14+, iOS 12+
- CocoaPods
- A physical device with a camera and network (the simulator has no camera and only shows the UI); enabling "External input (test pattern)" does not require a camera; enabling "Listen to result stream" verifies `setResultStreamListener` (auto-rendering is disabled, the view stays blank, and frame callbacks and sizes appear in the log)

## Run

From this directory:

```bash
pod install
open Demo.xcworkspace
```

⚠️ Open **`Demo.xcworkspace`**, not `Demo.xcodeproj`. Run the `Demo` target on a device, pick
an integration mode on the home menu, then enter SDKAppID, SecretKey and the reference image
URLs in the config card (the model already defaults to `editing_vu_v2`); add a prompt or pick
a preset scenario as needed and tap **Start**.

The SDK is linked from `../sdk/TCloudEffect.xcframework`; the project is already configured.

## Prefilled configuration (optional)

```bash
cp Demo/DemoConfig.local.h.example Demo/DemoConfig.local.h
# edit DemoConfig.local.h: DEMO_APP_ID / DEMO_SECRET_KEY / DEMO_IMAGE_URL / DEMO_IMAGE_URL2 / DEMO_PROMPT
```

Rebuild to apply. ⚠️ For test builds only: the SecretKey is compiled into the binary. In
production, have your server issue the userSig.

## Prerequisite

Your RTC application must be added to the Linux permission allowlist before testing (submit a
ticket in the Tencent Cloud console or contact technical support). Without it, no effect
picture is produced.

The Mode B page follows "publish → create task → subscribe": it waits for
`onSendFirstLocalVideoFrame:` before creating the task, otherwise billing starts with no
picture ever arriving.

## Documentation

- Integration guide: `../docs/en/Integration.md`
- API reference: `../docs/en/API.md`
