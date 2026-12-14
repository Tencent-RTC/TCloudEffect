# 实时视频编辑 iOS Demo

本目录是可独立构建的 demo 工程，用来验证交付包里的 `sdk/TCloudEffect.xcframework`：
先推流 → 后建流 → 再订阅。

## 环境

- Xcode 14+、iOS 12+
- CocoaPods
- 真机：需要网络与真实的 SDKAppID / 参考图；打开「外部输入（测试图案）」时不需要摄像头；打开「监听结果流」可验证 setResultStreamListener（此时不自动渲染，画面保持空白，日志里能看到帧回调和尺寸）

## 运行

在本目录执行：

```bash
pod install
open Demo.xcworkspace
```

⚠️ 用 **`Demo.xcworkspace`**，不要用 `Demo.xcodeproj`。选择真机运行 `Demo` target，
然后在页面上填写 SDKAppID、SecretKey 与参考图 URL，点「开始」。

SDK 通过 `../sdk/TCloudEffect.xcframework` 链接，工程里已经配好路径。

## 免手输配置（可选）

```bash
cp Demo/DemoConfig.local.h.example Demo/DemoConfig.local.h
# 编辑 DemoConfig.local.h：DEMO_APP_ID / DEMO_SECRET_KEY / DEMO_IMAGE_URL / DEMO_IMAGE_URL2
```

重新编译即可预填。⚠️ 仅用于测试包：SecretKey 会被编进二进制。正式接入应由业务服务器
签发 userSig。

## 前提条件

测试前需要为实时音视频应用开通 Linux 权限白名单（可通过腾讯云控制台提交工单或联系技术支持）。
未开通时无法生成特效画面。

## 相关文档

- 接入流程：`../docs/zh/集成文档.md`
- 接口说明：`../docs/zh/API说明.md`
