# Real-Time Editing SDK for Android — Demo

A self-contained Android project that verifies the `sdk/tcloud-effect-android-release.aar`
from this delivery package: publish the camera stream → create the effect task → subscribe.

## Requirements

- Android Studio, or JDK 11+ and Android SDK Platform 33
- A physical device with a camera and network (an emulator only shows the UI)
- Network access to Google Maven and the Tencent mirror repository (for TRTC) during the first build

## Run

From this directory:

```bash
./gradlew :app:assembleDebug
```

The APK is at `app/build/outputs/apk/debug/app-debug.apk`. Install it on a device, then enter
SDKAppID, SecretKey, and the reference image URLs on the page and tap **Start**.

> The demo consumes the SDK from `app/libs/` — the same way you integrate the
> delivered package. The TRTC coordinate is configured by `TRTC_SDK` in `gradle.properties`;
> the repository is declared in `settings.gradle`.

## Prefilled configuration (optional)

```bash
cp demo.properties.example demo.properties
# edit demo.properties: demo.appId / demo.secretKey / demo.imageUrl / demo.imageUrl2
./gradlew :app:assembleDebug
```

⚠️ For test builds only: the SecretKey is compiled into the APK. In production, have your
server issue the userSig.

## Prerequisite

Your RTC application must be added to the Linux permission allowlist before testing (submit a
ticket in the Tencent Cloud console or contact technical support). Without it, no effect
picture is produced.

## Documentation

- Integration guide: `../docs/en/Integration.md`
- API reference: `../docs/en/API.md`
