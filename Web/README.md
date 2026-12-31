简体中文 | [English](./README.en.md)

# 实时视频编辑 Web SDK · 交付包

　版本：**1.6.0**

> 先读这一页。
> 接入流程见 `docs/集成文档.md`；接口参数、返回值、状态与错误码见 `docs/API说明.md`。
> 英文版：[`README.en.md`](./README.en.md)

## 包里有什么

| 路径 | 说明 |
|---|---|
| `docs/集成文档.md` | 集成文档：接入顺序、接入流程、计费、注意事项 |
| `docs/API说明.md` | 接口说明：参数、返回值、状态、错误码 |
| `docs/en/Integration.md` | 集成文档 · 英文版 |
| `docs/en/API.md` | 接口说明 · 英文版 |
| `sdk/tcloud-effect-web.js` | 可直接引用的 ESM 单文件 |
| `sdk/tcloud-effect-web.min.js` | 同上，压缩版 |
| `sdk/tcloud-effect-web-1.6.0.tgz` | npm 包（`npm i ./sdk/tcloud-effect-web-1.6.0.tgz`） |
| `demo/` | 可跑的示例页面（自带静态服务） |

## 引入

**用 npm 包**

```bash
npm i ./sdk/tcloud-effect-web-1.6.0.tgz
```

```js
import { TCloudEffect } from 'tcloud-effect-web'
```

**或直接引用单文件**

```html
<script type="module">
  import { TCloudEffect } from './sdk/tcloud-effect-web.js'
</script>
```

## 一句话跑起来

```js
import {
  TCloudEffect, TCloudEffectOptions, TCloudEffectRtcInfo,
  TCloudEffectEditingType, TCloudEffectModel, TCloudEffectTaskState,
} from './sdk/tcloud-effect-web.js'

const options = new TCloudEffectOptions({
  rtcInfo: new TCloudEffectRtcInfo({
    appId: rtcInfo.appId, roomId: rtcInfo.roomId,
    anchorId: rtcInfo.anchorId,
    effectUserId: rtcInfo.effectUserId,
    // 必填：(userId) => userSig。SDK 每个请求现取，请返回业务服务器签发的短时签名并从缓存读取。
    userSigProvider: rtcInfo.userSigProvider,
  }),
  // 编辑要求二选一：prompt 或 editingType
  prompt,
  model: TCloudEffectModel.EDITING_VU_V2,  // 默认为 VU V2；也可显式指定
  imageUrls,                               // EDITING_VU_V2 下 0~2 张；VU V1 与 XX 模型只 1 张
  enhancePrompt,                                 // 可选，仅 prompt 路径生效
  resolution,                              // 可选，不设置 = 服务端默认 720p
  // 旧写法：imageUrl, editingType: TCloudEffectEditingType.VIRTUAL_TRYON,
})

const client = TCloudEffect.createEffectClient(options)
client.setOnStateChangeListener((state) => {
  if (state === TCloudEffectTaskState.ACTIVE) { /* live */ }
});
client.setOnErrorListener((message, error) => {});
client.start();

client.stop();   // 发出结束请求；结束以状态 ENDED 为准
```

⚠️ 任务开播后约 15 秒内要有视频上行，否则后端会自动关闭会话。推荐**先推流再创建任务**；若先建任务，请在 15 秒内开始推流。

## 模型与参考图

SDK 提供三个模型：`editing_vu_v1`（旧版，不支持提示词、只 1 张参考图）、`editing_vu_v2`
（0~2 张参考图）与 `editing_xx_2_2`（XX 模型，只 1 张参考图）。不设置 `model` 时默认 `editing_vu_v2`，
可直接使用 `prompt`；仅显式设置旧版模型时不支持。

XX 模型与 VU V2 走同一套交互流程，但没有提示词增强能力，输出分辨率会按采集画面方向转成
WxH 像素对（720p → 横屏 `1280x720` / 竖屏 `720x1280`，1080p → 横屏 `1920x1088` / 竖屏 `1088x1920`）。
各端枚举名与数值见 `docs/API说明.md`。

## 集成时要记住的三件事

1. **推荐先推流、后建流**：先自己的 RTC 进房推流（并确认**真的推起来了**）→ 再 `createEffectClient` →
   再订阅 `client.getEffectUserId()`。若先建任务，需在约 15 秒内开始推流；否则后端会自动关闭会话，
   期间没有画面。
2. **`setOnStateChangeListener` 收到 `ACTIVE` = 计费开始**（`createEffectClient(...)` 同步返回只完成对象装配，尚未建流，也未开始计费）；
   `client.stop()` 是**唯一**停止计费的动作（幂等）。
3. **参考图最多 2 张（VU V1 与 XX 模型只 1 张），只收公网 `http(s)` URL** —— 不接受本地图片、不接受 base64 内联，也不再接受 `ssupload:`。

## 订阅特效画面要留两条路

- 监听远端视频可用事件，匹配 `client.getEffectUserId()` 后订阅；
- 任务创建成功后再主动订阅一次。

特效画面是一个普通 RTC 用户，**不出现在用户列表与进出房事件里**；而您先进房，那条事件
可能早于您注册回调时已经触发。因此创建成功后的首次订阅失败属正常现象。

## 需要你们准备的

- TRTC SDKAppID 与密钥（用于进房推流、订阅特效画面、签 userSig）
- 一张**公网可访问**的参考图 URL

## 运行环境

| 项目 | 要求 |
|---|---|
| 浏览器 | 支持 WebRTC 与 ES Module 的现代浏览器 |
| 协议 | 页面需运行在 HTTPS 或 `localhost` 下 |
| 网络 | 需可访问公网；参考图地址需可被服务端访问 |
| 设备 | 需授予摄像头权限 |

## 跑示例

```bash
cd demo && node serve.mjs     # → http://localhost:5183/demo/index.html
```

⚠️ **不要直接双击 `demo/index.html`** —— 浏览器会拦截 `file://` 下的模块脚本，页面不会工作。
必须先用上面的命令起静态服务，再访问 `http://localhost:5183/...`。服务是包内自带的，不需要额外安装。

页面上填 **TRTC App ID / SecretKey / 公网参考图 URL**，点「创建并连接」。
⚠️ SecretKey 只在浏览器本地用来签两把 userSig，**不会上传**。
⚠️ 示例页的 TRTC SDK 从 CDN 加载，需要外网；另外需要摄像头权限。

## 常见问题

**Q：点下去一段时间才出画面，是卡住了吗？**
不是。`Create` 只分配任务号，建流是异步的，期间状态是 `INITIALIZING`，属正常现象。
真正的成功判据是**画面**，请按上面「订阅要留两条路」处理。

**Q：订阅一直失败，画面不出来？**
先查顺序（上面第 1 条），再看采集画幅有没有**显式指定**（默认档位未必是你想要的，
画幅宽高比与展示区域不一致会出现黑边）。

**Q：userSig 怎么提供？**
必须通过 `rtcInfo.userSigProvider` 提供；SDK 不再接受静态 userSig 字段。请返回业务服务器
签发的**短有效期**签名（建议 5–10 分钟），并在本地缓存、过期前刷新。
保活每 10 秒触发一次，**不要在回调里发网络请求**。请**在过期前完成续期** ——
过期后保活发送失败，服务端随即自动结束任务并停止计费，届时只能重新创建任务。
