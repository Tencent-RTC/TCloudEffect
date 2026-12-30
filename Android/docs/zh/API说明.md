# 实时视频编辑 Android SDK · 接口文档

> **最近更新时间**：2026-12-30　　**SDK 版本**：1.6.0　　**适用**：Android（`minSdk 21`）

本文描述实时视频编辑 Android SDK 的对外接口、参数、返回值、状态与错误码。
接入流程与注意事项详见**集成文档**（`集成文档.md`）。

---

## 1. 接口概览

| 接口 / 对象 | 说明 |
|---|---|
| `TCloudEffectRealtime.createRealtimeClient(options)` | **SDK 实时链路**：输入摄像头 + 麦克风，AI 处理后的视频 + 音频渲染到 `videoContainer`（见第 10 节） |
| `TCloudEffect.createEffectClient(options)` | **接入已有 TRTC 房间**：只创建特效任务，RTC 由接入方自己接 |
| `client.start()` | 启动建流 |
| `client.updateEffect(options)` / `client.updateEffect(imageUrl, editingType)` | 切换编辑要求（提示词或特效类型）与参考图 |
| `client.stop()` | 发出结束请求并停止计费 |
| `TCloudEffectClient` 只读属性 | 查询任务标识与状态 |
| `client.setOnStateChangeListener` | 接收任务状态变化 |
| `client.setOnErrorListener` | 接收创建期与运行期的错误信息 |

---

## 2. 引入

```java
import com.tencent.cloudeffect.TCloudEffect;
import com.tencent.cloudeffect.TCloudEffectClient;
import com.tencent.cloudeffect.TCloudEffectEditingType;
import com.tencent.cloudeffect.TCloudEffectModel;
import com.tencent.cloudeffect.TCloudEffectResolution;
import com.tencent.cloudeffect.TCloudEffectModerationLevel;
import com.tencent.cloudeffect.TCloudEffectOptions;
import com.tencent.cloudeffect.TCloudEffectOnErrorListener;
import com.tencent.cloudeffect.TCloudEffectOnStateChangeListener;
import com.tencent.cloudeffect.TCloudEffectLogger;
import com.tencent.cloudeffect.TCloudEffectRtcInfo;
import com.tencent.cloudeffect.TCloudEffectUserSigProvider;
import com.tencent.cloudeffect.TCloudEffectError;
import com.tencent.cloudeffect.TCloudEffectErrorCode;
import com.tencent.cloudeffect.TCloudEffectTaskState;
import com.tencent.cloudeffect.TCloudEffectUpdateOptions;
import com.tencent.cloudeffect.TCloudEffectUpdateResult;
```

---

## 3. `TCloudEffect.createEffectClient(options)`

### 3.1 功能说明

创建一个特效任务，**同步返回未启动的客户端**（参数非法时返回 `null`，不触发监听器）。

接入顺序：

1. `client.setOnStateChangeListener(...)` / `client.setOnErrorListener(...)` / `client.setLogger(...)`（可选）
2. `client.start()`

以上方法见 4.1。

**任务开播（收到 `ACTIVE`）才开始计费**；失败统一通过 `setOnErrorListener` 上报。

**建流是异步的**：`start()` 之后，服务端仍需完成特效处理的初始化，期间任务状态为
`INITIALIZING`（`getValue()` 为 `initializing`），属正常现象，请勿重复调用创建接口。

### 3.2 请求参数

| 参数 | 类型 | 是否必填 | 说明 |
|---|---|---|---|
| `rtcInfo` | `TCloudEffectRtcInfo` | 是 | 房间与身份信息，见 3.3 |
| `prompt` | String | 与 `editingType` **二选一** | 目标效果的自然语言描述，非空、不超过 4096 字符，见 3.5 |
| `editingType` | `TCloudEffectEditingType` | 与 `prompt` **二选一** | 编辑场景，见 3.5；使用 `prompt` 时不设置（`null` 表示未设置） |
| `imageUrls` | `List<String>` | 否 | 参考图地址，VU V2 为 0~2 张、VU V1 与 XX 模型为 0~1 张，每张需为公网可访问的 `http(s)` 图片地址，单条不超过 2048 字符；与 `imageUrl` 互斥 |
| `imageUrl` | String | 否 | 旧版单张参考图；设置 `imageUrls` 时请不要再设置它 |
| `enhancePrompt` | Boolean | 否 | 是否启用提示词增强，默认由服务端决定（开启）；**只在 `prompt` 路径生效** |
| `model` | `TCloudEffectModel` | 否 | 后端模型，见 3.5.1；不设置时默认 `EDITING_VU_V2`；不能是旧版模型 |
| `resolution` | `TCloudEffectResolution` | 否 | 输出分辨率，见 3.5.2；不设置（`null`）由服务端决定（720p） |
| `moderationLevel` | `TCloudEffectModerationLevel` | 否 | 内容审核级别，见 3.6，默认 `STRICT` |
| `region` | `TCloudEffectRegion` | 否 | 服务区域，默认 `CN`；海外业务必须显式设 `GLOBAL` |

以上属性可通过无参构造 + 对应 setter（`setRtcInfo` / `setPrompt` / `setEditingType` /
`setImageUrls` / `setImageUrl` / `setEnhancePrompt` / `setModel` / `setResolution` /
`setModerationLevel` / `setRegion`）逐个设置，setter 返回 options 本身，支持链式调用。

> **互斥关系**：创建时必须且只能设置 `prompt` / `editingType` 中的一个；`imageUrl` 与
> `imageUrls` 不能同时设置。默认模型为 `EDITING_VU_V2`，可直接使用 `prompt`；仅显式指定 `EDITING_VU_V1` 时不支持 `prompt`。

**说明**：服务接入地址已内置在 SDK 中，无需配置；用 `region` 选择中国大陆或全球后端。
每次请求使用 `rtcInfo` 中的应用 ID、特效身份（复用 `effectUserId`）与对应的 userSig 进行鉴权。

**`region` 取值**

| 枚举 | 数值 | 说明 |
|---|---|---|
| `TCloudEffectRegion.CN` | `0` | 中国大陆（默认） |
| `TCloudEffectRegion.GLOBAL` | `1` | 全球 |

### 3.3 `TCloudEffectRtcInfo`

| 字段 | 类型 | 是否必填 | 说明 |
|---|---|---|---|
| `appId` | String | 是 | 实时音视频应用的 SDKAppID |
| `roomId` | String | 是 | 房间号，需为字符串 |
| `anchorId` | String | 是 | 主播身份，即推流使用的用户身份。服务端拉取该路流作为特效处理输入 |
| `effectUserId` | String | 是 | 特效画面在房间中的用户身份，由您自行指定，订阅该身份可获得特效画面 |
| `userSigProvider` | `TCloudEffectUserSigProvider` | 是 | userSig 的现取来源，见 3.4 |

**说明**：`roomId`、`anchorId`、`effectUserId` 仅支持字母、数字、下划线与连字符，
长度不超过 32 个字符。**SDK 不再接受静态 userSig 字段**：长有效期 bearer 凭证一旦
落在客户端配置里，泄漏即等于主播身份可被冒用；请统一通过 `userSigProvider` 提供短时签名。

> **注意**
> `anchorId` 与 `effectUserId` 应使用不同的身份值，且不可互换。若两者相同或互换，任务会
> 开播并开始计费，但约 15 秒内没有视频上行时后端会自动关闭会话，无法获取特效画面。

### 3.4 `TCloudEffectUserSigProvider`

```java
public interface TCloudEffectUserSigProvider {
    String getUserSig(String userId);
}
```

用于 userSig 由业务服务器签发、有效期通常短于一场直播的场景。该函数会在
**每个请求**发出前被调用一次，按入参 `userId` 区分身份：

- `effectUserId` —— 每个请求信封的鉴权身份，同时用于建流时的 `RtcInfo.Token`
- `anchorId` —— 仅 SDK 实时链路的本地 TRTC 进房使用；任务管理只用它做 `RtcInfo.SubUserId`

> **注意**
> - 实现必须线程安全 —— 它在 SDK 内部线程上被调用，**不是主线程**。
> - 返回值必须是非空字符串，否则该次请求以 `SIGNATURE_INVALID` 失败。
> - 必须返回**短有效期**签名（建议 5–10 分钟），并在本地缓存、过期前刷新；不要在回调里发网络请求。
> - **请勿等到收到 `SIGNATURE_INVALID` 再更换 userSig。** 过期后保活请求将发送失败，
>   服务端随即自动结束任务并停止计费，届时只能重新创建任务。

```java
private final Map<String, String> sigCache = new ConcurrentHashMap<>();

rtc.setUserSigProvider(sigCache::get);
```

### 3.5 编辑要求：`prompt` 与 `editingType` 二选一

创建时必须且只能提供一种编辑要求；修改时最多提供一种，两者都不传表示沿用上一次生效的编辑要求。

- `prompt`：自然语言描述，由您完整描述目标效果；
- `editingType`：选择预设场景，由服务端按场景套用内置提示词。

创建时两者同时设置或同时不设置，`TCloudEffect.createEffectClient` 会同步返回 `null`。

**`editingType` 取值**

| 枚举成员 | 数值 | 说明 |
|---|---|---|
| `TCloudEffectEditingType.STYLE_TRANSFER` | `1` | 风格渲染 |
| `TCloudEffectEditingType.VIRTUAL_TRYON` | `2` | 虚拟换衣 |
| `TCloudEffectEditingType.SUBJECT_REPLACEMENT` | `3` | 角色替换 |
| `TCloudEffectEditingType.BACKGROUND_REPLACEMENT` | `4` | 背景替换 |

> 枚举中没有 `UNSPECIFIED`。不设置 `editingType`（`null`）时：创建表示改用 `prompt`；
> `updateEffect` 表示沿用当前。

**`prompt` 规则**

- 非空字符串，最长 4096 字符；
- 默认模型为 `EDITING_VU_V2`，支持 `prompt`；仅显式设置 `EDITING_VU_V1` 时在本地拒绝（见 3.5.1）；
- `enhancePrompt` 只在 `prompt` 路径生效；使用 `editingType` 时由服务端按场景决定是否增强。

### 3.5.1 `model` 取值

默认为 VU V2；也可显式指定模型；使用 `editingType` 时可不设置。

| 枚举成员 | 数值 | 协议值 | 说明 |
|---|---|---|---|
| `TCloudEffectModel.EDITING_VU_V1` | `1` | `editing_vu_v1` | 旧版模型，不支持 `prompt` |
| `TCloudEffectModel.EDITING_VU_V2` | `2` | `editing_vu_v2` | 支持 `prompt` |
| `TCloudEffectModel.EDITING_XX_2_2` | `3` | `editing_xx_2_2` | XX 模型，支持 `prompt`，只支持 1 张参考图 |

> 不设置 `model`（`null`）时，SDK 默认使用 `EDITING_VU_V2`，请求中发送 `Model=editing_vu_v2`；
> 只有显式设置 `EDITING_VU_V1` 时才不支持 `prompt`（本地拒绝）。后续新增的模型同样支持 `prompt`。
>
> ⚠️ 显式设置 `EDITING_VU_V1` 时只支持 **1 张**参考图；`EDITING_VU_V2` 支持 **0~2 张**；
> `EDITING_XX_2_2` 只支持 **1 张**参考图。
>
> XX 模型走同一套交互流程（同样的状态回调、保活与结束方式）；
> 区别只在参考图数量与输出分辨率口径。**XX 模型没有提示词增强能力**：这些模型下
> 即使设置 `enhancePrompt`（含 `updateEffect`），SDK 也不会发送增强字段。
>
> VU V1 的 `updateEffect` 只支持 1 张参考图，且不支持 `prompt`（本地拒绝）；VU V1 下修改接口不支持清空参考图。

### 3.5.2 `resolution` 取值

| 枚举成员 | 数值 | 协议值 | 说明 |
|---|---|---|---|
| `TCloudEffectResolution.R720_1280` | `3` | `720x1280` | 竖屏 720p |
| `TCloudEffectResolution.R1280_720` | `4` | `1280x720` | 横屏 720p |
| `TCloudEffectResolution.R1080_1920` | `5` | `1080x1920` | 竖屏 1080p |
| `TCloudEffectResolution.R1920_1080` | `6` | `1920x1080` | 横屏 1080p |
| `TCloudEffectResolution.P720`（已废弃） | `1` | `720p` | 兼容旧值 |
| `TCloudEffectResolution.P1080`（已废弃） | `2` | `1080p` | 兼容旧值 |

> 不设置 `resolution`（`null`）表示不发送该字段，由服务端决定（默认 720p）。
>
> 新值在 `TCloudEffect` 与 `TCloudEffectRealtime` 上映射一致：VU 模型折叠为 `720p` / `1080p`；
> XX 模型 `720x1280` / `1280x720` 原样发送，`1080x1920` → `1088x1920`、`1920x1080` → `1920x1088`。
> 旧值 `P720` / `P1080` 已废弃但保持原有行为：Realtime 按采集画面方向转像素对，控制面按横屏处理。

### 3.6 `moderationLevel` 取值

| 枚举成员 | 数值 | 说明 |
|---|---|---|
| `TCloudEffectModerationLevel.STRICT` | `0` | 严格审核（默认） |
| `TCloudEffectModerationLevel.OFF` | `1` | 关闭审核 |

**说明**：`OFF` 可能被服务端调整为 `STRICT`，实际生效的审核策略以服务端为准。

### 3.7 示例

```java
TCloudEffectRtcInfo rtc = new TCloudEffectRtcInfo(
        "1400000000", "room_123", "push_room_123", "ai_room_123_a1b2",
        userId -> sigCache.getOrDefault(userId, ""));

// 方式一：自然语言提示词（推荐）
TCloudEffectOptions options = new TCloudEffectOptions()
        .setRtcInfo(rtc)
        .setPrompt("将画面背景变为雪山，保留人物动作")
        .setModel(TCloudEffectModel.EDITING_VU_V2)   // 默认为 VU V2；也可显式指定
        .setImageUrls(Collections.singletonList("https://example.com/ref-1.png")) // 选填，0~2 张
        .setEnhancePrompt(true)                       // 选填
        .setResolution(TCloudEffectResolution.R1080_1920) // 选填
        .setModerationLevel(TCloudEffectModerationLevel.STRICT);

// 方式二：预设场景（旧调用方式仍然兼容）
TCloudEffectOptions legacyOptions = new TCloudEffectOptions(
        rtc, "https://example.com/ref.png",
        TCloudEffectEditingType.VIRTUAL_TRYON, TCloudEffectModerationLevel.STRICT);

// create 只装配；先挂监听/日志，再 start
TCloudEffectClient client = TCloudEffect.createEffectClient(options);
client.setOnStateChangeListener(state -> {
    if (state == TCloudEffectTaskState.ACTIVE) { /* 已开播 = 计费起点 */ }
});
client.setOnErrorListener((message, error) -> Log.e("effect", message + " " + error.getCode()));
client.start();
```

---

## 4. `TCloudEffectClient` 对象

### 4.1 监听、日志与启动

监听器与日志通过客户端对象设置，设置完成后再调用 `start()`：

| 方法 | 说明 |
|---|---|
| `setOnStateChangeListener(TCloudEffectOnStateChangeListener)` | 状态监听；收到 `ACTIVE` 即已开播并开始计费。需在 `start()` 之前设置 |
| `setOnErrorListener(TCloudEffectOnErrorListener)` | 创建期与运行期的错误均通过该回调上报。需在 `start()` 之前设置 |
| `setLogger(TCloudEffectLogger)` | 诊断日志。需在 `start()` 之前设置 |
| `start()` | 启动建流；重复调用无副作用 |

> 日志是一行纯文本。任务创建成功后，每条日志以 `[taskId=<任务号>]` 开头，便于把一次任务的建流、查询、保活、指令串起来，并与服务端日志对齐；建流之前（例如参数提示）不带前缀。

### 4.2 只读属性

| 方法 | 类型 | 说明 |
|---|---|---|
| `getTaskId()` | String | 任务标识，为不透明字符串，仅用于透传与问题定位 |
| `getEffectUserId()` | String | 特效画面在房间中的用户身份，订阅该身份可获得特效画面 |
| `getRemainingSeconds()` | long | 任务剩余时长（秒）。任务开播前为 `0`，不代表无时长限制 |

> 当前状态与错误通过 `setOnStateChangeListener` / `setOnErrorListener` 回调获取。
> 如需在界面展示，请在回调中保存最新一份。

### 4.3 `updateEffect(options)` / `updateEffect(imageUrl, editingType)`

修改编辑效果 / 参考图。

**对象形式（推荐）**

```java
TCloudEffectUpdateOptions opts = new TCloudEffectUpdateOptions()
        .setPrompt("为画面增加赛博朋克霓虹光效，保留人物动作")
        .setImageUrls(Collections.singletonList("https://example.com/ref-2.png"))
        .setEnhancePrompt(true);
client.updateEffect(opts);
```

| 字段 | 类型 | 是否必填 | 说明 |
|---|---|---|---|
| `prompt` | String | 与 `editingType` 二选一 | 新的完整编辑要求，非空、不超过 4096 字符 |
| `editingType` | `TCloudEffectEditingType` | 与 `prompt` 二选一 | 新的预设场景，取值同 3.5 |
| `imageUrls` | `List<String>` | 否 | 新的参考图，最多 2 张。**传 `null`（不传）= 不发送该字段，服务端清空参考图**；传 `[]` 同样表示清空；传数组则替换 |
| `enhancePrompt` | Boolean | 否 | 仅 `prompt` 路径生效 |

规则：

- `prompt` 与 `editingType` 至多设置一个；
- 两者都不传时，沿用上一次生效的编辑要求（兼容旧调用）；
- `imageUrls` 传 `null` 表示**清空参考图**，与旧版“不传则保持当前图”不同，请注意；
- 修改接口不传 `model`，模型由创建任务时确定。

**位置参数形式（兼容旧调用）**

```java
client.updateEffect(imageUrl, editingType)
```

| 参数 | 类型 | 是否必填 | 说明 |
|---|---|---|---|
| `imageUrl` | String | 否 | 新的单张参考图；传 `null` 或空串则不发送参考图（服务端清空） |
| `editingType` | `TCloudEffectEditingType` | 否 | 新的预设场景；不传或传 `null` 则沿用当前值 |

**返回值**

| 返回值 | 说明 |
|---|---|
| `ACCEPTED` | 请求已发出，不代表已生效 |
| `NOT_READY` | 任务当前不在 `ACTIVE` 状态，请排队重试 |
| `REJECTED` | 本地校验未通过（编辑要求或参考图不合法） |
| `RELEASED` | 任务已结束或处于终态 |

> **注意**
> `ACCEPTED` 仅表示请求已受理；切换结果不另行回调，失败通过 `setOnErrorListener` 上报。
> 请勿因未收到回执而重发，以免重复触发切换。切换是否生效以**画面变化**为准。

```java
TCloudEffectUpdateResult result = client.updateEffect(
        new TCloudEffectUpdateOptions().setImageUrls(
                Collections.singletonList("https://example.com/ref2.png")));
if (result == TCloudEffectUpdateResult.NOT_READY) {
    // 任务尚未开播或已结束，请稍后重试
}
```

### 4.4 `stop()`

结束特效任务并停止计费。该接口可重复调用，无返回值；结束以
`setOnStateChangeListener` 收到 `ENDED` 为准。

```java
client.stop();
```

**说明**：`stop()` 调用后立即返回，表示结束请求已发出。若请求未能送达，服务端会在心跳
超时后自动结束任务并停止计费。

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
需要日志里的状态名时，可用 `state.getValue()` 转换。

---

## 6. 错误回调 `setOnErrorListener`

创建期与运行期的错误统一通过该回调上报。回调在主线程执行。

```java
client.setOnErrorListener((message, error) -> {
    Log.e("effect", message + " " + error.getCode() + " retryable=" + error.isRetryable());
});
```

| 参数 | 类型 | 说明 |
|---|---|---|
| `message` | String | 错误描述，可直接写入日志 |
| `error.getCode()` | `TCloudEffectErrorCode` | 错误码，见第 7 节 |
| `error.isRetryable()` | boolean | 是否建议重试 |
| `error.getDetail()` | String | 原始错误信息，仅用于问题定位，不建议展示给终端用户 |

**说明**：切换特效失败与任务异常结束均为异步发生，同样通过该回调上报。

---

**`TCloudEffectError` 与 `TCloudEffectErrorCode` 的关系**：`TCloudEffectError` 是**错误对象**，
作为 `setOnErrorListener` 的第二个参数传入；`TCloudEffectErrorCode` 是**错误码枚举**，
通过 `error.getCode()` 获取，用于判断具体原因。

## 7. 错误码

| 错误码 | 说明 | 建议处理 |
|---|---|---|
| `INVALID_REQUEST` | 请求参数不合法，如必填项缺失、格式错误、`editingType` 不支持、参考图地址不合法 | 检查参数后重试；无需重试相同请求 |
| `SIGNATURE_INVALID` | 鉴权失败：userSig 无效、已过期，或请求时间戳与服务端偏差过大 | 检查 `userSigProvider` 是否为**主播身份**返回了有效签名、是否为空；必要时核对设备时钟 |
| `CONCURRENCY_LIMIT` | 并发任务数超出限制 | 结束部分任务后重试 |
| `SESSION_NOT_FOUND` | 任务不存在，可能已结束或被回收 | 重新创建任务 |
| `RESOURCE_UNAVAILABLE` | 特效资源暂时不可用；或任务在开播前就已结束 | 可稍后重试 / 重新创建 |
| `SERVICE_UNAVAILABLE` | 服务暂时不可用，未识别的错误均归于此错误码 | 可稍后重试 |

**说明**：当前版本可能产生的错误码为下表所列；未识别的错误统一返回 `SERVICE_UNAVAILABLE`。

---

## 8. 枚举与常量

| 类型 | 说明 |
|---|---|
| `TCloudEffectUpdateResult` | `updateEffect` 返回值枚举（数值；`getCode()`） |
| `TCloudEffectUpdateOptions` | `updateEffect` 对象形式入参（`prompt` / `imageUrls` / `enhancePrompt` / `editingType`），见 4.3 |
| `TCloudEffectErrorCode` | 错误码枚举（数值；`getCode()`） |
| `TCloudEffectTaskState` | 客户端任务状态枚举（数值；`getCode()` / `getValue()`） |
| `TCloudEffectEditingType` | 编辑场景枚举（数值；`getCode()` / `getValue()`） |
| `TCloudEffectModel` | 后端模型枚举（数值；`getCode()` / `getValue()`），见 3.5.1 |
| `TCloudEffectResolution` | 输出分辨率枚举（数值；`getCode()` / `getValue()`），见 3.5.2 |
| `TCloudEffectModerationLevel` | 内容审核级别枚举（数值；`getCode()` / `getValue()`） |
| `TCloudEffectRegion` | 服务区域枚举（数值；`getCode()` / `getValue()`） |
| `TCloudEffectError` | 错误对象（继承 `Exception`），带 `getCode()` / `getDetail()` / `isRetryable()` |
| `TCloudEffectOnErrorListener` / `TCloudEffectOnStateChangeListener` / `TCloudEffectLogger` / `TCloudEffectUserSigProvider` | 公开回调接口 |
| `TCloudEffectTaskStateName` / `TCloudEffectEditingTypeName` / `TCloudEffectModelName` / `TCloudEffectResolutionName` / `TCloudEffectModerationLevelName` / `TCloudEffectRegionName` / `TCloudEffectUpdateResultName` / `TCloudEffectErrorCodeName` | 枚举 → 名字的工具类（`of(...)`） |

---

## 10. SDK 实时链路 `TCloudEffectRealtime.createRealtimeClient(options)`

### 10.1 功能说明

SDK 实时链路是 SDK 提供的**高层入口**：您输入摄像头 + 麦克风，SDK 在内部完成进房、推流、
创建特效任务、订阅特效画面，并把 AI 处理后的**视频 + 音频**渲染到您提供的容器。
接入方无需直接对接 TRTC。

SDK 实时链路在内部**复用任务管理**（第 3~7 节的 `TCloudEffect.createEffectClient`），两者共享同一套
房间身份与参考图概念；区别只在于 SDK 实时链路把音视频链路也收进了 SDK。

### 10.2 `TCloudEffectRealtimeOptions`

| 方法 | 说明 |
|---|---|
| `setRtcInfo(rtcInfo)` | 房间与身份信息（`TCloudEffectRtcInfo` 实例），见 3.3 |
| `setPrompt(prompt)` | 提示词，与 `setEditingType` 二选一，见 3.5 |
| `setEditingType(type)` | 预设场景，与 `setPrompt` 二选一，见 3.5 |
| `setImageUrls(urls)` | 参考图数组（0~2 张） |
| `setImageUrl(url)` | 旧版单张参考图 |
| `setEnhancePrompt(enabled)` | 提示词增强（仅 `prompt` 路径生效） |
| `setModel(model)` | 后端模型；默认为 VU V2；也可显式指定，见 3.5.1 |
| `setResolution(resolution)` | 输出分辨率，见 3.5.2 |
| `setModerationLevel(level)` | 审核级别，见 3.6 |
| `setRegion(region)` | 服务区域，见 3.2 |
| `setContext(Context)` | **Android Context**（供内置 TRTC 引擎使用）；外部输入且不使用渲染容器时设置 |
| `setVideoContainer(ViewGroup)` | **AI 结果渲染容器**（与 Web 的 `videoContainer`、iOS 的 `UIView` 同义） |
| `setCameraContainer(ViewGroup)` | 本地摄像头预览容器；可选 |

> ⚠️ Android 需要一个 `Context`：优先使用 `setContext(context)` 显式传入；未设置时从
> `videoContainer` / `cameraContainer` 上取。两者都没有时，采集会以 `INVALID_REQUEST` 失败。
> 仅使用外部输入（`createExternalInput`）且不需要渲染容器时，请调用 `setContext(context)`。

### 10.3 `TCloudEffectRealtimeClient` 对象

> **同步返回、状态驱动**：`createCameraInput` / `start` 都**同步返回 client**，
> 成功看 `setOnStateChangeListener`（`CAPTURING` / `LIVE`），失败只走 `setOnErrorListener`。
> `createCameraInput(profile).start()` 允许连写（`start` 会等采集完成）。
> 非法 `profile`、未采集就 `start`、重复 `start` 等误用同样走 `onError(INVALID_REQUEST)`，不抛异常。

| 方法 | 说明 |
|---|---|
| `createCameraInput(TCloudEffectVideoProfile)` | 采集摄像头 + 麦克风并预览到 `cameraContainer`；成功 → `CAPTURING`，失败 → `onError` |
| `createExternalInput(profile[, withAudio])` | 用宿主推送的帧替代摄像头 / 麦克风；返回句柄，首帧到达后进入 `CAPTURING` |
| `setResultStreamListener(listener)` | 结果流逐帧回调；**设置后 SDK 停止把结果渲染到 `videoContainer`** |
| `start()` | 进房 → 推流 → 创建任务 → 订阅；同步返回 client，`LIVE` 由状态通知 |
| `stop()` | 结束链路并停止计费（幂等） |
| `updateEffect(options)` / `updateEffect(imageUrl, editingType)` | 切换编辑要求与参考图；任务未建时返回 `NOT_READY`，见 4.3 |
| `setOnStateChangeListener(TCloudEffectRealtimeOnStateChangeListener)` | 接收实时状态变化，见 10.4 |
| `setOnErrorListener(TCloudEffectOnErrorListener)` | 唯一错误通道，见第 6 节 |
| `setLogger(TCloudEffectLogger)` | 设置诊断日志 |
| `getState()` | 当前实时状态（数值枚举快照） |
| `getEffectUserId()` | 特效画面在房间中的身份（调试用） |
| `getTaskId()` / `getRemainingSeconds()` | 任务标识与剩余秒数（任务未建时为空串 / `0`） |

`TCloudEffectVideoProfile` 的字段为 `width` / `height` / `frameRate` / `bitrate`（kbps）。
⚠️ TRTC 只接受固定的分辨率档位，SDK 会按 `width` / `height` 映射到最接近的档位；
`frameRate` 与 `bitrate` 原样生效。

> ⚠️ `width` / `height` 决定**编码方向**：竖屏直播传 `720×1280`（width < height），横屏传 `1280×720`。
> 本地预览由 TRTC 按设备方向旋转，可能看起来仍是竖屏，但上游/AI 收到的是编码方向；出现「本地竖屏、特效横屏」时先检查这里。


#### 外部输入（自定义采集）

`createExternalInput` 用宿主自己产生的帧替代摄像头 / 麦克风：

```java
TCloudEffectExternalInput input =
        rt.createExternalInput(new TCloudEffectVideoProfile(640, 360, 24, 800), false);
input.pushVideoFrame(new TCloudEffectVideoFrame(
        nv21Buffer, 640, 360, TCloudEffectVideoFrame.PixelFormat.NV21, timestampMs));
rt.start();
```

| 类型 / 方法 | 说明 |
|---|---|
| `createExternalInput(profile)` | 仅视频；不申请摄像头或麦克风权限 |
| `createExternalInput(profile, withAudio)` | `withAudio=true` 时才启用自定义音频并检查麦克风权限 |
| `TCloudEffectVideoFrame` | 支持 `I420` / `NV21` / `RGBA`；缓冲区在 `pushVideoFrame` 返回前必须保持有效 |
| `TCloudEffectAudioFrame` | 16-bit little-endian PCM，1 / 2 声道 |
| `pushVideoFrame` / `pushAudioFrame` | 按目标帧率持续推送；`stop()` 后静默丢弃 |

- **首帧决定就绪**：第一帧视频到达后才进入 `CAPTURING`；10 秒内没有首帧 → `MEDIA_ERROR`
- **不自动预览**：TRTC 不会把自定义帧渲染到 `cameraContainer`，需要本地预览时由宿主自己渲染
- 音频帧只在 `withAudio=true` 时转发；视频帧格式不支持时会被丢弃并记录日志

> 状态监听请使用 **`TCloudEffectRealtimeOnStateChangeListener`**（参数是
> `TCloudEffectRealtimeState`），不要复用任务管理的 `TCloudEffectOnStateChangeListener`。

#### 结果流（Result Stream）

```java
rt.setResultStreamListener(new TCloudEffectResultStreamListener() {
    @Override public void onVideoFrame(TCloudEffectVideoFrame frame) { /* 渲染 / 重推 */ }
    @Override public void onAudioFrame(TCloudEffectAudioFrame frame) { /* 渲染 / 重推 */ }
});
```

- **设置后停止自动渲染**：TRTC 的自定义渲染与内置渲染互斥，结果不再挂到 `videoContainer`；
  需要预览时用回调帧自己渲染。设置为 `null` 可恢复自动渲染。
- **帧是借用的**：回调返回后失效；异步使用必须先拷贝。
- 回调运行在 TRTC 内部线程，不是主线程；不要在回调里做耗时操作。
- 视频帧格式为 `I420`；音频帧为 PCM，`sampleRate` / `channels` 以回调参数为准。
- 只回调 `effectUserId` 这一路结果流。

### 10.4 实时状态 `TCloudEffectRealtimeState`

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

### 10.5 权限与容器

- **权限由宿主申请**：摄像头模式需要 `CAMERA` + `RECORD_AUDIO`，缺失时通过
  `onError(CAMERA_PERMISSION_DENIED)` 上报。外部输入模式不要求摄像头权限；
  `withAudio=false` 时也不要求麦克风权限。
- 摄像头模式下，本地预览与结果画面都由 SDK 渲染到您提供的 `ViewGroup`；
  **外部输入不会自动渲染本地预览**，需要时由宿主自己渲染外部源。
- 外部输入且不需要任何容器时，使用 `setContext(context)` 提供 Android `Context`。
- **结果音频默认不在本地播放**：订阅后 SDK 把远端音量置 0，避免主播听到自己延迟后的声音（回声）。
  采集与推流不受影响；SDK 不提供开关。

### 10.6 示例

```java
TCloudEffectRealtimeOptions options = new TCloudEffectRealtimeOptions()
        .setRtcInfo(new TCloudEffectRtcInfo()
                .setAppId(appId).setRoomId(roomId)
                .setAnchorId(anchorId)
                .setEffectUserId(effectUserId)
                .setUserSigProvider(userId -> sigCache.getOrDefault(userId, "")))
        .setImageUrl(imageUrl)
        .setEditingType(TCloudEffectEditingType.VIRTUAL_TRYON)
        .setVideoContainer(resultView)     // AI 结果渲染到这里
        .setCameraContainer(previewView); // 本地预览（可选）

TCloudEffectRealtimeClient rt = TCloudEffectRealtime.createRealtimeClient(options);
rt.setOnErrorListener((message, error) -> Log.e("effect", message + " " + error.getCode()));
rt.setOnStateChangeListener(state -> {
    if (state == TCloudEffectRealtimeState.LIVE) { /* 已开播（计费起点） */ }
});

rt.createCameraInput(new TCloudEffectVideoProfile(1280, 720, 24, 1600)).start();
```

---

## 11. 更新日志

| 日期 | 版本 | 说明 |
|---|---|---|
| 2026-12-30 | 1.6.0 | 新增 XX 模型 `editing_xx_2_2`（枚举值 `3`）：支持 `prompt` 与预设场景、只支持 1 张参考图、没有提示词增强；输出分辨率按采集画面方向转成 WxH 像素对（720p → `1280x720` / `720x1280`，1080p → `1920x1088` / `1088x1920`）；提示词长度上限调整为 4096 字符（4K）。；新增显式方向分辨率：`TCloudEffectResolution` 支持 `720x1280`（竖屏 720p）、`1280x720`（横屏 720p）、`1080x1920`（竖屏 1080p）、`1920x1080`（横屏 1080p）；`TCloudEffectClient` 与 `TCloudEffectRealtimeClient` 统一按显式值映射（VU 模型折叠为 `720p` / `1080p`，XX 模型发送对应像素对，1080 档对齐 `1088x1920` / `1920x1088`）；旧值 `P720` / `P1080` 已废弃但仍保持原有行为。|
| 2026-12-14 | 1.5.0 | 新增提示词编辑能力：`prompt`、`imageUrls`（0~2 张）、`enhancePrompt`、`model`、`resolution`；`prompt` 与 `editingType` 二选一；参考图只接受 http(s) URL（移除 `ssupload:`）；`updateEffect` 新增对象入参，且 `imageUrls` 不传表示清空参考图；移除 `TCloudEffectEditingType.UNSPECIFIED`（未设置用 `null` 表示）；SDK 默认模型调整为 `editing_vu_v2`（未设置 `model` 时生效，显式 `EDITING_VU_V1` 保持旧行为）；实时链路默认使用 TRTC 子实例（`useSubCloud`，默认 `true`），不占用宿主 TRTC 主实例。 |
| 2026-11-26 | 1.4.1 | 文档：新增「接入方式与两条链路」章节，明确控制面 / 实时链路的职责与交接点，补充方式 A / 方式 B 的接入时序图；未变更接口与行为。 |
| 2026-11-20 | 1.4.0 | 新增实时链路入口 `TCloudEffectRealtime`：SDK 内置 TRTC，输入摄像头 + 麦克风即可把 AI 处理后的视频 + 音频渲染到 `videoContainer`；结果音频默认不在本地播放（音量置 0，避免回声）；新增 `TCloudEffectVideoProfile`、`TCloudEffectRealtimeState` 与错误码 `CAMERA_PERMISSION_DENIED`、`MEDIA_ERROR`；**破坏性变更**：删除静态 `anchorUserSig` / `effectUserSig` 字段与 setter，改为必须通过 `userSigProvider` 提供短时签名；控制面信封鉴权改用 `effectUserId`（主播签名不再上行）；新增 Android / iOS 外部输入 `createExternalInput`（自定义采集）。；新增结果流监听 `setResultStreamListener`（视频/音频；设置后停止自动渲染） |
| 2026-11-17 | 1.3.0 | 诊断日志增强：任务日志统一带 TaskId 前缀，失败日志补充错误码与 RequestId；`setLogger` 现在能收到任务层的全部日志。 |
| 2026-11-10 | 1.2.0-beta | Beta 测试版：提供特效任务的创建、切换与结束，以及统一的状态、错误码与指令结果枚举。 |
| 2026-10-22 | 1.0.0 | 首次发布 |
