# 实时视频编辑 Android Demo

本目录是可独立构建的 demo 工程，用来验证交付包里的 `sdk/tcloud-effect-android-release.aar`：
先推流 → 后建流 → 再订阅。

## 环境

- Android Studio，或 JDK 11+ 与 Android SDK Platform 33
- 真机：需要网络与真实的 SDKAppID / 参考图；勾选「外部输入（测试图案）」时不需要摄像头；勾选「监听结果流」可验证 setResultStreamListener（此时不自动渲染，画面保持空白，日志里能看到帧回调和尺寸）
- 首次构建需要能访问 Google Maven 与腾讯镜像仓库（TRTC 依赖）

## 运行

在本目录执行：

```bash
./gradlew :app:assembleDebug
```

产物在 `app/build/outputs/apk/debug/app-debug.apk`。安装到真机后，在页面上填写
SDKAppID、SecretKey 与参考图 URL，点「开始」。

> demo 通过 `app/libs/` 下的 aar 引入 SDK，与正式接入方式一致。
> TRTC 版本在 `gradle.properties` 的 `TRTC_SDK` 中配置，仓库地址在 `settings.gradle`。

## 免手输配置（可选）

```bash
cp demo.properties.example demo.properties
# 编辑 demo.properties：demo.appId / demo.secretKey / demo.imageUrl / demo.imageUrl2
./gradlew :app:assembleDebug
```

⚠️ 仅用于测试包：SecretKey 会被编进 APK。正式接入应由业务服务器签发 userSig。

## 前提条件

测试前需要为实时音视频应用开通 Linux 权限白名单（可通过腾讯云控制台提交工单或联系技术支持）。
未开通时无法生成特效画面。

## 相关文档

- 接入流程：`../docs/zh/集成文档.md`
- 接口说明：`../docs/zh/API说明.md`
