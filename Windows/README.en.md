English | [简体中文](./README.md)

# Real-Time Editing SDK · Windows (x64)

The Real-Time Editing SDK processes live audio/video frames in the cloud with AI and pushes the result as a
separate **effect stream** into the RTC room, identified by its own user ID, so your application
can subscribe and render it. Four capabilities are supported: style transfer, virtual try-on,
subject replacement and background replacement.

This directory is the Windows SDK sample and documentation set: a runnable MFC demo (TRTC
publisher + Real-Time Editing task control), the x64 static/import libraries of the SDK, and the full
integration and API docs.

## Layout

```
Windows/
├── README.md / README.en.md      this file (中文/English)
├── docs/
│   ├── zh/                       集成文档.md、API说明.md
│   └── en/                       Integration.md、API.md
├── demo/                         self-contained x64 MFC sample (sources + deps + scripts)
│   ├── TRTCEffectDemo.sln        solution (Debug/Release, x64 only)
│   ├── TRTCEffectDemo.vcxproj    MSVC v142 project
│   ├── src/                      UI, session orchestration, scene catalog, local siging
│   ├── res/                      dialog resources
│   ├── sdk/
│   │   ├── tcloud_effect/        Real-Time Editing SDK: include/ + lib/ (x64 static + import lib)
│   │   └── trtc/                 TRTC Windows SDK: include/ + lib/ (plus 4 runtime DLLs)
│   ├── scripts/build.ps1         one-shot build
│   ├── demo.ini                  demo config template (copied to the output dir on build)
│   └── x64/<Config>/             build output, gitignored
└── sdk/DOWNLOAD.md               latest SDK download entry
```

## Quick start

Requirements: Windows 10 x64 or later; Visual Studio 2019+ (MSVC v142 toolset) with the
**Desktop development with C++** and **C++ MFC for latest v142 build tools (x86 & x64)**
components; Windows 10 SDK.

### 1. Build

```powershell
cd demo
.\scripts\build.ps1                        # Release
.\scripts\build.ps1 -Configuration Debug   # Debug
```

The script verifies the dependencies under `demo\sdk\` first, then calls MSBuild. Output:

```
demo\x64\Release\TRTCEffectDemo.exe
```

The post-build step also places `liteav.dll`, `liteav_screen.dll`, `txffmpeg.dll`,
`txsoundtouch.dll` and `demo.ini` next to the executable. You can also open
`demo\TRTCEffectDemo.sln` in Visual Studio and build there.

> Both Debug and Release use the `/MD` runtime. The Real-Time Editing static library is built with
> `/MD` and carries `/FAILIFMISMATCH:"RuntimeLibrary=MD_DynamicRelease"` as well as
> `"_ITERATOR_DEBUG_LEVEL=0"`; switching back to `/MDd` fails with `LNK2038`.

### 2. Configure SDKAppID and SecretKey

Create an application in the
[TRTC console](https://console.cloud.tencent.com/trtc), copy `SDKAppID` and `SecretKey` from the
**Application Management** page, and fill in `demo\demo.ini`:

```ini
[trtc]
sdkAppId=1400000000          ; application SDKAppID (digits only)
secretKey=                   ; application key, demo-only local userSig signing
roomId=demo_room_1           ; room id: letters/digits/underscore/hyphen, 1-32 chars
userId=anchor_1              ; anchor identity, must differ from effectUserId
```

`demo\demo.ini` is the single source of truth: every build overwrites `x64\<Config>\demo.ini`.
The program reads the `demo.ini` **next to the executable**, so if you edit the config without
rebuilding, copy the file over manually.

> The anchor `userId` and the effect `effectUserId` must be different and must not be swapped.
> A swapped pair shows up as "task started and billing began, but no effect frames appear".

### 3. Run

```powershell
.\x64\Release\TRTCEffectDemo.exe
```

Press **Start** to sign a local userSig, join the room and publish. Pick a category and scene on
the right, then press **Apply scene**; once the status reads "effect active (billing)" the view
switches to the AI stream. **Clear** ends the task and stops billing, **Stop** leaves the room.
Leave the whole `[effect]` section empty to avoid creating a billable task right after joining.

> For convenience the demo signs userSig locally with the SecretKey. The SecretKey is an
> application secret: **never commit it, never ship it inside a client**. In production, sign
> short-lived userSig on your business server.

## Integrating into your own project

### Static linking (recommended, C++ task-management interface)

```cpp
#include "tcloud_effect.hpp"
```

- Include directory: `demo\sdk\tcloud_effect\include`
- Link: `demo\sdk\tcloud_effect\lib\tcloud_effect_static.lib`
- Preprocessor definition: `TCE_STATIC`
- Compiler flags: `/std:c++17 /utf-8`, runtime library `/MD` (Debug also uses `/MD`, see above)
- Additional dependencies: `bcrypt.lib` (HMAC/signing), `winhttp.lib` (HTTP transport), `gdiplus.lib`
- No DLL to ship with static linking

### Dynamic linking (task-management C API only)

```cpp
#include "tcloud_effect.h"
```

Link `demo\sdk\tcloud_effect\lib\tcloud_effect.lib` and place `tcloud_effect.dll` for the
matching architecture next to your executable. Do not mix the two linkage modes.

> This package ships the static and import libraries only; **`tcloud_effect.dll` is not
> included**. Get the DLL from the official release package if you need dynamic linking, and
> never mix the two linkage modes.

### Built-in link integration (Mode A)

```cpp
#include "tcloudeffect_realtime.hpp"
```

- Besides the static library, the host must link TRTC's `demo\sdk\trtc\lib\liteav.lib`
- Copy `liteav.dll`, `liteav_screen.dll`, `txffmpeg.dll` and `txsoundtouch.dll` next to your module
- Default region is `CN`; switch with `TCloudEffectRealtimeOptions::setRegion()`

## Documentation

| Document | 中文 | English |
|---|---|---|
| Integration | [docs/zh/集成文档.md](./docs/zh/集成文档.md) | [docs/en/Integration.md](./docs/en/Integration.md) |
| API reference | [docs/zh/API说明.md](./docs/zh/API说明.md) | [docs/en/API.md](./docs/en/API.md) |

## Download the SDK

See [sdk/DOWNLOAD.en.md](./sdk/DOWNLOAD.en.md) for the latest release.

## System requirements

- This package ships **x64 only** (libraries, DLLs and the demo project are all x64)
- Runtime: Windows 10 x64 or later, plus the Visual C++ 2015-2022 Redistributable (x64)
- Building: Visual Studio 2019+ (v142), Windows 10 SDK, C++ MFC component


