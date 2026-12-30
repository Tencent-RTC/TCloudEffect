# 实时视频编辑 Web SDK · 接口文档

> **最近更新时间**：2026-12-30　　**SDK 版本**：1.6.0　　**适用**：Web（浏览器）

本文描述实时视频编辑 Web SDK 的对外接口、参数、返回值、状态与错误码。
接入流程与注意事项详见**集成文档**（`集成文档.md`）。

---

## 1. 接口概览

SDK 提供两个入口：**SDK 实时链路**（高层，SDK 内置 RTC，推荐）与**接入已有 TRTC 房间**（低层，自行接 RTC）。

| 接口 / 对象 | 说明 |
|---|---|
| `TCloudEffectRealtime.createRealtimeClient(options)` | **SDK 实时链路**：输入摄像头 + 麦克风，AI 处理后的视频 + 音频渲染到 `videoContainer`（见第 9 节） |
| `TCloudEffect.createEffectClient(options)` | **接入已有 TRTC 房间**：创建特效任务，返回特效任务客户端对象（见第 3 节） |
| `client.start()` | 启动建流 |
| `client.updateEffect(params)` | 切换参考图与特效类型 |
| `client.stop()` | 结束特效任务并停止计费 |
| `client` 只读属性 | 查询任务标识与状态 |
| `client.setOnStateChangeListener` | 接收任务状态变化 |
| `client.setOnErrorListener` | 接收创建期与运行期的错误信息 |

---

## 2. 引入

```js
import {
  TCloudEffect,                   // 入口类
  TCloudEffectOptions,            // 创建参数
  TCloudEffectRtcInfo,            // 房间与身份信息
  TCloudEffectClient,             // 客户端类型
  TCloudEffectUpdateResult,       // updateEffect 返回值枚举（数值）
  TCloudEffectErrorCode,          // 错误码枚举（数值）
  TCloudEffectTaskState,          // 任务状态枚举（数值）
  TCloudEffectEditingType,        // 编辑场景枚举（数值）
  TCloudEffectModerationLevel,    // 审核级别枚举（数值）
  TCloudEffectRegion,             // 服务区域枚举（数值）
} from 'tcloud-effect-web'
```

---

## 3. `TCloudEffect.createEffectClient(options)`

### 3.1 功能说明

创建一个特效任务。`options` 必须是 `TCloudEffectOptions` 实例，`options.rtcInfo` 必须是
`TCloudEffectRtcInfo` 实例；传入普通对象会抛出 `TypeError`。

该接口同步返回尚未启动的 `TCloudEffectClient`（`state === TCloudEffectTaskState.IDLE`），
仅完成参数校验与对象装配，不会发起请求。创建完成后按以下顺序启动：

1. `client.setOnErrorListener(...)` / `client.setOnStateChangeListener(...)` / `client.setLogger(...)`（可选）
2. `client.start()`

以上方法见 4.1。

建流由服务端异步完成。`start()` 之后状态依次为 `CREATING` → `INITIALIZING` → `ACTIVE`；
**任务开播（收到 `ACTIVE`）才开始计费**，失败统一通过 `setOnErrorListener` 上报。

### 3.2 `TCloudEffectOptions`

| 属性 | 类型 | 说明 |
|---|---|---|
| `rtcInfo` | `TCloudEffectRtcInfo` | 必填。房间与身份信息，见 3.3 |
| `prompt` | string | 与 `editingType` **二选一**。目标效果的自然语言描述，非空、不超过 4096 字符，见 3.4 |
| `editingType` | `TCloudEffectEditingType` | 与 `prompt` **二选一**。编辑场景，见 3.4；使用 `prompt` 时不设置 |
| `imageUrls` | string[] | 选填。参考图地址，VU V2 最多 2 张、VU V1 与 XX 模型最多 1 张，每张需为公网可访问的 `http(s)` 图片地址；与 `imageUrl` 互斥 |
| `imageUrl` | string | 选填。旧版单张参考图；设置 `imageUrls` 时请不要再设置它 |
| `enhancePrompt` | boolean | 选填。是否启用提示词增强，默认由服务端决定（开启）；**只在 `prompt` 路径生效** |
| `model` | `TCloudEffectModel` | 选填。后端模型，见 3.5；不设置时默认 `EDITING_VU_V2`；不能是旧版模型 |
| `resolution` | `TCloudEffectResolution` | 选填。输出分辨率，见 3.6；不设置由服务端决定（720p） |
| `moderationLevel` | `TCloudEffectModerationLevel` | 选填。内容审核级别，见 3.7；默认 `STRICT` |
| `region` | `TCloudEffectRegion` | 选填。服务区域，默认 `CN`；海外业务必须显式设 `GLOBAL` |

以上属性可在构造时一次传入（见 3.9 示例），也可通过对应 setter（`setRtcInfo` / `setPrompt` /
`setEditingType` / `setImageUrls` / `setImageUrl` / `setEnhancePrompt` / `setModel` / `setResolution` /
`setModerationLevel` / `setRegion`）逐个设置。setter 返回 options 本身，支持链式调用。

> **互斥关系**：`prompt` 与 `editingType` 必须且只能设置一个；`imageUrl` 与 `imageUrls` 不能同时设置。
> 使用 `prompt` 时默认模型为 `EDITING_VU_V2`，仅显式设置旧版模型时不支持。

**说明**：服务接入地址已内置在 SDK 中，无需配置；用 `region` 选择中国大陆或全球后端。
每次请求使用 `rtcInfo` 中的应用 ID、特效身份（复用 `effectUserId`）与对应的 userSig 进行鉴权。

**`region` 取值**

| 枚举 | 数值 | 说明 |
|---|---|---|
| `TCloudEffectRegion.CN` | `0` | 中国大陆（默认） |
| `TCloudEffectRegion.GLOBAL` | `1` | 全球 |

### 3.3 `TCloudEffectRtcInfo`

| 属性 | 类型 | 是否必填 | 说明 |
|---|---|---|---|
| `appId` | string | 是 | 实时音视频应用的 SDKAppID |
| `roomId` | string | 是 | 房间号，需为字符串 |
| `anchorId` | string | 是 | 主播身份，即推流使用的用户身份。服务端拉取该路流作为特效处理输入 |
| `effectUserId` | string | 是 | 特效画面在房间中的用户身份，由您自行指定，订阅该身份可获得特效画面 |
| `userSigProvider` | function | 是 | userSig 的现取来源，见 [3.3.1](#331-usersigprovider) |

以上属性可在构造时一次传入，也可通过同名 setter 逐个设置，setter 返回 rtcInfo 本身，
支持链式调用。

**说明**：`roomId`、`anchorId`、`effectUserId` 仅支持字母、数字、下划线与连字符，
长度不超过 32 个字符。**SDK 不再接受静态 userSig 字段**：长有效期 bearer 凭证一旦
落在客户端配置里，泄漏即等于主播身份可被冒用；请统一通过 `userSigProvider` 提供短时签名。

> **注意**
> `anchorId` 与 `effectUserId` 应使用不同的身份值，且不可互换。若两者相同或互换，任务会
> 开播并开始计费，但约 15 秒内没有视频上行时后端会自动关闭会话，无法获取特效画面。

### 3.3.1 `userSigProvider`

类型：`(userId: string) => string`

用于 userSig 由您的业务服务器签发、有效期通常短于一场直播的场景。该函数会在
**每个请求**发出前被调用一次，按入参 `userId` 区分身份：

- `effectUserId` —— 每个请求信封的鉴权身份，同时用于建流时的 `RtcInfo.Token`
- `anchorId` —— 仅 SDK 实时链路的本地 TRTC 进房使用；任务管理只用它做 `RtcInfo.SubUserId`

> **注意**
> - 返回值必须是非空字符串，否则该次请求以 `SIGNATURE_INVALID` 失败。
> - 必须返回**短有效期**签名（建议 5–10 分钟），并在过期前续期。
> - 回调是**同步**的，且保活每 10 秒触发一次；请在业务侧缓存签名，不要在回调里发网络请求。

```js
const sigCache = new Map()

const options = new TCloudEffectOptions({
  rtcInfo: new TCloudEffectRtcInfo({
    appId: '1400000000',
    roomId: 'room_123',
    anchorId: 'push_room_123',
    effectUserId: 'ai_room_123_a1b2',
    userSigProvider: (userId) => sigCache.get(userId) ?? '',
  }),
  imageUrl: 'https://example.com/ref.png',
  editingType: TCloudEffectEditingType.VIRTUAL_TRYON,
})

const client = TCloudEffect.createEffectClient(options)
```

### 3.4 编辑要求：`prompt` 与 `editingType` 二选一

创建时必须且只能提供一种编辑要求；修改时最多提供一种，两者都不传表示沿用上一次生效的编辑要求。

- `prompt`：自然语言描述，由您完整描述目标效果；
- `editingType`：选择预设场景，由服务端按场景套用内置提示词。

创建时两者同时设置或同时不设置都会在本地抛出 `INVALID_REQUEST`。

**`editingType` 取值**

| 枚举成员 | 数值 | 说明 |
|---|---|---|
| `TCloudEffectEditingType.STYLE_TRANSFER` | `1` | 风格渲染 |
| `TCloudEffectEditingType.VIRTUAL_TRYON` | `2` | 虚拟换衣 |
| `TCloudEffectEditingType.SUBJECT_REPLACEMENT` | `3` | 角色替换 |
| `TCloudEffectEditingType.BACKGROUND_REPLACEMENT` | `4` | 背景替换 |

> 不设置 `editingType`（`null` / `undefined`）时：创建表示改用 `prompt`；`updateEffect` 表示沿用当前。

**`prompt` 规则**

- 非空字符串，最长 4096 字符；
- 默认模型为 `EDITING_VU_V2`，支持 `prompt`；仅显式设置 `EDITING_VU_V1` 时在本地拒绝（见 3.5）；
- `enhancePrompt` 只在 `prompt` 路径生效；使用 `editingType` 时由服务端按场景决定是否增强。

### 3.5 `model` 取值

默认为 VU V2；也可显式指定模型；使用 `editingType` 时可不设置。

| 枚举成员 | 数值 | 协议值 | 说明 |
|---|---|---|---|
| `TCloudEffectModel.EDITING_VU_V1` | `1` | `editing_vu_v1` | 旧版模型，不支持 `prompt` |
| `TCloudEffectModel.EDITING_VU_V2` | `2` | `editing_vu_v2` | 支持 `prompt` |
| `TCloudEffectModel.EDITING_XX_2_2` | `3` | `editing_xx_2_2` | XX 模型，支持 `prompt`，只支持 1 张参考图 |

> 不设置 `model`（`null` / `undefined`）时，SDK 默认使用 `EDITING_VU_V2`，请求中发送
> `Model=editing_vu_v2`；只有显式设置 `EDITING_VU_V1` 时才不支持 `prompt`（本地拒绝）。
> 后续新增的模型同样支持 `prompt`。
>
> ⚠️ 显式设置 `EDITING_VU_V1` 时只支持 **1 张**参考图；`EDITING_VU_V2` 支持 **0~2 张**；
> `EDITING_XX_2_2` 只支持 **1 张**参考图。
>
> XX 模型走同一套交互流程（同样的状态回调、保活与结束方式）；
> 区别只在参考图数量与输出分辨率口径。**XX 模型没有提示词增强能力**：这些模型下
> 即使设置 `enhancePrompt`（含 `updateEffect`），SDK 也不会发送增强字段。
>
> VU V1 的 `updateEffect` 只支持 1 张参考图，且不支持 `prompt`（本地拒绝）；VU V1 下修改接口不支持清空参考图。

### 3.6 `resolution` 取值

| 枚举成员 | 数值 | 协议值 | 说明 |
|---|---|---|---|
| `TCloudEffectResolution.R720_1280` | `3` | `720x1280` | 竖屏 720p |
| `TCloudEffectResolution.R1280_720` | `4` | `1280x720` | 横屏 720p |
| `TCloudEffectResolution.R1080_1920` | `5` | `1080x1920` | 竖屏 1080p |
| `TCloudEffectResolution.R1920_1080` | `6` | `1920x1080` | 横屏 1080p |
| `TCloudEffectResolution.P720`（已废弃） | `1` | `720p` | 兼容旧值 |
| `TCloudEffectResolution.P1080`（已废弃） | `2` | `1080p` | 兼容旧值 |

> 不设置 `resolution`（`null` / `undefined`）表示不发送该字段，由服务端决定（默认 720p）。
>
> 新值在 `TCloudEffectClient` 与 `TCloudEffectRealtimeClient` 上映射一致：VU 模型折叠为 `720p` / `1080p`；
> XX 模型 `720x1280` / `1280x720` 原样发送，`1080x1920` → `1088x1920`、`1920x1080` → `1920x1088`。
> 旧值 `P720` / `P1080` 已废弃但保持原有行为：Realtime 按采集画面方向转像素对，控制面按横屏处理。

### 3.7 `moderationLevel` 取值

| 枚举成员 | 数值 | 说明 |
|---|---|---|
| `TCloudEffectModerationLevel.STRICT` | `0` | 严格审核（默认） |
| `TCloudEffectModerationLevel.OFF` | `1` | 关闭审核 |

**说明**：`OFF` 可能被服务端调整为 `STRICT`，实际生效的审核策略以服务端为准。

### 3.8 返回值

同步返回客户端对象；参数非法时同步抛出 `TCloudEffectError`（`INVALID_REQUEST`），错误码见第 7 节。
返回时任务尚未开播；开播以 `setOnStateChangeListener` 收到
`TCloudEffectTaskState.ACTIVE` 为准。

### 3.9 示例

```js
// 方式一：自然语言提示词（推荐）
const options = new TCloudEffectOptions({
  rtcInfo: new TCloudEffectRtcInfo({
    appId: '1400000000',
    roomId: 'room_123',
    anchorId: 'push_room_123',
    effectUserId: 'ai_room_123_a1b2',
    userSigProvider: (userId) => sigCache.get(userId) ?? '',
  }),
  prompt: '将画面背景变为雪山，保留人物动作',
  model: TCloudEffectModel.EDITING_VU_V2,   // 默认为 VU V2；也可显式指定
  imageUrls: ['https://example.com/ref-1.png'], // 选填，0~2 张
  enhancePrompt: true,                              // 选填
  resolution: TCloudEffectResolution.R1080_1920, // 选填
  moderationLevel: TCloudEffectModerationLevel.STRICT,
})

// 方式二：预设场景（旧调用方式仍然兼容）
const legacyOptions = new TCloudEffectOptions({
  rtcInfo,
  imageUrl: 'https://example.com/ref.png',
  editingType: TCloudEffectEditingType.VIRTUAL_TRYON,
})

const client = TCloudEffect.createEffectClient(options)

// 先挂监听/日志，再启动
client.setOnErrorListener((message, error) => console.error('[effect]', message, error.getCode()))
client.setOnStateChangeListener((state) => {
  if (state === TCloudEffectTaskState.ACTIVE) { /* 已开播 = 计费起点 */ }
})
client.start()
```

---

## 4. `TCloudEffectClient` 对象

### 4.1 监听、日志与启动

监听器与日志通过客户端对象设置，设置完成后再调用 `start()`：

| 方法 | 说明 |
|---|---|
| `setOnErrorListener(fn)` | 创建期与运行期的错误均通过该回调上报；`fn(message, error)`，`error` 为 `TCloudEffectError` |
| `setOnStateChangeListener(fn)` | 状态监听；`fn(state)`，仅回调新状态。收到 `TCloudEffectTaskState.ACTIVE` 表示任务已开播并开始计费 |
| `setLogger(fn)` | 诊断日志；`fn(message)` |
| `start()` | 启动建流；重复调用无副作用 |

> 日志是一行纯文本；任务身份只出现在 `Task created: taskId=…` 那一行，其余日志不加前缀。

### 4.2 只读属性 / 读取方法

| 属性 / 方法 | 类型 | 说明 |
|---|---|---|
| `taskId` / `getTaskId()` | string | 任务标识，为不透明字符串，仅用于透传与问题定位。建流响应到达后才有值 |
| `effectUserId` / `getEffectUserId()` | string | 特效画面在房间中的用户身份，订阅该身份可获得特效画面 |
| `remainingSeconds` / `getRemainingSeconds()` | number | 任务剩余时长（秒）。任务开播前为 `0`，不代表无时长限制 |

> 当前状态与错误通过 `setOnStateChangeListener` / `setOnErrorListener` 回调获取。
> 如需在界面展示，请在回调中保存最新一份。

### 4.3 `updateEffect(options)`

修改编辑效果 / 参考图。

**对象形式（推荐）**

```js
client.updateEffect({
  prompt: '为画面增加赛博朋克霓虹光效，保留人物动作',
  imageUrls: ['https://example.com/ref-2.png'],
  enhancePrompt: true,
})
```

| 字段 | 类型 | 是否必填 | 说明 |
|---|---|---|---|
| `prompt` | string | 与 `editingType` 二选一 | 新的完整编辑要求，非空、不超过 4096 字符 |
| `editingType` | `TCloudEffectEditingType` | 与 `prompt` 二选一 | 新的预设场景，取值同 3.4 |
| `imageUrls` | string[] | 否 | 新的参考图，最多 2 张。**不传 = 本次不使用参考图（清空）**；传 `[]` 同样表示清空；传数组则替换 |
| `enhancePrompt` | boolean | 否 | 仅 `prompt` 路径生效 |

规则：

- `prompt` 与 `editingType` **最多设置一个**；
- 两者都不传时，沿用上一次生效的编辑要求（兼容旧调用）；
- `imageUrls` 的“不传”表示**清空参考图**，与旧版“不传则保持当前图”不同，请注意；
- 修改接口不传 `model`，模型由创建任务时确定。

**位置参数形式（兼容旧调用）**

```js
client.updateEffect(imageUrl, editingType)
```

| 参数 | 类型 | 是否必填 | 说明 |
|---|---|---|---|
| `imageUrl` | string | 否 | 新的单张参考图；传空则不发送参考图（服务端清空） |
| `editingType` | `TCloudEffectEditingType` | 否 | 新的预设场景；不传或传 `null` 则沿用当前值 |

**返回值**

| 返回值 | 说明 |
|---|---|
| `ACCEPTED` | 请求已发出，不代表已生效 |
| `NOT_READY` | 任务当前不在 `TCloudEffectTaskState.ACTIVE` 状态，请排队重试 |
| `REJECTED` | 本地校验未通过（编辑要求或参考图不合法） |
| `RELEASED` | 任务已结束或处于终态 |

> **注意**
> `ACCEPTED` 仅表示请求已受理；切换结果不另行回调，失败通过 `setOnErrorListener` 上报。
> 请勿因未收到回执而重发，以免重复触发切换。切换是否生效以画面变化为准。

**示例**

```js
const result = client.updateEffect('https://example.com/ref2.png')
if (result === TCloudEffectUpdateResult.NOT_READY) {
  // 任务尚未开播或已结束，请稍后重试
}
```

### 4.4 `stop()`

发出结束请求并停止计费。该接口可重复调用，无返回值；结束以
`setOnStateChangeListener` 收到 `TCloudEffectTaskState.ENDED` 为准。

```js
client.stop()
```

**说明**：`stop()` 调用后立即返回，表示结束请求已发出。若请求未能送达，服务端会在心跳超时后
自动结束任务并停止计费。

---

## 5. 任务状态

### 5.1 客户端状态（`setOnStateChangeListener`）

| 枚举成员 | 数值 | 说明 |
|---|---|---|
| `TCloudEffectTaskState.IDLE` | `0` | 未开始 |
| `TCloudEffectTaskState.CREATING` | `1` | 正在创建任务 |
| `TCloudEffectTaskState.INITIALIZING` | `2` | 任务已创建，正在初始化，尚未开播 |
| `TCloudEffectTaskState.ACTIVE` | `3` | 已开播，处于计费中 |
| `TCloudEffectTaskState.ENDING` | `4` | 正在结束 |
| `TCloudEffectTaskState.ENDED` | `5` | 已结束 |
| `TCloudEffectTaskState.FAILED` | `6` | 已失败，原因见 `setOnErrorListener` 回调中的 `error` |

**说明**：`TCloudEffectTaskState.ACTIVE` 表示任务已开播并开始计费（计费只发生在这一个状态），不代表特效画面已经渲染成功。
任务可能由于达到单场时长上限（当前默认 **5 分钟**）、心跳超时等原因进入 `ENDED`；如需继续使用，请重新创建任务。
需要日志里的字符串状态时，可用 `TCloudEffectTaskStateName(state)` 转换。

---

## 6. 错误监听 `setOnErrorListener`

创建期与运行期的错误统一通过该回调上报。

```js
client.setOnErrorListener((message, error) => {
  console.error(message, error.code, error.retryable)
})
```

| 参数 | 类型 | 说明 |
|---|---|---|
| `message` | string | 错误描述，可直接写入日志 |
| `error.code` / `error.getCode()` | TCloudEffectErrorCode（数值） | 错误码，见第 7 节 |
| `error.isRetryable()` / `error.retryable` | boolean | 是否建议重试 |
| `error.getDetail()` / `error.detail` | string | 原始错误信息，仅用于问题定位，不建议展示给终端用户 |
| `error.getMessage()` | string | 与 `message` 相同的错误描述 |

**说明**：切换特效失败与任务异常结束均为异步发生，同样通过该回调上报。

---

**`TCloudEffectError` 与 `TCloudEffectErrorCode` 的关系**：`TCloudEffectError` 是**错误对象**，
作为 `setOnErrorListener` 的第二个参数传入；`TCloudEffectErrorCode` 是**错误码枚举**，
通过 `error.code` 获取，用于判断具体原因。

## 7. 错误码

| 错误码 | 数值 | 说明 | 建议处理 |
|---|---|---|---|
| `INVALID_REQUEST` | `2` | 请求参数不合法，如必填项缺失、格式错误、`editingType` 不支持、参考图地址不合法 | 检查参数后重试；无需重试相同请求 |
| `SIGNATURE_INVALID` | `1` | 鉴权失败：userSig 无效、已过期，或请求时间戳与服务端偏差过大 | 检查 `userSigProvider` 是否为**主播身份**返回了有效签名、是否为空；请核对运行环境的系统时钟 |
| `CONCURRENCY_LIMIT` | `3` | 并发任务数超出限制 | 结束部分任务后重试 |
| `SESSION_NOT_FOUND` | `5` | 任务不存在，可能已结束或被回收 | 重新创建任务 |
| `RESOURCE_UNAVAILABLE` | `4` | 特效资源暂时不可用；或任务在开播前就已结束 | 可稍后重试 / 重新创建 |
| `SERVICE_UNAVAILABLE` | `0` | 服务暂时不可用，未识别的错误均归于此错误码 | 可稍后重试 |
| `CAMERA_PERMISSION_DENIED` | `6` | 摄像头或麦克风权限被用户拒绝 | 引导用户授权后重试 |
| `MEDIA_ERROR` | `7` | 设备缺失、被占用或采集失败 | 检查设备后重试 |

**说明**：当前版本可能产生的错误码为下表所列；未识别的错误统一返回 `SERVICE_UNAVAILABLE`。

---

## 8. 导出项

| 导出项 | 类型 | 说明 |
|---|---|---|
| `TCloudEffect` | class | 入口类（`TCloudEffect.createEffectClient(options)`），见第 3 节 |
| `TCloudEffectOptions` | class | 创建参数，见 3.2 |
| `TCloudEffectRtcInfo` | class | 房间与身份信息，见 3.3 |
| `TCloudEffectClient` | class | 客户端，见第 4 节 |
| `TCloudEffectUpdateResult` | enum | `updateEffect` 的返回值枚举（数值），见 4.3 |
| `TCloudEffectError` | class | 错误对象（`getCode()` / `getMessage()` / `getDetail()` / `isRetryable()`），见第 6、7 节 |
| `TCloudEffectErrorCode` | enum | 错误码枚举（数值），见第 7 节 |
| `TCloudEffectTaskState` | enum | 客户端任务状态枚举（数值），见 5.1 |
| `TCloudEffectEditingType` | enum | 编辑场景枚举（数值），见 3.4 |
| `TCloudEffectModel` | enum | 后端模型枚举（数值），见 3.5 |
| `TCloudEffectResolution` | enum | 输出分辨率枚举（数值），见 3.6 |
| `TCloudEffectModerationLevel` | enum | 内容审核级别枚举（数值），见 3.7 |
| `TCloudEffectRegion` | enum | 服务区域枚举（数值），见 3.2 |
| `TCloudEffectTaskStateName` | function | 状态数值 → 状态名（用于日志） |
| `TCloudEffectEditingTypeName` | function | 编辑场景数值 → 场景名 |
| `TCloudEffectModelName` | function | 模型数值 → 协议值 |
| `TCloudEffectResolutionName` | function | 分辨率数值 → 协议值 |
| `TCloudEffectModerationLevelName` | function | 审核级别数值 → 级别名 |
| `TCloudEffectRegionName` | function | 服务区域数值 → 区域名 |
| `TCloudEffectUpdateResultName` | function | 指令结果数值 → 名字 |
| `TCloudEffectErrorCodeName` | function | 错误码数值 → 名字 |
| `TCloudEffectRealtime` | class | SDK 实时链路入口类（`TCloudEffectRealtime.createRealtimeClient(options)`），见第 9 节 |
| `TCloudEffectRealtimeOptions` | class | SDK 实时链路创建参数，见 9.2 |
| `TCloudEffectRealtimeClient` | class | SDK 实时链路客户端，见 9.3 |
| `TCloudEffectRealtimeState` | enum | 实时状态枚举（数值），见 9.4 |
| `TCloudEffectRealtimeStateName` | function | 实时状态数值 → 名字 |

---

## 9. SDK 实时链路 `TCloudEffectRealtime.createRealtimeClient(options)`

### 9.1 功能说明

SDK 实时链路是 SDK 提供的**高层入口**：您输入摄像头 + 麦克风，SDK 在内部完成进房、推流、
创建特效任务、订阅特效画面，并把 AI 处理后的**视频 + 音频**渲染到您提供的容器。
接入方无需直接对接 RTC。

SDK 实时链路在内部**复用任务管理**（第 3~7 节的 `TCloudEffect.createEffectClient`），两者共享同一套
房间身份与参考图概念；区别只在于 SDK 实时链路把音视频链路也收进了 SDK。

### 9.2 `TCloudEffectRealtimeOptions`

创建参数。字段与任务管理 `TCloudEffectOptions` 一致，另多三个 SDK 实时链路专用字段：

| 方法 | 说明 |
|---|---|
| `setRtcInfo(rtcInfo)` | 房间与身份信息（`TCloudEffectRtcInfo` 实例），见 3.3 |
| `setPrompt(prompt)` | 提示词，与 `setEditingType` 二选一，见 3.4 |
| `setEditingType(type)` | 预设场景，与 `setPrompt` 二选一，见 3.4 |
| `setImageUrls(urls)` | 参考图数组（0~2 张） |
| `setImageUrl(url)` | 旧版单张参考图 |
| `setEnhancePrompt(enabled)` | 提示词增强（仅 `prompt` 路径生效） |
| `setModel(model)` | 后端模型；默认为 VU V2；也可显式指定，见 3.5 |
| `setResolution(resolution)` | 输出分辨率，见 3.6 |
| `setModerationLevel(level)` | 审核级别，见 3.7 |
| `setRegion(region)` | 服务区域，见 3.2 |
| `setVideoContainer(container)` | **AI 结果渲染容器**（元素或其 id）；与 Android 的 `ViewGroup`、iOS 的 `UIView` 同义 |
| `setCameraContainer(container)` | 本地摄像头预览容器；省略则只采集、不显示本地小窗 |
| `setTrtcSdk(module)` | 注入 TRTC 模块（默认导出对象） |

> ⚠️ `setTrtcSdk` 注入的是 TRTC SDK 的**模块**——`import TRTC from 'trtc-sdk-v5'` 得到的默认
> 导出，或通过 `<script>` 加载 `trtc.js` 后挂在 `window.TRTC` 上的对象——**不是** `TRTC.create()`
> 出来的引擎实例。省略时 SDK 读取 `window.TRTC`。

### 9.3 `TCloudEffectRealtimeClient` 对象

与 `TCloudEffectClient` 一致：`setOn*Listener` / `setLogger` 返回 client 本身，`getXxx()` 读状态。

> **同步返回、状态驱动**：`createCameraInput` / `start` 都**同步返回 client**，没有 Promise，
> 也没有 ready 回调。成功看 `setOnStateChangeListener`（`CAPTURING` / `LIVE`），失败只走
> `setOnErrorListener`。`createCameraInput(profile).start()` 允许连写（`start` 会等采集完成）。
> 非法 `profile`、未采集就 `start`、重复 `start` 等误用同样走 `onError(INVALID_REQUEST)`，不抛异常。

| 方法 / 属性 | 说明 |
|---|---|
| `createCameraInput(profile)` | 采集本地摄像头 + 麦克风并预览到 `cameraContainer`；同步返回 client。成功 → `CAPTURING`，失败 → `onError` |
| `createExternalInput({ videoTrack, audioTrack })` | 用**外部**视频/音频轨采集（不打开摄像头/麦克风），视频轨必填、音频轨可选；同样同步返回 |
| `start()` | 跑完整条链路：进房 → 推流 → 创建任务 → 订阅；同步返回 client，到达 `LIVE` 由状态通知 |
| `getResultStream()` | **Web 高级能力**：返回 AI 处理后的视频 + 音频流（`MediaStream`），到达 `LIVE` 后调用 |
| `setResultStreamListener(fn)` | 结果流监听：可用时回调一次 `MediaStream`；**设置后 SDK 不再自动渲染到 `videoContainer`** |
| `stop()` | 结束链路并停止计费（幂等） |
| `setOnStateChangeListener(fn)` | 接收实时状态变化，见 9.4 |
| `setOnErrorListener(fn)` | 唯一错误通道，见第 6 节 |
| `setLogger(fn)` | 设置诊断日志 |
| `getState()` / `state` | 当前实时状态（数值枚举），见 9.4 |
| `getEffectUserId()` | 特效画面在房间中的身份（调试用） |

> **结果音频默认不在本地播放**：订阅成功后 SDK 把远端音量置 0，避免主播听到自己延迟后的声音（回声）。
> `getResultStream()` 返回的音频轨保持可用，接入方可继续转发/推流。
>
> **渲染二选一**：不设置 `setResultStreamListener` 时，SDK 把结果流自动渲染到
> `videoContainer`；设置后**不再自动渲染**，由接入方通过回调拿到的 `MediaStream`
> 自己渲染或重推（TRTC 的自定义渲染与内置渲染互斥，原生端同理）。
> `getResultStream()` 仍可用，且每场会话只回调一次。

`profile` 推荐使用 `TCloudEffectVideoProfile`（三端同名类型），字段为 `width` / `height` /
`frameRate` / `bitrate`（kbps）；也兼容同名字段的普通对象。`profile` 非法时通过
`setOnErrorListener` 上报 `INVALID_REQUEST`，不会抛异常。未调用 `start()` 时采集失败留在
`IDLE`，可引导用户授权后重试；已 `start()` 时采集失败进入 `FAILED`。

`createExternalInput({ videoTrack, audioTrack })` 用于**不打开摄像头/麦克风**的场景，接入方喂自己的
轨（画布、屏幕共享、文件、自采集等）。`videoTrack` 必须是 `kind === 'video'` 且处于 live 状态的
`MediaStreamTrack`，`audioTrack` 可选。轨道为**借用**：SDK 不会停止您的原轨，会话期间请保证轨存活。

### 9.4 实时状态 `TCloudEffectRealtimeState`

`setOnStateChangeListener` 收到的是数值枚举，`TCloudEffectRealtimeStateName(state)` 转名字：

| 状态 | 数值 | 说明 |
|---|---|---|
| `IDLE` | `0` | 未开始 |
| `CAPTURING` | `1` | 已采集本地画面（预览） |
| `CONNECTING` | `2` | 进房、推流中 |
| `CREATING` | `3` | 特效任务创建中 |
| `LIVE` | `4` | 已开播、已订阅结果（**计费起点**） |
| `ENDING` | `5` | 正在停止 |
| `ENDED` | `6` | 已结束 |
| `FAILED` | `7` | 失败 |

### 9.5 错误码

SDK 实时链路在任务管理错误码（第 7 节）基础上，新增两个媒体相关错误码：

| 错误码 | 数值 | 说明 |
|---|---|---|
| `CAMERA_PERMISSION_DENIED` | `6` | 摄像头或麦克风权限被用户拒绝 |
| `MEDIA_ERROR` | `7` | 设备缺失、被占用或采集失败 |

### 9.6 示例

```js
import {
  TCloudEffectRealtime,
  TCloudEffectRealtimeOptions,
  TCloudEffectRtcInfo,
  TCloudEffectRealtimeState,
  TCloudEffectVideoProfile,
  TCloudEffectEditingType,
} from 'tcloud-effect-web'

const rt = TCloudEffectRealtime.createRealtimeClient(new TCloudEffectRealtimeOptions({
  rtcInfo: new TCloudEffectRtcInfo({
    appId,
    roomId,
    anchorId,
    effectUserId,
    userSigProvider: (userId) => sigCache.get(userId) ?? '',
  }),
  imageUrl,
  editingType: TCloudEffectEditingType.VIRTUAL_TRYON,
  videoContainer: '#stage',      // AI 结果渲染到这里
  cameraContainer: '#preview',   // 本地预览（可选）
  trtcSdk: TRTC,                 // 注入 TRTC 模块；省略则读 window.TRTC
}))

rt.setOnErrorListener((message, error) =>
  console.error('[realtime]', message, TCloudEffectErrorCodeName(error.code)))
rt.setOnStateChangeListener((state) => {
  if (state === TCloudEffectRealtimeState.LIVE) {
    // 已开播（计费起点），AI 结果已渲染到 videoContainer
  }
})

// 同步连写：采集完成后自动进房 → 推流 → 建任务 → 订阅
rt.createCameraInput(new TCloudEffectVideoProfile({
  width: 1280, height: 720, frameRate: 24, bitrate: 1600,
})).start()

// 结束
rt.stop()
```

---

## 10. 更新日志

| 日期 | 版本 | 说明 |
|---|---|---|
| 2026-12-30 | 1.6.0 | 新增 XX 模型 `editing_xx_2_2`（枚举值 `3`）：支持 `prompt` 与预设场景、只支持 1 张参考图、没有提示词增强；输出分辨率按采集画面方向转成 WxH 像素对（720p → `1280x720` / `720x1280`，1080p → `1920x1088` / `1088x1920`）；提示词长度上限调整为 4096 字符（4K）。；新增显式方向分辨率：`TCloudEffectResolution` 支持 `720x1280`（竖屏 720p）、`1280x720`（横屏 720p）、`1080x1920`（竖屏 1080p）、`1920x1080`（横屏 1080p）；`TCloudEffectClient` 与 `TCloudEffectRealtimeClient` 统一按显式值映射（VU 模型折叠为 `720p` / `1080p`，XX 模型发送对应像素对，1080 档对齐 `1088x1920` / `1920x1088`）；旧值 `P720` / `P1080` 已废弃但仍保持原有行为。|
| 2026-12-14 | 1.5.0 | 新增提示词编辑能力：`prompt`、`imageUrls`（0~2 张）、`enhancePrompt`、`model`、`resolution`；`prompt` 与 `editingType` 二选一；参考图只接受 http(s) URL（移除 `ssupload:`）；`updateEffect` 新增对象入参，且 `imageUrls` 不传表示清空参考图；SDK 默认模型调整为 `editing_vu_v2`（未设置 `model` 时生效，显式 `EDITING_VU_V1` 保持旧行为）。 |
| 2026-11-26 | 1.4.1 | 文档：新增「接入方式与两条链路」章节，明确控制面 / 实时链路的职责与交接点，补充方式 A / 方式 B 的接入时序图；未变更接口与行为。 |
| 2026-11-20 | 1.4.0 | 新增实时链路入口 `TCloudEffectRealtime`：SDK 内置 TRTC，输入摄像头 + 麦克风即可把 AI 处理后的视频 + 音频渲染到 `videoContainer`；结果音频默认不在本地播放（音量置 0，避免回声）；采集与启动均为同步返回 client、成功看状态、失败走错误回调；新增 `TCloudEffectVideoProfile` 与错误码 `CAMERA_PERMISSION_DENIED`、`MEDIA_ERROR`；**破坏性变更**：删除静态 `anchorUserSig` / `effectUserSig` 字段与 setter，改为必须通过 `userSigProvider` 提供短时签名；控制面信封鉴权改用 `effectUserId`（主播签名不再上行）；新增结果流监听 `setResultStreamListener`（视频/音频；设置后停止自动渲染） |
| 2026-11-17 | 1.3.0 | 诊断日志增强：任务日志统一带 TaskId 前缀，失败日志补充错误码与 RequestId；`setLogger` 现在能收到任务层的全部日志。 |
| 2026-11-10 | 1.2.0-beta | Beta 测试版：提供特效任务的创建、切换与结束，以及统一的状态、错误码与指令结果枚举。 |
| 2026-10-22 | 1.1.0 | 新增 `rtcInfo.userSigProvider`，支持 userSig 有效期短于单场时长时逐请求现取；错误码与第 7 节保持一致 |
| 2026-10-20 | 1.0.0 | 首次发布 |
