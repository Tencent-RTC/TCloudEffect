简体中文 | [English](./README.en.md)

# 实时视频编辑 SDK

## 包里有什么

| 目录 | 平台 | 产物 |
|---|---|---|
| [**Web**](Web/) | Web（浏览器） | ESM 单文件 + npm 包 |
| [**Android**](Android/) | Android | aar |
| [**iOS**](iOS/) | iOS | xcframework |
| [**MacOS**](MacOS/) | macOS（C/C++，universal） | 静态库 + 动态库（C ABI） |
| [**Windows**](Windows/) | Windows（C/C++，x64 + Win32） | 静态库 + DLL 导入库 / DLL |

Web、Android、iOS 目录都带有中英文 `README`；macOS 的入口是 `MacOS/README.txt`，Windows 的入口是 `Windows/README.md`。各目录均带集成文档与接口文档：Web、Android、iOS 位于 `docs/` 与 `docs/en/`，macOS、Windows 按语言位于 `docs/zh/` 与 `docs/en/`。桌面端的头文件与库直接在 `include/`、`lib/`（Windows 另有 `bin/`），其余端在 `sdk/`。

## 快速开始

| 平台 | 接入方式 |
|---|---|
| Web | 见 `Web/README.md`：`npm i` 安装，或直接引用 `Web/sdk/tcloud-effect-web.js` |
| Android | 见 `Android/README.md`：把 `Android/sdk/tcloud-effect-android-release.aar` 放入 `libs/` |
| iOS | 见 `iOS/README.md`：把 `iOS/sdk/TCloudEffect.xcframework` 拖入工程 |
| macOS | 见 `MacOS/README.txt`：C++ 接口链接 `MacOS/lib/libtcloud_effect.a`；C ABI 可链接 `MacOS/lib/libtcloud_effect.dylib` |
| Windows | 见 `Windows/README.md`：按架构链接 `Windows/lib/x64/tcloud_effect_static.lib` 或 `Windows/lib/win32/tcloud_effect_static.lib`；动态方式还需部署 `Windows/bin/<arch>/tcloud_effect.dll` |

> 桌面端 C++ 接口仅随静态库提供，macOS 的 `libtcloud_effect.dylib` 与 Windows 的 `tcloud_effect.dll` 只导出 C ABI。Windows Win32 静态库的内置链路为 stub，需要完整内置链路请使用 x64 包。

详细的接入步骤、接口参数与错误码：Web、Android、iOS 见 `docs/集成文档.md`（英文 `docs/en/Integration.md`）与 `docs/API说明.md`（英文 `docs/en/API.md`）；macOS、Windows 见 `docs/zh/集成文档.md` 与 `docs/zh/API说明.md`（英文 `docs/en/Integration.md` 与 `docs/en/API.md`）。

## 接入前准备

1. 在 TRTC 控制台获取应用的 `SDKAppID` 与 `SDK 密钥`（控制台「应用管理 → 应用信息 → 应用概览 → SDK 密钥」）。
2. 准备一张**公网可访问**的 `http(s)` 参考图
3. 已为实时音视频应用开通 **Linux 权限白名单**（可在腾讯云控制台提交工单或联系技术支持）—— 未开通时无法生成特效画面

各端 `docs/` 下的集成文档里有完整的「前提条件」与注意事项，接入前请先阅读。

## 计费与时长

- 特效任务**开播时开始计费**（状态监听收到 `ACTIVE`），调用停止接口结束计费
- 无需单独开通服务，单次任务时长上限为 **5 分钟**

## 获取支持

如接入过程中遇到问题，请通过腾讯云控制台提交工单或联系技术支持，并提供以下信息以便定位：

- SDKAppID、房间号、任务号（`taskId`）
- 出现问题的时间点
- 各端集成文档「常见问题」中对应现象的排查结果
