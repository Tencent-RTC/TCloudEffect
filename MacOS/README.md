简体中文 | [English](./README.en.md)

# 实时视频编辑 SDK · macOS

实时视频编辑（Real-Time Editing）将实时音视频画面在云端进行 AI 处理，生成一路**特效画面**并以独立身份推入
实时音视频房间，由业务侧自行订阅渲染。当前支持风格迁移、虚拟试穿、主体替换、背景替换四种能力。

本仓库为 macOS 平台的 SDK 示例与文档，包含一个可运行的 AppKit Demo（TRTC 推流 + 观众视角订阅 AI 流）。

## 目录结构

```
MacOS/
├── demo/              AppKit 示例工程（CMake）
│   ├── src/           UI、会话编排、TRTC、SDK 封装
│   ├── common/        与 Windows demo 共用的签名与场景目录
│   ├── sdk/           实时视频编辑 SDK 副本 + TRTC（脚本下载，不入库）
│   └── scripts/       构建与依赖下载脚本
├── docs/
│   ├── zh/            集成文档、接口说明
│   └── en/            Integration、API
└── sdk/               SDK 下载入口
```

## 快速开始

环境要求：macOS 11.0+、Xcode 14+（含 Command Line Tools）、CMake 3.15+。

### 1. 构建

```bash
cd demo
./scripts/build.sh          # 首次会自动下载 TRTC SDK，然后构建
```

也可以直接构建并启动（首次运行仍需先填配置，见下一步）：

```bash
./scripts/build.sh --run
```

构建产物为 `demo/build/TCloudEffectDemo.app`（arm64 + x86_64 通用二进制）。

### 2. 配置 SDKAppID 与 SecretKey

在 [腾讯云实时音视频控制台](https://console.cloud.tencent.com/trtc) 创建应用，在
**应用管理** 页获取 `SDKAppID` 与 `SecretKey`，然后写入 `demo.ini`：

```bash
cd demo
cp resources/demo.ini build/demo.ini   # 与 .app 同目录，优先级最高
open -e build/demo.ini
```

```ini
[trtc]
sdkAppId=1400000000          ; 控制台的应用 SDKAppID（纯数字）
secretKey=                   ; 控制台的应用密钥，仅用于 demo 本地签 userSig
roomId=demo_room_mac         ; 房间号，字母/数字/下划线/连字符，1~32 位
userId=anchor_mac            ; 主播身份，必须与 effectUserId 不同
```

配置读取顺序：`.app` 同目录的 `demo.ini` → 当前工作目录的 `demo.ini` →
包内 `Contents/Resources/demo.ini`。也可以直接用菜单 **Demo → 打开配置文件**
编辑当前生效的文件；运行后底部日志会打印实际使用的路径。

> 修改 `demo/resources/demo.ini` 只是改包内默认值，需要重新构建才生效；
> 日常调试建议改与 `.app` 同目录的 `build/demo.ini`。
> 另外需在控制台为应用**开通 Linux 权限白名单**，否则云端不会产出特效画面。

### 3. 运行

```bash
open demo/build/TCloudEffectDemo.app
```

点「开始（进房 + 推流）」——本地生成 userSig、进房、打开本地预览并推流；在右侧选择分类
和场景后点「应用场景」，状态变为「特效已生效（计费中）」时右侧自动切到 AI 流。
「清除特效」结束任务并停止计费，「停止并退房」退出两个 TRTC 实例。

> Demo 为便于自测直接在本机用 SecretKey 签 userSig。SecretKey 是应用密钥，
> **不要提交到仓库、不要打包进客户端**；生产环境请改由业务服务器签发短时 userSig。
> 详见 [demo/README.md](./demo/README.md)。

## 文档

| 文档 | 中文 | English |
|---|---|---|
| 集成文档 | [docs/zh/集成文档.md](./docs/zh/集成文档.md) | [docs/en/Integration.md](./docs/en/Integration.md) |
| 接口说明 | [docs/zh/API说明.md](./docs/zh/API说明.md) | [docs/en/API.md](./docs/en/API.md) |
| Demo 说明 | [demo/README.md](./demo/README.md) | — |

## 下载 SDK

最新版本 SDK 见 [sdk/DOWNLOAD.md](./sdk/DOWNLOAD.md)。
