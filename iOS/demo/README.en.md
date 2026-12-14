# Real-Time Editing SDK for iOS — Demo

A self-contained iOS project that verifies the `sdk/TCloudEffect.xcframework` from this
delivery package: publish the camera stream → create the effect task → subscribe.

## Requirements

- Xcode 14+, iOS 12+
- CocoaPods
- A physical device with a camera and network (the simulator has no camera and only shows the UI)

## Run

From this directory:

```bash
pod install
open Demo.xcworkspace
```

⚠️ Open **`Demo.xcworkspace`**, not `Demo.xcodeproj`. Run the `Demo` target on a device, then
enter SDKAppID, SecretKey, and the reference image URLs on the page and tap **Start**.

The SDK is linked from `../sdk/TCloudEffect.xcframework`; the project is already configured.

## Prefilled configuration (optional)

```bash
cp Demo/DemoConfig.local.h.example Demo/DemoConfig.local.h
# edit DemoConfig.local.h: DEMO_APP_ID / DEMO_SECRET_KEY / DEMO_IMAGE_URL / DEMO_IMAGE_URL2
```

Rebuild to apply. ⚠️ For test builds only: the SecretKey is compiled into the binary. In
production, have your server issue the userSig.

## Prerequisite

Your RTC application must be added to the Linux permission allowlist before testing (submit a
ticket in the Tencent Cloud console or contact technical support). Without it, no effect
picture is produced.

## Documentation

- Integration guide: `../docs/en/Integration.md`
- API reference: `../docs/en/API.md`
