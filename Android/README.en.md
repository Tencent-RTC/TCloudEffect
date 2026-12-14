# Real-Time Editing SDK for Android · Delivery package


> Read this page first.
> For the integration flow see `docs/Integration.md`; for parameters, states, and error codes
> see `docs/API.md`.
> Chinese version: [`README.md`](./README.md)

## What is inside

| Path | Description |
|---|---|
| `docs/en/Integration.md` | Integration guide (English) |
| `docs/en/API.md` | API reference (English) |
| `docs/集成文档.md` | Integration guide (Chinese) |
| `docs/API说明.md` | API reference (Chinese) |
| `demo/` | Buildable demo project and run instructions |
| `sdk/tcloud-effect-android-release.aar` | Ready-to-use aar |

## Install

**Local aar**

```groovy
dependencies {
    implementation files('libs/tcloud-effect-android-release.aar')
}
```

## Built-in link integration also needs TRTC (host dependency)

`TCloudEffectRealtime` includes capture, room entry, publishing, task creation, subscription and
rendering, but **the TRTC SDK is provided by the host** and is not bundled. Declare it in
`dependencies` (any API-compatible version works):

```groovy
implementation 'com.tencent.liteav:LiteAVSDK_TRTC:13.6.0.20747'
```

Add the Tencent mirror to the repositories in `settings.gradle`:

```groovy
maven { url 'https://mirrors.tencent.com/nexus/repository/maven-public' }
```

> Self-built link integration (`TCloudEffect.createEffectClient`) does not need TRTC.

## In one call

```java
// Built-in link integration (recommended): camera + microphone → AI-processed video + audio
TCloudEffectRealtimeClient rt = TCloudEffectRealtime.createRealtimeClient(options);
rt.setOnStateChangeListener(state -> {
    if (state == TCloudEffectRealtimeState.LIVE) { /* live = billing starts */ }
});
rt.setOnErrorListener((message, error) -> { /* handle error */ });
rt.createCameraInput(new TCloudEffectVideoProfile(1280, 720, 24, 1600)).start();
```

```java
// Self-built link integration: create the task only; RTC is yours
TCloudEffectClient client = TCloudEffect.createEffectClient(options);
client.setOnStateChangeListener(state -> {
    if (state == TCloudEffectTaskState.ACTIVE) { /* live = billing starts */ }
});
client.setOnErrorListener((message, error) -> { /* handle error */ });
client.start();
```

## Requirements

- Android 5.0 (API 21) or later
- `INTERNET` permission
