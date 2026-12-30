[简体中文](./README.md) | English

# Real-Time Editing SDK for iOS · Delivery package

　Version: **1.6.0**

> Read this page first.
> For the integration flow see `docs/en/Integration.md`; for parameters, states, and error codes
> see `docs/en/API.md`.

## What is inside

| Path | Description |
|---|---|
| `docs/en/Integration.md` | Integration guide (English) |
| `docs/en/API.md` | API reference (English) |
| `docs/zh/集成文档.md` | Integration guide (Chinese) |
| `docs/zh/API说明.md` | API reference (Chinese) |
| `demo/` | Buildable demo project and run instructions |
| `sdk/TCloudEffect.xcframework` | Binary framework (device `arm64` + simulator `arm64`/`x86_64`) |

## Install

**Manual**

Drag `sdk/TCloudEffect.xcframework` into your project and confirm it is linked under
**Target → General → Frameworks, Libraries, and Embedded Content**.

> CocoaPods and Swift Package Manager distribution will follow.

## Built-in link integration also needs TRTC (host dependency)

`TCloudEffectRealtime` includes capture, room entry, publishing, task creation, subscription and
rendering, but **the TRTC SDK is provided by the host** and is not bundled — TRTC symbols stay
undefined in the xcframework and are resolved by your Pod:

```ruby
# Podfile
pod 'TXLiteAVSDK_TRTC', :podspec => 'https://liteav.sdk.qcloud.com/pod/liteavsdkspec/TXLiteAVSDK_TRTC.podspec'
```

> Without TRTC the link fails with `Undefined symbols: _OBJC_CLASS_$_TRTCCloud`.
> Self-built link integration (`[TCloudEffect createEffectClient:]`) does not need TRTC.

## In one call

```objc
TCloudEffectRealtimeOptions *options = [[TCloudEffectRealtimeOptions alloc] init];
options.rtcInfo = rtcInfo;
options.imageUrl = imageUrl;
options.editingType = TCloudEffectEditingTypeVirtualTryon;
options.videoContainer = resultView;     // the AI result is rendered here
options.cameraContainer = previewView;   // local preview (optional)

TCloudEffectRealtimeClient *rt = [TCloudEffectRealtime createRealtimeClient:options];
rt.onStateChangeListener = ^(TCloudEffectRealtimeState state) {
    if (state == TCloudEffectRealtimeStateLive) { /* live = billing starts */ }
};
rt.onErrorListener = ^(NSString *message, TCloudEffectError *error) { /* handle error */ };
[[rt createCameraInput:[[TCloudEffectVideoProfile alloc] initWithWidth:1280 height:720
                                                            frameRate:24 bitrate:1600]] start];
```

```objc
// Self-built link integration: create the task only; RTC is yours
TCloudEffectClient *client = [TCloudEffect createEffectClient:options];
[client setOnStateChangeListener:^(TCloudEffectTaskState state) {
    if (state == TCloudEffectTaskStateActive) { /* live = billing starts */ }
}];
[client setOnErrorListener:^(NSString *message, TCloudEffectError *error) { /* handle error */ }];
[client start];
```

## Requirements

- iOS 12.0 or later
- Objective-C; Swift projects use a bridging header
