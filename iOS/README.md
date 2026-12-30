简体中文 | [English](./README.en.md)

# 实时视频编辑 iOS SDK · 交付包

　版本：**1.6.0**

> 先读这一页。
> 接入流程见 `docs/zh/集成文档.md`；接口参数、状态与错误码见 `docs/zh/API说明.md`。

## 包里有什么

| 路径 | 说明 |
|---|---|
| `docs/zh/集成文档.md` | 集成文档：接入顺序、接入流程、计费、注意事项 |
| `docs/zh/API说明.md` | 接口说明：参数、返回值、状态、错误码 |
| `docs/en/Integration.md` | 集成文档 · 英文版 |
| `docs/en/API.md` | 接口说明 · 英文版 |
| `demo/` | 可独立构建的 Demo 工程与运行说明 |
| `sdk/TCloudEffect.xcframework` | 二进制框架（设备 `arm64` + 模拟器 `arm64`/`x86_64`） |

## 引入

**手动接入**

把 `sdk/TCloudEffect.xcframework` 拖入工程，确认在 **Target → General → Frameworks,
Libraries, and Embedded Content** 中已链接。

## 内置链路接入需要再加 TRTC（宿主依赖）

`TCloudEffectRealtime` 内置了采集、进房、推流、建任务、订阅与渲染，但 **TRTC SDK 由宿主提供**，
不随本包分发 —— xcframework 里的 TRTC 符号保持未定义，由宿主的 Pod 解析：

```ruby
# Podfile
pod 'TXLiteAVSDK_TRTC', :podspec => 'https://liteav.sdk.qcloud.com/pod/liteavsdkspec/TXLiteAVSDK_TRTC.podspec'
```

> 不引入 TRTC 时链接会报 `Undefined symbols: _OBJC_CLASS_$_TRTCCloud`。
> 只用自建链路接入（`TCloudEffect createEffectClient:`）时不需要 TRTC。

## 一句话跑起来

```objc
TCloudEffectRealtimeOptions *options = [[TCloudEffectRealtimeOptions alloc] init];
options.rtcInfo = rtcInfo;
options.imageUrl = imageUrl;
options.editingType = TCloudEffectEditingTypeVirtualTryon;
options.videoContainer = resultView;     // AI 结果渲染到这里
options.cameraContainer = previewView;   // 本地预览（可选）

TCloudEffectRealtimeClient *rt = [TCloudEffectRealtime createRealtimeClient:options];
rt.onStateChangeListener = ^(TCloudEffectRealtimeState state) {
    if (state == TCloudEffectRealtimeStateLive) { /* 已开播 = 计费起点 */ }
};
rt.onErrorListener = ^(NSString *message, TCloudEffectError *error) { /* 错误处理 */ };
[[rt createCameraInput:[[TCloudEffectVideoProfile alloc] initWithWidth:1280 height:720
                                                            frameRate:24 bitrate:1600]] start];
```

```objc
// 自建链路接入：只建流，RTC 由接入方自己接
TCloudEffectClient *client = [TCloudEffect createEffectClient:options];
[client setOnStateChangeListener:^(TCloudEffectTaskState state) {
    if (state == TCloudEffectTaskStateActive) { /* 已开播 = 计费起点 */ }
}];
[client setOnErrorListener:^(NSString *message, TCloudEffectError *error) { /* 错误处理 */ }];
[client start];
```

## 要求

- iOS 12.0 及以上
- Objective-C；Swift 工程需桥接头文件
