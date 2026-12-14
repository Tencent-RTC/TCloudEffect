English | [简体中文](./README.md)

# Real-Time Editing SDK · macOS

The Real-Time Editing SDK processes real-time audio/video frames in the cloud with AI, produces a separate
**effect stream**, and publishes it into your RTC room under its own identity so your app can
subscribe and render it. Supported effects: style transfer, virtual try-on, subject replacement,
and background replacement.

This repository contains the macOS SDK sample and documentation, including a runnable AppKit demo
(TRTC publishing plus an audience view subscribing to the AI stream).

## Layout

```
MacOS/
├── demo/              AppKit sample project (CMake)
│   ├── src/           UI, session orchestration, TRTC, SDK wrapper
│   ├── common/        Signing and scene catalog shared with the Windows demo
│   ├── sdk/           Bundled Real-Time Editing SDK + TRTC (downloaded by script, not committed)
│   └── scripts/       Build and dependency scripts
├── docs/
│   ├── zh/            Integration and API docs (Chinese)
│   └── en/            Integration and API docs
└── sdk/               SDK download entry
```

## Quick start

Requirements: macOS 11.0+, Xcode 14+ (with Command Line Tools), CMake 3.15+.

### 1. Build

```bash
cd demo
./scripts/build.sh          # fetches the TRTC SDK on first run, then builds
```

Or build and launch in one go (configuration is still required, see step 2):

```bash
./scripts/build.sh --run
```

The output is `demo/build/TCloudEffectDemo.app` (arm64 + x86_64 universal binary).

### 2. Configure SDKAppID and SecretKey

Create an application in the
[TRTC console](https://console.cloud.tencent.com/trtc) and copy its `SDKAppID` and
`SecretKey` from **Application Management**, then put them into `demo.ini`:

```bash
cd demo
cp resources/demo.ini build/demo.ini   # next to the .app, highest priority
open -e build/demo.ini
```

```ini
[trtc]
sdkAppId=1400000000          ; SDKAppID from the console (digits only)
secretKey=                   ; application secret key, used only to sign userSig locally in the demo
roomId=demo_room_mac         ; letters/digits/underscore/hyphen, 1-32 chars
userId=anchor_mac            ; anchor identity, must differ from effectUserId
```

Lookup order: `demo.ini` next to the `.app` → `demo.ini` in the current working directory →
bundled `Contents/Resources/demo.ini`. The **Demo → Open Config File** menu item opens the
file actually in use; the bottom log prints its path after launch.

> Editing `demo/resources/demo.ini` only changes the bundled default and requires a rebuild;
> prefer `build/demo.ini` for day-to-day debugging.
> The application also needs the **Linux privilege allowlist** enabled in the console,
> otherwise the cloud produces no effect stream.

### 3. Run

```bash
open demo/build/TCloudEffectDemo.app
```

Click "Start (join + publish)" to sign userSig locally, join the room, preview and publish.
Pick a category and scene on the right and click "Apply" — once the state shows
"Effect active (billing)" the right pane switches to the AI stream. "Clear effect" ends the
task and stops billing; "Stop and leave" tears down both TRTC instances.

> For convenience the demo signs userSig locally with the SecretKey. The SecretKey is an
> application secret: **never commit it or ship it in a client**. In production, issue
> short-lived userSig from your own server. See [demo/README.md](./demo/README.md) for details.

## Documentation

| Document | English | 中文 |
|---|---|---|
| Integration | [docs/en/Integration.md](./docs/en/Integration.md) | [docs/zh/集成文档.md](./docs/zh/集成文档.md) |
| API | [docs/en/API.md](./docs/en/API.md) | [docs/zh/API说明.md](./docs/zh/API说明.md) |
| Demo guide | — | [demo/README.md](./demo/README.md) |

## Download the SDK

See [sdk/DOWNLOAD.en.md](./sdk/DOWNLOAD.en.md) for the latest SDK package.
