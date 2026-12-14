简体中文 | [English](./README.en.md)

# 实时视频编辑 SDK · Windows（x64）

实时视频编辑（Real-Time Editing）将实时音视频画面在云端进行 AI 处理，生成一路**特效画面**并以独立身份推入
实时音视频房间，由业务侧自行订阅渲染。当前支持风格迁移、虚拟试穿、主体替换、背景替换四种能力。

本仓库为 Windows 平台的 SDK 示例与文档，包含一个可运行的 MFC Demo（TRTC 推流 + 控制实时视频编辑任务）、
实时视频编辑 SDK 的 x64 静态库/导入库，以及完整的接口与集成文档。

## 目录结构

```
Windows/
├── README.md / README.en.md      本文件（中英互切）
├── docs/
│   ├── zh/                       集成文档.md、API说明.md
│   └── en/                       Integration.md、API.md
├── demo/                         x64 MFC 示例（源码 + 依赖 + 脚本，自包含）
│   ├── TRTCEffectDemo.sln        解决方案（Debug/Release，仅 x64）
│   ├── TRTCEffectDemo.vcxproj    MSVC v142 工程
│   ├── src/                      界面、会话编排、场景目录、本地签名
│   ├── res/                      对话框资源
│   ├── sdk/
│   │   ├── tcloud_effect/        实时视频编辑 SDK：include/ + lib/（x64 静态库与导入库）
│   │   └── trtc/                 TRTC Windows SDK：include/ + lib/（含 4 个运行时 DLL）
│   ├── scripts/build.ps1         一键构建
│   ├── demo.ini                  Demo 配置模板（构建时拷到输出目录）
│   └── x64/<Config>/             构建产物，已 gitignore
└── sdk/DOWNLOAD.md               最新 SDK 下载入口
```

## 快速开始

环境要求：Windows 10 x64 及以上；Visual Studio 2019+（MSVC v142 工具集）并勾选
**「使用 C++ 的桌面开发」** 与 **「C++ MFC (x86 和 x64)」** 组件；Windows 10 SDK。

### 1. 构建

```powershell
cd demo
.\scripts\build.ps1                        # Release
.\scripts\build.ps1 -Configuration Debug   # Debug
```

脚本会先校验 `demo\sdk\` 下的依赖是否齐全，再调用 MSBuild。产物为：

```
demo\x64\Release\TRTCEffectDemo.exe
```

同一目录下会由 Post-Build 事件自动带上 `liteav.dll`、`liteav_screen.dll`、`txffmpeg.dll`、
`txsoundtouch.dll` 和 `demo.ini`。也可以直接用 Visual Studio 打开 `demo\TRTCEffectDemo.sln` 编译。

> Debug 与 Release 都使用 `/MD` 运行时。实时视频编辑静态库以 `/MD` 编译且带
> `/FAILIFMISMATCH:"RuntimeLibrary=MD_DynamicRelease"`、`"_ITERATOR_DEBUG_LEVEL=0"`，
> 切回 `/MDd` 会报 `LNK2038`。

### 2. 配置 SDKAppID 与 SecretKey

在 [腾讯云实时音视频控制台](https://console.cloud.tencent.com/trtc) 创建应用，在 **应用管理** 页
获取 `SDKAppID` 与 `SecretKey`，写入 `demo\demo.ini`：

```ini
[trtc]
sdkAppId=1400000000          ; 控制台的应用 SDKAppID（纯数字）
secretKey=                   ; 控制台的应用密钥，仅用于 demo 本地签 userSig
roomId=demo_room_1           ; 房间号，字母/数字/下划线/连字符，1~32 位
userId=anchor_1              ; 主播身份，必须与 effectUserId 不同
```

`demo\demo.ini` 是唯一配置源：每次构建都会覆盖输出目录里的 `x64\<Config>\demo.ini`。
程序读的是**exe 同目录**的 `demo.ini`，所以改完配置如果不想重新构建，请手动拷一份过去。

> 主播 `userId` 与特效身份 `effectUserId` 必须不同、不能互换，互换后表现为
> 「任务开播成功、开始计费，但特效画面不出现」。

### 3. 运行

```powershell
.\x64\Release\TRTCEffectDemo.exe
```

点 **Start** 生成本地 userSig 并进房推流；在右侧选择分类与场景后点 **Apply scene**，
状态变为「特效已生效（计费中）」时画面切到 AI 流；**Clear** 结束任务并停止计费，
**Stop** 退出房间。`[effect]` 段全部留空即可，避免一进房就建任务计费。

> Demo 为便于自测直接在本机用 SecretKey 签 userSig。SecretKey 是应用密钥，
> **不要提交到仓库、不要打包进客户端**；生产环境请改由业务服务器签发短时 userSig。

## 集成到自己的工程

### 静态链接（推荐，C++ 任务管理接口）

```cpp
#include "tcloud_effect.hpp"
```

- 头文件目录：`demo\sdk\tcloud_effect\include`
- 链接：`demo\sdk\tcloud_effect\lib\tcloud_effect_static.lib`
- 预处理定义：`TCE_STATIC`
- 编译选项：`/std:c++17 /utf-8`，运行时库 `/MD`（Debug 也用 `/MD`，原因见上）
- 附加依赖：`bcrypt.lib`（HMAC/签名）、`winhttp.lib`（HTTP 传输）、`gdiplus.lib`
- 运行时：静态链接无需分发 DLL

### 动态链接（仅任务管理 C 接口）

```cpp
#include "tcloud_effect.h"
```

链接 `demo\sdk\tcloud_effect\lib\tcloud_effect.lib`，并把对应架构的 `tcloud_effect.dll`
放到 exe 同目录。两种方式不要混用。

> 本包只附带静态库与导入库，**未包含 `tcloud_effect.dll`**；需要动态链接时请从官方发布包
> 取对应架构的 DLL，链接方式与静态链接不要混用。

### 内置链路接入（方式 A）

```cpp
#include "tcloudeffect_realtime.hpp"
```

- 除静态库外，宿主还需链接 TRTC 的 `demo\sdk\trtc\lib\liteav.lib`
- 把 `liteav.dll`、`liteav_screen.dll`、`txffmpeg.dll`、`txsoundtouch.dll` 放到宿主模块同目录
- 默认区域 `CN`，用 `TCloudEffectRealtimeOptions::setRegion()` 切换

## 文档

| 文档 | 中文 | English |
|---|---|---|
| 集成文档 | [docs/zh/集成文档.md](./docs/zh/集成文档.md) | [docs/en/Integration.md](./docs/en/Integration.md) |
| 接口说明 | [docs/zh/API说明.md](./docs/zh/API说明.md) | [docs/en/API.md](./docs/en/API.md) |

## 下载 SDK

最新版本 SDK 见 [sdk/DOWNLOAD.md](./sdk/DOWNLOAD.md)。

## 系统要求

- 本包仅提供 **x64** 版本（库、DLL 与 Demo 工程均为 x64）
- 运行：Windows 10 x64 及以上，需要对应的 Visual C++ 2015–2022 Redistributable (x64)
- 自行编译：Visual Studio 2019+（v142）、Windows 10 SDK、C++ MFC 组件


