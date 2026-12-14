# 实时视频编辑 Android SDK · 交付包

> 先读这一页。
> 接入流程见 `docs/集成文档.md`；接口参数、状态与错误码见 `docs/API说明.md`。
> 英文版：[`README.en.md`](./README.en.md)

## 包里有什么

| 路径 | 说明 |
|---|---|
| `docs/集成文档.md` | 集成文档：接入顺序、接入流程、计费、注意事项 |
| `docs/API说明.md` | 接口说明：参数、返回值、状态、错误码 |
| `docs/en/Integration.md` | 集成文档 · 英文版 |
| `docs/en/API.md` | 接口说明 · 英文版 |
| `demo/` | 可独立构建的 Demo 工程与运行说明 |
| `sdk/tcloud-effect-android-release.aar` | 可直接引入的 aar |

## 引入

**本地 aar**

```groovy
dependencies {
    implementation files('libs/tcloud-effect-android-release.aar')
}
```

## 内置链路接入需要再加 TRTC（宿主依赖）

`TCloudEffectRealtime` 内置了采集、进房、推流、建任务、订阅与渲染，但 **TRTC SDK 由宿主提供**，
不随本包分发。请在 `dependencies` 里声明（版本只要 API 兼容即可）：

```groovy
implementation 'com.tencent.liteav:LiteAVSDK_TRTC:13.6.0.20747'
```

并在 `settings.gradle` 的仓库里加上腾讯镜像：

```groovy
maven { url 'https://mirrors.tencent.com/nexus/repository/maven-public' }
```

> 只用自建链路接入（`TCloudEffect.createEffectClient`）时不需要 TRTC。

## 一句话跑起来

```java
// 内置链路接入（推荐）：摄像头 + 麦克风 → AI 处理后的视频 + 音频
TCloudEffectRealtimeClient rt = TCloudEffectRealtime.createRealtimeClient(options);
rt.setOnStateChangeListener(state -> {
    if (state == TCloudEffectRealtimeState.LIVE) { /* 已开播 = 计费起点 */ }
});
rt.setOnErrorListener((message, error) -> { /* 错误处理 */ });
rt.createCameraInput(new TCloudEffectVideoProfile(1280, 720, 24, 1600)).start();
```

```java
// 自建链路接入：只建流，RTC 由接入方自己接
TCloudEffectClient client = TCloudEffect.createEffectClient(options);
client.setOnStateChangeListener(state -> {
    if (state == TCloudEffectTaskState.ACTIVE) { /* 已开播 = 计费起点 */ }
});
client.setOnErrorListener((message, error) -> { /* 错误处理 */ });
client.start();
```

## 要求

- Android 5.0（API 21）及以上
- `INTERNET` 权限
