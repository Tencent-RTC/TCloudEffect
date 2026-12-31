[简体中文](./README.md) | English

# Real-Time Editing SDK

## What is inside

| Directory | Platform | Artifact |
|---|---|---|
| [**Web**](Web/) | Web (browser) | ESM single file + npm package |
| [**Android**](Android/) | Android | aar |
| [**iOS**](iOS/) | iOS | xcframework |
| [**MacOS**](MacOS/) | macOS (C/C++, universal) | Static library + dynamic library (C ABI) |
| [**Windows**](Windows/) | Windows (C/C++, x64 + Win32) | Static library + DLL import library / DLL |

Web, Android, and iOS each ship Chinese and English READMEs; the macOS entry point is
`MacOS/README.txt`, and the Windows entry point is `Windows/README.md`. Every directory also
ships an integration guide and API reference: Web, Android, and iOS keep them in `docs/` and
`docs/en/`, while macOS and Windows group them by language under `docs/zh/` and `docs/en/`.
Desktop headers and libraries live directly under `include/` and `lib/` (plus `bin/` on Windows);
the other platforms use `sdk/`.

## Quick start

| Platform | How to integrate |
|---|---|
| Web | See `Web/README.md`: install from npm, or reference `Web/sdk/tcloud-effect-web.js` directly |
| Android | See `Android/README.md`: put `Android/sdk/tcloud-effect-android-release.aar` into `libs/` |
| iOS | See `iOS/README.md`: drag `iOS/sdk/TCloudEffect.xcframework` into your project |
| macOS | See `MacOS/README.txt`: link `MacOS/lib/libtcloud_effect.a` for the C++ interface, or `MacOS/lib/libtcloud_effect.dylib` for the C ABI |
| Windows | See `Windows/README.md`: link `Windows/lib/x64/tcloud_effect_static.lib` or `Windows/lib/win32/tcloud_effect_static.lib` for your architecture; for dynamic linking also deploy `Windows/bin/<arch>/tcloud_effect.dll` |

> The desktop C++ interface is available only from the static library; macOS
> `libtcloud_effect.dylib` and Windows `tcloud_effect.dll` export only the C ABI. The Win32
> static library has a stub built-in link — use the x64 package if you need the full built-in
> link.

For detailed steps, parameters, and error codes, see `docs/Integration.md` (Chinese:
`docs/集成文档.md`) and `docs/API.md` (Chinese: `docs/API说明.md`) for Web, Android, and iOS;
for macOS and Windows, see `docs/en/Integration.md` and `docs/en/API.md` (Chinese:
`docs/zh/集成文档.md` and `docs/zh/API说明.md`).

## Before you start

1. Obtain your application's `SDKAppID` and SDK secret key from the TRTC console ("Application Management → Application Info → Application Overview → SDK Secret Key").
2. Prepare a **publicly reachable** `http(s)` reference image
3. Your RTC application has been added to the **Linux allowlist** (submit a ticket in the
   Tencent Cloud console or contact technical support). Without it, no effect picture is
   produced.

Each platform's integration guide has a full "Prerequisites" section. Please read it first.

## Billing and duration

- Billing starts when an effect task **goes live** (the state listener reports `ACTIVE`) and
  stops when you call the stop API
- No separate activation is required. A single task is capped at **5 minutes**

## Getting support

If you run into problems, submit a ticket in the Tencent Cloud console or contact technical
support and provide the following so the issue can be located quickly:

- SDKAppID, room ID, and task ID (`taskId`)
- The time the problem occurred
- What you found after following the troubleshooting steps in the "FAQ" section of the
  integration guide
