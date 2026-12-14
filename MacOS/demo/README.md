# TCloudEffect macOS Demo

一个 AppKit 示例，演示实时视频编辑 SDK 的 **C++ 主接口**在 macOS 上的完整接入：

- 左侧：本地摄像头预览（主播身份，TRTC 推流）
- 右侧：观众视角，可在「默认流」和「AI 流」之间切换
- 右侧面板：场景分类 / 场景列表（缩略图）/ 应用场景 / 清除特效
- 底部：SDK 日志（状态、taskId、错误、保活）

链路：签发 userSig → 主播进房推流 → 观众子实例进房 → 选场景建任务 → 收到 `ACTIVE`
→ 订阅 `effectUserId` 的 AI 流 → 换图 / 停止。

## 环境要求

| 项 | 要求 |
|---|---|
| macOS | 11.0+（arm64 / x86_64） |
| 工具链 | Xcode 14+（含 Command Line Tools）、CMake 3.15+ |
| 网络 | 可访问 TRTC、参考图 COS |
| 摄像头/麦克风 | 首次运行会弹出系统授权 |

macOS 版 TRTC SDK（`TXLiteAVSDK_TRTC_Mac` 13.6）**不入库**（78 MB），由脚本按需下载：

```bash
./scripts/fetch-trtc.sh      # 下载并解压到 sdk/trtc/
```

## 构建与运行

```bash
./scripts/build.sh --run     # 首次会自动下载 TRTC SDK，然后构建并打开 .app
# 或
./scripts/build.sh
open build/TCloudEffectDemo.app
```

构建产物：`build/TCloudEffectDemo.app`（arm64 + x86_64 通用二进制）。

demo **不从源码构建 SDK**，而是链接自带的 SDK 副本（C++ 主接口）：

```
sdk/tcloud_effect/include/tcloud_effect.hpp    头文件
sdk/tcloud_effect/lib/libtcloud_effect.a       静态库（universal，C++ 接口 + C ABI）
```

`demo/sdk/tcloud_effect/` 与包根的 `include/`、`lib/` 同源（同版本、同二进制），
只是复制进来让 demo 目录可以单独分发；更新 SDK 时两处一起替换即可。用别的 SDK
根目录时用 `-DTCE_ROOT=<含 include/ 与 lib/ 的目录>` 指定。静态库架构必须与宿主一致
（`lipo -info sdk/tcloud_effect/lib/libtcloud_effect.a` 确认）。C ABI 的
`libtcloud_effect.dylib` 不参与本 demo。

> 应用使用 **ad-hoc 签名**（`codesign --sign -`），足够触发本机摄像头/麦克风授权。
> 如果修改了 `Info.plist` 或移动了 `.app`，系统可能重新询问权限。

## 配置

配置文件优先级：

1. `.app` 同目录的 `demo.ini`（推荐，便于修改）
2. 当前工作目录的 `demo.ini`
3. `Contents/Resources/demo.ini`（构建时打入的默认值）

菜单 **Demo → 打开配置文件** 可直接编辑当前生效的文件。

```ini
[trtc]
sdkAppId=1600000000    ; 必填
secretKey=             ; ⚠️ 仅 demo 本地签名；生产环境删除并改为服务端签发
roomId=demo_room_mac
userId=anchor_mac      ; 主播身份（推流输入）

[effect]
effectUserId=          ; 留空 = 自动生成 ai_<roomId>_<4hex>
imageUrl=              ; 留空 = 进房后手动选场景
editingType=           ; 0 不预置 / 1 风格迁移 / 2 虚拟试穿 / 3 主体替换 / 4 背景替换
moderation=0           ; 0 严格 / 1 关闭
region=0               ; 0 中国大陆 / 1 全球
```

- 主播、特效、观众三个身份都用本机 `[trtc] secretKey` 生成 userSig；密钥不会上传。
- `userId` 与 `effectUserId` 必须不同：相同/互换时任务会开播计费，但 15 秒内没有视频上行，
  后端会自动关闭会话。
- `region` 接错不会报错，只会安静地打到另一个后端。

> ⚠️ **SecretKey 安全**
> 本 demo 为了让客户不依赖后端就能跑通，直接在本机用 SecretKey 签 userSig。
> SecretKey 是应用密钥：**不要提交到 git、不要打包进客户端、不要发给别人**。
> 生产环境必须由您的业务服务器签发**短时** userSig，客户端通过接口获取；
> SDK 的 `userSigProvider` 就是为此设计的。

## 使用

1. 点「开始（进房 + 推流）」——本地生成 userSig、进房、开始本地预览与推流。
2. 在右侧选择分类与场景，点「应用场景」（或双击）——创建特效任务；状态变为
   `特效已生效（计费中）` 后，右侧自动切到「AI 流」。
3. 再选一个场景并应用 —— 原地换图（同一个 taskId）。
4. 「清除特效」——结束当前任务、停止计费，仍留在房间内。
5. 「停止并退房」——结束任务并退出两个 TRTC 实例。

> 建任务即开始计费；「清除特效」和「停止并退房」都会立即发停止请求，
> 服务端还有 30 秒心跳超时兜底。

## 代码结构

```
src/
├── main.mm / AppDelegate.*      NSApplication、窗口、菜单
├── MainViewController.*         UI、会话编排、场景面板、日志
├── TrtcManager.*                TRTC：主播实例 + 观众 subCloud、订阅、渲染
├── EffectController.*           TCloudEffectClient 的 C++ 薄包装（回调投递到主队列）
├── UserSigClient.*              NSURLSession 同步签发（在后台队列调用）
├── DemoConfig.*                 demo.ini 解析与校验
└── EffectUserId.*               ai_/view_ 身份生成
common/
├── UserSigSigner.*              userSig 本地签名（与 Windows demo 共用）
└── SceneCatalog.*               场景目录（与 Windows demo 共用）
sdk/
├── tcloud_effect/               实时视频编辑 SDK 副本（include/ + lib/）
└── trtc/                        TRTC SDK（scripts/fetch-trtc.sh 下载，不入库）
```

- 回调统一经 `TCloudEffectOptions::setCallbackDispatcher` 投递到主队列，UI 可安全访问。
- 观众子实例由 `[TRTCCloud createSubCloud]` 创建（audience 角色），只订阅视频；
  同进程内远端音频被静音，避免回声。
- 场景目录来自 Windows demo 的 `SceneCatalog.cpp`（已内置到 `common/`），两套 demo 的素材列表保持一致。

## 故障排查

| 现象 | 处理 |
|---|---|
| 启动时报找不到 TRTC SDK | 先运行 `./scripts/fetch-trtc.sh` |
| 配置时报找不到 `libtcloud_effect.a` / `tcloud_effect.hpp` | 用 `-DTCE_ROOT=<SDK 目录>` 指定，该目录需同时含 `include/` 与 `lib/` |
| 摄像头/麦克风没有画面或声音 | 系统设置 → 隐私与安全性 → 摄像头/麦克风，允许 `TCloudEffectDemo` |
| 签名失败 | 检查 `[trtc] sdkAppId` / `secretKey` 是否填写正确 |
| 进房失败 | 检查 SDKAppId、房间号、userSig；日志里会有 TRTC 错误码 |
| 任务一直 `等待开播` | 确认主播推流已开始（本地预览有画面），后端约 15 秒内需要视频上行 |
| AI 流不出现 | 任务需先到 `ACTIVE`，且观众实例已进房；看日志里的 `AI 流已可用` |
| 换了场景画面没变 | `ACCEPTED` 只代表信令已下发；服务端切换失败会走错误回调 |
