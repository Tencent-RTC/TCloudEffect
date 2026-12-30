# 实时视频编辑 iOS Demo

本目录是可独立构建的 demo 工程，用来验证交付包里的 `sdk/TCloudEffect.xcframework`。
首页按文档口径选择接入方式，再选输入方式：

| 入口 | 对应 | 音视频链路由谁完成 |
|---|---|---|
| 方式 A：内置链路接入（推荐） | `TCloudEffectRealtime` | SDK 内置 RTC |
| 方式 B：自建链路接入 | `TCloudEffect` | 接入方自己的 TRTC |

方式 A 下两种输入方式都可用：SDK 采集（摄像头 + 麦克风）（`createCameraInput:`），或
外部输入（自定义采集）（`createExternalInput:`，Demo 自行采集相机帧并送帧）。

三条链路共用一张配置卡，默认模型 `editing_vu_v2`，可切到 `editing_vu_v1` 与 `editing_xx_2_2`。
VU V2 支持提示词、提示词增强、输出分辨率与 0~2 张参考图；VU V1 只支持单张参考图 + 预设场景；
`editing_xx_2_2`（XX 模型）支持提示词、预设场景与输出分辨率，仅支持 1 张参考图、不提供提示词增强，
输出分辨率按采集画面方向返回像素对（720p → `1280x720` / `720x1280`，1080p → `1920x1088` / `1088x1920`）。

## 环境

- Xcode 14+、iOS 12+
- CocoaPods
- 真机：需要网络与真实的 SDKAppID / 参考图；模拟器没有摄像头，只能验证 UI；打开「外部输入（测试图案）」时不需要摄像头；打开「监听结果流」可验证 `setResultStreamListener`（此时不自动渲染，画面保持空白，日志里能看到帧回调和尺寸）

## 运行

在本目录执行：

```bash
pod install
open Demo.xcworkspace
```

⚠️ 用 **`Demo.xcworkspace`**，不要用 `Demo.xcodeproj`。选择真机运行 `Demo` target，
在首页选接入方式，在配置卡里填 SDKAppID、SecretKey 与参考图 URL（默认模型已是
`editing_vu_v2`），按需填提示词或选预设场景，点「开始」。

SDK 通过 `../sdk/TCloudEffect.xcframework` 链接，工程里已经配好路径。

## 免手输配置（可选）

```bash
cp Demo/DemoConfig.local.h.example Demo/DemoConfig.local.h
# 编辑 DemoConfig.local.h：DEMO_APP_ID / DEMO_SECRET_KEY / DEMO_IMAGE_URL / DEMO_IMAGE_URL2 / DEMO_PROMPT
```

重新编译即可预填。⚠️ 仅用于测试包：SecretKey 会被编进二进制。正式接入应由业务服务器
签发 userSig。

## 前提条件

测试前需要为实时音视频应用开通 Linux 权限白名单（可通过腾讯云控制台提交工单或联系技术支持）。
未开通时无法生成特效画面。

方式 B 页面遵循「先推流 → 后建流 → 再订阅」：等 `onSendFirstLocalVideoFrame:` 收到才创建特效任务，
否则会出现「计费已开始、画面永远不来」。

## 相关文档

- 接入流程：`../docs/zh/集成文档.md`
- 接口说明：`../docs/zh/API说明.md`
