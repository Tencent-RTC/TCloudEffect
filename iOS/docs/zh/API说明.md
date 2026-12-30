# 实时视频编辑 iOS SDK · 接口文档

> **最近更新时间**：2026-12-30　　**SDK 版本**：1.6.0　　**适用**：iOS 12.0 及以上

本文描述实时视频编辑 iOS SDK 的对外接口、参数、返回值、状态与错误码。
接入流程与注意事项详见**集成文档**（`集成文档.md`）。

---

## 1. 接口概览

| 接口 / 对象 | 说明 |
|---|---|
| `+[TCloudEffectRealtime createRealtimeClient:]` | **内置链路接入**：输入摄像头 + 麦克风，AI 处理后的视频 + 音频渲染到 `videoContainer`（见第 10 节） |
| `+[TCloudEffect createEffectClient:]` | **自建链路接入**：只创建特效任务，RTC 由接入方自己接 |
| `-[TCloudEffectClient start]` | 启动建流 |
| `-[TCloudEffectClient updateEffectWithOptions:]` | 切换编辑要求与参考图（对象形式，推荐） |
| `-[TCloudEffectClient updateEffect:editingType:]` | 切换参考图与编辑场景（旧版位置参数形式） |
| `-[TCloudEffectClient stop]` | 发出结束请求并停止计费 |
| `TCloudEffectClient` 只读属性 | 查询任务标识、状态与计费信息 |
| `client.onStateChangeListener` | 接收任务状态变化 |
| `client.onErrorListener` | 接收创建期与运行期的错误信息 |

---

## 2. 引入

```objc
#import <TCloudEffect/TCloudEffect.h>
```

该头文件包含全部对外类型：`TCloudEffect`、`TCloudEffectClient`、`TCloudEffectOptions`、
`TCloudEffectRtcInfo`、`TCloudEffectError` 与枚举定义。

---

## 3. `+[TCloudEffect createEffectClient:]`

### 3.1 功能说明

创建一个特效任务，**同步返回未启动的客户端**（参数非法时返回 `nil`，不触发监听器）。

接入顺序：

1. `[client setOnStateChangeListener:...]` / `[client setOnErrorListener:...]` / `[client setLogger:...]`（可选）
2. `[client start]`

以上方法见 4.1。

**任务开播（`TCloudEffectTaskStateActive`）才开始计费**；失败统一通过
`setOnErrorListener:` 上报。

**建流是异步的**：`start` 之后，服务端仍需完成特效处理的初始化，期间任务状态为
`TCloudEffectTaskStateInitializing`，属正常现象，请勿重复调用创建接口。

### 3.2 请求参数

| 参数 | 类型 | 是否必填 | 说明 |
|---|---|---|---|
| `rtcInfo` | `TCloudEffectRtcInfo` | 是 | 房间与身份信息，见 3.3 |
| `prompt` | NSString | 与 `editingType` **二选一** | 目标效果的自然语言描述，非空、不超过 4096 字符，见 3.5.3 |
| `editingType` | `TCloudEffectEditingType` | 与 `prompt` **二选一** | 编辑场景，见 3.5；使用 `prompt` 时不设置 |
| `imageUrls` | NSArray<NSString *> | 否 | 参考图地址，VU V2 最多 2 张，VU V1 与 XX 模型（`editing_xx_2_2`）最多 1 张；每张需为公网可访问的 `http(s)` 图片地址且不超过 2048 字符；仅支持 http(s)，不接受 `ssupload:` / base64 / blob / file；与 `imageUrl` 互斥 |
| `imageUrl` | NSString | 否 | 旧版单张参考图；设置 `imageUrls` 时请不要再设置 |
| `enhancePrompt` | NSNumber * | 否 | 是否启用提示词增强；`nil` = 不设置，由服务端决定（开启）；**只在 `prompt` 路径生效**，且 `editing_xx_2_2` 不提供提示词增强（设置时忽略不发送） |
| `model` | `TCloudEffectModel` | 否 | 后端模型，见 3.5.1；未设置时默认使用 `TCloudEffectModelEditingVuV2`；仅显式设置 `TCloudEffectModelEditingVuV1` 时不支持 `prompt` |
| `resolution` | `TCloudEffectResolution` | 否 | 输出分辨率，见 3.5.2；不调用 `setResolution:` 表示不发送（`getResolution` 返回 `NSNumber *`，`nil` = 未设置），由服务端决定（720p） |
| `moderationLevel` | `TCloudEffectModerationLevel` | 否 | 内容审核级别，见 3.6，默认 `TCloudEffectModerationLevelStrict` |
| `region` | `TCloudEffectRegion` | 否 | 服务区域，默认 `TCloudEffectRegionCN`；海外业务必须显式设 `TCloudEffectRegionGlobal` |
| `callbackQueue` | dispatch_queue_t | 否 | 回调队列，默认主队列 |

以上字段也可通过同名 fluent 方法（`setRtcInfo:` / `setPrompt:` / `setEditingType:` /
`setImageUrls:` / `setImageUrl:` / `setEnhancePrompt:` / `setModel:` / `setResolution:` /
`setModerationLevel:` / `setRegion:`）逐个设置；fluent 方法返回 options 本身，支持链式调用。

> **互斥关系**：`prompt` 与 `editingType` 必须且只能设置一个；`imageUrl` 与 `imageUrls` 不能同时设置。
> 默认模型为 `TCloudEffectModelEditingVuV2`，可直接使用 `prompt`；仅显式指定 `TCloudEffectModelEditingVuV1` 时不支持 `prompt`。

**说明**：服务接入地址已内置在 SDK 中，无需配置；用 `region` 选择中国大陆或全球后端。
每次请求使用 `rtcInfo` 中的应用 ID、特效身份（复用 `effectUserId`）与对应的 userSig 进行鉴权。

**`region` 取值**

| 枚举 | 数值 | 说明 |
|---|---|---|
| `TCloudEffectRegionCN` | `0` | 中国大陆（默认） |
| `TCloudEffectRegionGlobal` | `1` | 全球 |

### 3.3 `TCloudEffectRtcInfo`

| 属性 | 类型 | 是否必填 | 说明 |
|---|---|---|---|
| `appId` | NSString | 是 | 实时音视频应用的 SDKAppID |
| `roomId` | NSString | 是 | 房间号，需为字符串 |
| `anchorId` | NSString | 是 | 主播身份，即推流使用的用户身份。服务端拉取该路流作为特效处理输入 |
| `effectUserId` | NSString | 是 | 特效画面在房间中的用户身份，由您自行指定，订阅该身份可获得特效画面 |
| `userSigProvider` | `TCloudEffectUserSigProvider` | 是 | userSig 的现取来源，见 3.4 |

**说明**：`roomId`、`anchorId`、`effectUserId` 仅支持字母、数字、下划线与连字符，
长度不超过 32 个字符。**SDK 不再接受静态 userSig 属性**：长有效期 bearer 凭证一旦
落在客户端配置里，泄漏即等于主播身份可被冒用；请统一通过 `userSigProvider` 提供短时签名。

> **注意**
> `anchorId` 与 `effectUserId` 必须使用不同的身份值：两者相同时，`createEffectClient` 会
> 返回 `nil`（创建失败，不建任务、不计费）。两者也不可互换：互换不会被创建期拦截，但任务
> 开播并开始计费后，若约 15 秒内没有视频上行，后端会自动关闭会话，无法获取特效画面。

### 3.4 `TCloudEffectUserSigProvider`

```objc
typedef NSString * _Nonnull (^TCloudEffectUserSigProvider)(NSString *userId);
```

用于 userSig 由业务服务器签发、有效期通常短于一场直播的场景。该 block 会在
**每个请求**发出前被调用一次，按入参 `userId` 区分身份：

- `effectUserId` —— 每个请求信封的鉴权身份，同时用于建流时的 `RtcInfo.Token`
- `anchorId` —— 仅内置链路的本地 TRTC 进房使用；任务管理只用它做 `RtcInfo.SubUserId`

> **注意**
> - 该 block 在 SDK 内部的串行队列上被调用，**不是主线程**，需线程安全且不阻塞。
> - 返回值必须是非空字符串，否则该次请求以 `SIGNATURE_INVALID` 失败。
> - 必须返回**短有效期**签名（建议 5–10 分钟），并在本地缓存、过期前刷新；不要在 block 里发网络请求。
> - **请勿等到收到 `SIGNATURE_INVALID` 再更换 userSig。** 过期后保活请求将发送失败，
>   服务端随即自动结束任务并停止计费，届时只能重新创建任务。

```objc
rtc.userSigProvider = ^NSString *(NSString *userId) {
    return cachedSigFor(userId);
};
```

### 3.5 `editingType` 取值

| 枚举成员 | 数值 | 说明 |
|---|---|---|
| `TCloudEffectEditingTypeStyleTransfer` | `1` | 风格渲染 |
| `TCloudEffectEditingTypeVirtualTryon` | `2` | 虚拟换衣 |
| `TCloudEffectEditingTypeSubjectReplacement` | `3` | 角色替换 |
| `TCloudEffectEditingTypeBackgroundReplacement` | `4` | 背景替换 |

> **不设置 `editingType`**：创建时表示使用 `prompt`；`updateEffect` 中表示沿用当前值
> （使用 `updateEffectWithOptions:` 且不设置 `editingType`）。

#### 3.5.1 `model` 取值

`model` 不设置时默认使用 `TCloudEffectModelEditingVuV2`；按需可显式切换至 `TCloudEffectModelEditingVuV1` 或 `TCloudEffectModelEditingXx22`。

| 枚举成员 | 数值 | 协议值 | 说明 |
|---|---|---|---|
| `TCloudEffectModelEditingVuV1` | `1` | `editing_vu_v1` | 旧版 VU V1 模型；不支持 `prompt`，仅支持 1 张参考图 |
| `TCloudEffectModelEditingVuV2` | `2` | `editing_vu_v2` | VU V2 模型（默认）；支持 `prompt`、提示词增强与 0~2 张参考图 |
| `TCloudEffectModelEditingXx22` | `3` | `editing_xx_2_2` | XX 模型；支持 `prompt` 与预设场景，仅支持 1 张参考图，不提供提示词增强，输出分辨率按像素对发送 |

> `model` 通过 `setModel:` 传入 `TCloudEffectModel`；未设置时默认使用 `TCloudEffectModelEditingVuV2`，请求中发送 `Model=editing_vu_v2`；
> 只有显式设置 `TCloudEffectModelEditingVuV1` 时才不支持 `prompt`（本地拒绝）。
>
> ⚠️ 参考图数量限制：`TCloudEffectModelEditingVuV2` 支持 **0~2 张**；`TCloudEffectModelEditingVuV1` 与 `TCloudEffectModelEditingXx22` 仅支持 **最多 1 张**（超出在本地拒绝）。
>
> ⚠️ `TCloudEffectModelEditingXx22`（XX 模型）**不提供提示词增强能力**：该模型下即使设置 `enhancePrompt`（含 `updateEffectWithOptions:`），SDK 也会忽略而不发送增强字段；更新时支持通过不设置 `imageUrls` 或传空数组清空参考图。
>
> VU V1 的 `updateEffectWithOptions:` 只支持 1 张参考图，且不支持 `prompt`（本地拒绝）；VU V1 下修改接口不支持清空参考图。

#### 3.5.2 `resolution` 取值

| 枚举成员 | 数值 | 说明 |
|---|---|---|
| `TCloudEffectResolution720x1280` | `3` | 竖屏 720p（推荐） |
| `TCloudEffectResolution1280x720` | `4` | 横屏 720p（推荐） |
| `TCloudEffectResolution1080x1920` | `5` | 竖屏 1080p（推荐） |
| `TCloudEffectResolution1920x1080` | `6` | 横屏 1080p（推荐） |
| `TCloudEffectResolutionP720`（已废弃） | `1` | 720p，兼容旧值，请改用 `720x1280` 或 `1280x720` |
| `TCloudEffectResolutionP1080`（已废弃） | `2` | 1080p，兼容旧值，请改用 `1080x1920` 或 `1920x1080` |

> `resolution` 通过 `setResolution:` 传入 `TCloudEffectResolution`；未设置时 `getResolution` 返回 `nil`，表示不发送该字段，
> 由服务端决定（默认 720p）。
>
> **不同模型的映射规则**：
> - **VU 模型（`editing_vu_v1` / `editing_vu_v2`）**：4 个显式方向值折叠为 `720p` / `1080p`。
> - **XX 模型（`editing_xx_2_2`）**：输出分辨率使用 `WxH` 像素对——`720x1280` / `1280x720` 原样发送，`1080x1920` → `1088x1920`、`1920x1080` → `1920x1088`（对齐 16 的倍数）。
> - **旧值 `TCloudEffectResolutionP720` / `TCloudEffectResolutionP1080` 兼容行为**：在 XX 模型下，内置链路（`TCloudEffectRealtime`）按采集画面方向自动转成对应像素对（720p → `1280x720` / `720x1280`，1080p → `1920x1088` / `1088x1920`），自建链路（`TCloudEffect`）单独使用时按横屏处理（`1280x720` / `1920x1088`）。

#### 3.5.3 `prompt` 规则

- 非空字符串，最长 4096 字符；
- 默认模型为 `TCloudEffectModelEditingVuV2`，支持 `prompt`（`TCloudEffectModelEditingXx22` 同样支持）；仅显式设置 `TCloudEffectModelEditingVuV1` 时在本地拒绝（见 3.5.1）；
- 创建时必须且只能设置 `prompt` / `editingType` 之一；两者同时设置或同时不设置都会返回 `nil`；
- `enhancePrompt` 只在 `prompt` 路径生效；使用 `editingType` 时由服务端按场景决定是否增强；`TCloudEffectModelEditingXx22` 不提供提示词增强，设置时会被忽略不发送。

### 3.6 `moderationLevel` 取值

| 枚举成员 | 数值 | 说明 |
|---|---|---|
| `TCloudEffectModerationLevelStrict` | `0` | 严格审核（默认） |
| `TCloudEffectModerationLevelOff` | `1` | 关闭审核 |

**说明**：`Off` 可能被服务端调整为 `Strict`，实际生效的审核策略以服务端为准。

### 3.7 示例

```objc
TCloudEffectRtcInfo *rtc = [[TCloudEffectRtcInfo alloc]
    initWithAppId:@"1400000000"
           roomId:@"room_123"
         anchorId:@"push_room_123"
     effectUserId:@"ai_room_123_a1b2"
  userSigProvider:^NSString *(NSString *userId) {
      return cachedSigFor(userId);
  }];

// 方式一：自然语言提示词（推荐）
TCloudEffectOptions *options = [[TCloudEffectOptions alloc] init];
options.rtcInfo = rtc;
[options setPrompt:@"将画面背景变为雪山，保留人物动作"];
[options setModel:TCloudEffectModelEditingVuV2];   // 默认即 v2；也可显式指定
[options setImageUrls:@[@"https://example.com/ref-1.png"]]; // 选填，0~2 张
[options setEnhancePrompt:@YES];                    // 选填
[options setResolution:TCloudEffectResolution1080x1920]; // 选填
options.moderationLevel = TCloudEffectModerationLevelStrict;

// 方式二：预设场景（旧调用方式仍然兼容）
TCloudEffectOptions *legacyOptions = [[TCloudEffectOptions alloc]
    initWithRtcInfo:rtc
           imageUrl:@"https://example.com/ref.png"
        editingType:TCloudEffectEditingTypeVirtualTryon
    moderationLevel:TCloudEffectModerationLevelStrict];

// create 只装配；先挂监听/日志，再 start
TCloudEffectClient *client = [TCloudEffect createEffectClient:options];
[client setOnStateChangeListener:^(TCloudEffectTaskState state) {
    if (state == TCloudEffectTaskStateActive) { /* 已开播 = 计费起点 */ }
}];
[client setOnErrorListener:^(NSString *message, TCloudEffectError *error) {
    NSLog(@"[effect] %@ %ld", message, (long)error.code);
}];
[client start];
```

---

## 4. `TCloudEffectClient` 对象

### 4.1 监听、日志与启动

监听器与日志通过客户端对象设置，设置完成后再调用 `start`：

| 方法 | 说明 |
|---|---|
| `setOnStateChangeListener:` | 状态监听；收到 `TCloudEffectTaskStateActive` 即已开播并开始计费。需在 `start` 之前设置 |
| `setOnErrorListener:` | 创建期与运行期的错误均通过该回调上报。需在 `start` 之前设置 |
| `setLogger:` | 诊断日志。需在 `start` 之前设置 |
| `start` | 启动建流；重复调用无副作用 |

> 日志是一行纯文本。任务创建成功后，每条日志以 `[taskId=<任务号>]` 开头，便于把一次任务的建流、查询、保活、指令串起来，并与服务端日志对齐；建流之前（例如参数提示）不带前缀。

### 4.2 只读属性 / 读取方法

| 属性 / 方法 | 类型 | 说明 |
|---|---|---|
| `taskId` / `getTaskId` | NSString | 任务标识，为不透明字符串，仅用于透传与问题定位 |
| `effectUserId` / `getEffectUserId` | NSString | 特效画面在房间中的用户身份，订阅该身份可获得特效画面 |
| `remainingSeconds` / `getRemainingSeconds` | NSTimeInterval | 任务剩余时长（秒）。任务开播前为 `0`，不代表无时长限制 |

> 当前状态与错误通过 `onStateChangeListener` / `onErrorListener` 回调获取。
> 如需在界面展示，请在回调中保存最新一份。

### 4.3 `updateEffectWithOptions:` / `updateEffect:editingType:`

修改编辑效果与参考图。推荐使用对象形式；旧版位置参数形式仍然兼容。

**对象形式（推荐）**

```objc
TCloudEffectUpdateOptions *update = [[TCloudEffectUpdateOptions alloc] init];
[update setPrompt:@"为画面增加赛博朋克霓虹光效，保留人物动作"];
[update setImageUrls:@[@"https://example.com/ref-2.png"]];
[update setEnhancePrompt:@YES];
TCloudEffectUpdateResult result = [client updateEffectWithOptions:update];
```

`TCloudEffectUpdateOptions` 的字段：

| 字段 | 类型 | 是否必填 | 说明 |
|---|---|---|---|
| `prompt` | NSString | 与 `editingType` **二选一** | 新的完整编辑要求，非空、不超过 4096 字符 |
| `editingType` | `TCloudEffectEditingType` | 与 `prompt` **二选一** | 新的预设场景，取值同 3.5；不设置表示沿用当前 |
| `imageUrls` | NSArray<NSString *> | 否 | 新的参考图，VU V2 最多 2 张，VU V1 与 XX 模型最多 1 张；每张需为公网可访问的 `http(s)` 图片地址且不超过 2048 字符。**不设置（`nil`）= 本次不使用参考图（服务端清空）**；传空数组同样表示显式清空；传数组则替换（VU V1 不支持清空） |
| `enhancePrompt` | NSNumber * | 否 | 仅 `prompt` 路径生效；`editing_xx_2_2` 不提供提示词增强（设置时忽略不发送） |

规则：

- `prompt` 与 `editingType` 最多设置一个；
- 两者都不设置时，沿用上一次生效的编辑要求（兼容旧调用）；
- `imageUrls` 的“不设置”表示**清空参考图**，与旧版“不传则保持当前图”不同，请注意；
- 修改接口不传 `model`，模型由创建任务时确定。

**位置参数形式（兼容旧调用）**

```objc
TCloudEffectUpdateResult result = [client updateEffect:newImageUrl
                                                       editingType:TCloudEffectEditingTypeStyleTransfer];
```

| 参数 | 类型 | 是否必填 | 说明 |
|---|---|---|---|
| `imageUrl` | NSString | 否 | 新的单张参考图；传 `nil` 则不发送参考图（服务端清空） |
| `editingType` | `TCloudEffectEditingType` | 否 | 新的预设场景；该形式无法表达“沿用当前”，如需沿用请改用对象形式且不设置 `editingType` |

**返回值**

| 返回值 | 说明 |
|---|---|
| `TCloudEffectUpdateResultAccepted` | 请求已发出，不代表已生效 |
| `TCloudEffectUpdateResultNotReady` | 任务当前不在 `TCloudEffectTaskStateActive` 状态，请排队重试 |
| `TCloudEffectUpdateResultRejected` | 本地校验未通过（编辑要求或参考图不合法） |
| `TCloudEffectUpdateResultReleased` | 任务已结束或处于终态 |

> **注意**
> `TCloudEffectUpdateResultAccepted` 仅表示请求已受理；切换结果不另行回调，失败通过
> `setOnErrorListener:` 上报。请勿因未收到回执而重发，以免重复触发切换。切换是否生效以
> **画面变化**为准。

```objc
TCloudEffectUpdateResult result = [client updateEffect:@"https://example.com/ref2.png"
                                                       editingType:TCloudEffectEditingTypeStyleTransfer];
if (result == TCloudEffectUpdateResultNotReady) {
    // 任务尚未开播或已结束，请稍后重试
}
```

### 4.4 `stop`

结束特效任务并停止计费。该接口可重复调用，无返回值；结束以 `onStateChangeListener`
收到 `TCloudEffectTaskStateEnded` 为准。

```objc
[client stop];
```

**说明**：`stop` 调用后立即返回，表示结束请求已发出。若请求未能送达，服务端会在心跳
超时后自动结束任务并停止计费。

---

## 5. 任务状态

### 5.1 客户端状态（`setOnStateChangeListener:`）

| 枚举成员 | 数值 | 说明 |
|---|---|---|
| `TCloudEffectTaskStateIdle` | `0` | 未开始 |
| `TCloudEffectTaskStateCreating` | `1` | 正在创建任务 |
| `TCloudEffectTaskStateInitializing` | `2` | 任务已创建，正在初始化，尚未开播 |
| `TCloudEffectTaskStateActive` | `3` | 已开播，处于计费中 |
| `TCloudEffectTaskStateEnding` | `4` | 正在结束 |
| `TCloudEffectTaskStateEnded` | `5` | 已结束 |
| `TCloudEffectTaskStateFailed` | `6` | 已失败，原因见 `setOnErrorListener:` 回调中的 `error` |

**说明**：`TCloudEffectTaskStateActive` 表示任务已开播并开始计费（计费只发生在这一个状态），不代表特效画面已经渲染成功。
任务可能由于达到单场时长上限（当前默认 **5 分钟**）、心跳超时等原因进入 `TCloudEffectTaskStateEnded`；如需继续使用，请重新创建任务。
需要日志里的字符串状态时，可用 `TCloudEffectTaskStateName(state)` 转换。

---

## 6. 错误监听 `TCloudEffectOnErrorListener`

创建期与运行期的错误统一通过 `setOnErrorListener:` 上报。回调默认在主队列执行，可通过 `TCloudEffectOptions.callbackQueue` 指定其他队列。

```objc
[client setOnErrorListener:^(NSString *message, TCloudEffectError *error) {
    NSLog(@"[effect] %@ %ld", message, (long)error.code);
}];
```

| 参数 | 类型 | 说明 |
|---|---|---|
| `message` | NSString | 错误描述，可直接写入日志 |
| `error` | `TCloudEffectError` | 错误对象；继承 `NSError`，保留 Swift / `NSError` 互操作 |

`TCloudEffectError` 的字段：

| 成员 | 类型 | 说明 |
|---|---|---|
| `code` | `TCloudEffectErrorCode` | 中性错误码 |
| `message` | NSString | 面向接入方开发者的一句话 |
| `detail` | NSString \| nil | 原始信息，仅用于排障，不建议展示给终端用户 |
| `isRetryable` | BOOL | 是否建议重试 |

```objc
TCloudEffectErrorCode code = error.code;
BOOL retryable = error.isRetryable;
NSString *detail = error.detail;   // 仅用于排障
```

**说明**：切换特效失败与任务异常结束均为异步发生，同样通过该回调上报。

---

**`TCloudEffectError` 与 `TCloudEffectErrorCode` 的关系**：`TCloudEffectError` 是**错误对象**，
作为错误回调的第二个参数传入；`TCloudEffectErrorCode` 是**错误码枚举**，通过 `error.code`
获取，用于判断具体原因。

## 7. 错误码

| 错误码 | 数值 | 说明 | 建议处理 |
|---|---|---|---|
| `INVALID_REQUEST` | `2` | 请求参数不合法，如必填项缺失、格式错误、`editingType` 不支持、参考图地址不合法 | 检查参数后重试；无需重试相同请求 |
| `SIGNATURE_INVALID` | `1` | 鉴权失败：userSig 无效、已过期，或请求时间戳与服务端偏差过大 | 检查 `userSigProvider` 是否为**主播身份**返回了有效签名、是否为空；必要时核对设备时钟 |
| `CONCURRENCY_LIMIT` | `3` | 并发任务数超出限制 | 结束部分任务后重试 |
| `SESSION_NOT_FOUND` | `5` | 任务不存在，可能已结束或被回收 | 重新创建任务 |
| `RESOURCE_UNAVAILABLE` | `4` | 特效资源暂时不可用；或任务在开播前就已结束 | 可稍后重试 / 重新创建 |
| `SERVICE_UNAVAILABLE` | `0` | 服务暂时不可用，未识别的错误均归于此错误码 | 可稍后重试 |

**说明**：当前版本可能产生的错误码为下表所列；未识别的错误统一返回 `SERVICE_UNAVAILABLE`。

---

## 8. 枚举与辅助函数

| 名称 | 说明 |
|---|---|
| `TCloudEffectUpdateResult` | `updateEffect` 返回值枚举 |
| `TCloudEffectErrorCode` | 错误码枚举 |
| `TCloudEffectError` | 错误对象（继承 `NSError`）：`code` / `message` / `detail` / `isRetryable` |
| `TCloudEffectTaskState` | 客户端任务状态枚举（数值），另有 `TCloudEffectTaskStateName()` 转状态名 |
| `TCloudEffectEditingType` | 编辑场景枚举（数值），另有 `TCloudEffectEditingTypeName()` 转场景名 |
| `TCloudEffectModel` | 后端模型枚举（数值），另有 `TCloudEffectModelName()` 转模型名 |
| `TCloudEffectResolution` | 输出分辨率枚举（数值），另有 `TCloudEffectResolutionName()` 转分辨率名 |
| `TCloudEffectModerationLevel` | 内容审核级别枚举（数值），另有 `TCloudEffectModerationLevelName()` 转级别名 |
| `TCloudEffectRegion` | 服务区域枚举（数值），另有 `TCloudEffectRegionName()` 转区域名 |
| `TCloudEffectErrorCodeName()` | 错误码 → 错误码名 |

---

## 10. 内置链路接入 `+[TCloudEffectRealtime createRealtimeClient:]`

### 10.1 功能说明

内置链路接入是 SDK 提供的高层入口：您输入摄像头 + 麦克风，SDK 在内部完成进房、推流、
创建特效任务、订阅特效画面，并把 AI 处理后的**视频 + 音频**渲染到您提供的容器。
接入方无需直接对接 TRTC。

内置链路接入在内部**复用任务管理**（第 3~7 节的 `+[TCloudEffect createEffectClient:]`），
两者共享同一套房间身份与参考图概念。

### 10.2 `TCloudEffectRealtimeOptions`

字段与任务管理 `TCloudEffectOptions` 一致，另多两个渲染容器字段：

| 属性 / 方法 | 说明 |
|---|---|
| `rtcInfo` | 房间与身份信息（`TCloudEffectRtcInfo`），必填 |
| `prompt` | 提示词，与 `editingType` **二选一**，见 3.5.3 |
| `editingType` | 预设场景，与 `prompt` **二选一**，见 3.5 |
| `imageUrls` | 参考图数组（VU V2 0~2 张，VU V1 与 XX 模型最多 1 张，仅 http(s) URL），与 `imageUrl` 互斥 |
| `imageUrl` | 旧版单张参考图，选填 |
| `enhancePrompt` | `NSNumber *`，提示词增强；`nil` = 不设置；仅 `prompt` 路径生效，`editing_xx_2_2` 不提供提示词增强（设置时忽略） |
| `model` | `NSNumber *`（包装 `TCloudEffectModel`）；默认 `TCloudEffectModelEditingVuV2`，支持切换 `TCloudEffectModelEditingVuV1` / `TCloudEffectModelEditingXx22`，仅显式 `V1` 时不支持 `prompt`，见 3.5.1 |
| `resolution` | `NSNumber *`（包装 `TCloudEffectResolution`），支持 4 个显式方向值及兼容旧值，见 3.5.2 |
| `moderationLevel` | 审核级别，见 3.6；默认 `Strict` |
| `region` | 服务区域，见 3.2；默认 `CN`，海外业务必须显式设 `TCloudEffectRegionGlobal` |
| `useSubCloud` | `BOOL`，是否使用 TRTC 子实例；默认 `YES`，不影响宿主自身的 TRTC 主实例，仅确认宿主不使用 TRTC 主实例时可设为 `NO` |
| `videoContainer` | **AI 结果渲染容器**（`UIView`，与 Web 的 `videoContainer`、Android 的 `ViewGroup` 同义） |
| `cameraContainer` | 本地摄像头预览容器；可选 |
| `callbackQueue` | 回调队列；默认主队列 |

以上字段也可通过同名 fluent 方法逐个设置：`setRtcInfo:` / `setPrompt:` / `setEditingType:` /
`setImageUrls:` / `setImageUrl:` / `setEnhancePrompt:` / `setModel:` / `setResolution:` /
`setModerationLevel:` / `setRegion:`；fluent 方法返回 options 本身，支持链式调用。

> `prompt` 与 `editingType` 必须且只能设置一个，`imageUrl` 与 `imageUrls` 不能同时设置；
> 默认模型为 `TCloudEffectModelEditingVuV2`，可直接使用 `prompt`；仅显式设置 `TCloudEffectModelEditingVuV1` 时不支持 `prompt`。

### 10.3 `TCloudEffectRealtimeClient`

> **同步返回、状态驱动**：`createCameraInput:` / `start` 都**同步返回 client**，
> 成功看 `onStateChangeListener`（`Capturing` / `Live`），失败只走 `onErrorListener`。
> `[[client createCameraInput:profile] start]` 允许连写（`start` 会等采集完成）。
> 非法 `profile`、未采集就 `start`、重复 `start` 等误用同样走 `onError`（`INVALID_REQUEST`），不抛异常。

| 方法 | 说明 |
|---|---|
| `createCameraInput:` | 采集摄像头 + 麦克风并预览到 `cameraContainer`；成功 → `Capturing`，失败 → `onError` |
| `createExternalInput:withAudio:` | 用宿主推送的帧替代摄像头 / 麦克风；返回句柄，首帧到达后进入 `Capturing` |
| `setResultStreamListener:` | 结果流逐帧回调；**设置后 SDK 停止把结果渲染到 `videoContainer`** |
| `start` | 进房 → 推流 → 创建任务 → 订阅；同步返回 client，`Live` 由状态通知 |
| `stop` | 结束链路并停止计费（幂等） |
| `updateEffectWithOptions:` | 对象形式切换编辑要求与参考图；任务未建时返回 `NotReady` |
| `updateEffect:editingType:` | 旧版位置参数形式切换参考图与编辑场景；任务未建时返回 `NotReady` |
| `onStateChangeListener` | 实时状态监听（`TCloudEffectRealtimeOnStateChangeListener`），见 10.4 |
| `onErrorListener` | 唯一错误通道，见第 6 节 |
| `logger` | 诊断日志 |
| `state` / `getState` | 当前实时状态快照 |
| `effectUserId` / `getEffectUserId` | 特效画面在房间中的身份 |
| `taskId` / `getTaskId`、`remainingSeconds` / `getRemainingSeconds` | 任务标识与剩余秒数（未建任务时为空串 / `0`） |

`TCloudEffectVideoProfile` 的字段为 `width` / `height` / `frameRate` / `bitrate`（kbps）。
⚠️ TRTC 只接受固定的分辨率档位，SDK 会按 `width` / `height` 映射到最接近的档位。

> ⚠️ `width` / `height` 决定**编码方向**：竖屏直播传 `720×1280`（width < height），横屏传 `1280×720`。
> 本地预览由 TRTC 按设备方向旋转，可能看起来仍是竖屏，但上游/AI 收到的是编码方向；出现「本地竖屏、特效横屏」时先检查这里。


#### 外部输入（自定义采集）

`createExternalInput:withAudio:` 用宿主自己产生的帧替代摄像头 / 麦克风：

```objc
id<TCloudEffectExternalInput> input =
    [rt createExternalInput:[[TCloudEffectVideoProfile alloc] initWithWidth:640
                                                                    height:360
                                                                 frameRate:24
                                                                   bitrate:800]
                  withAudio:NO];
[input pushVideoFrame:pixelBuffer timestampMs:0];   // NV12 或 32BGRA CVPixelBuffer
[rt start];
```

| 类型 / 方法 | 说明 |
|---|---|
| `createExternalInput:` | 仅视频；不申请摄像头或麦克风权限 |
| `createExternalInput:withAudio:` | `withAudio:YES` 时才启用自定义音频并检查麦克风权限 |
| `pushVideoFrame:timestampMs:` | 支持 NV12（420 bi-planar）或 32BGRA 的 `CVPixelBuffer`；其它格式丢弃并记日志 |
| `pushAudioFrame:sampleRate:channels:timestampMs:` | 16-bit little-endian PCM，1 / 2 声道 |
| `stop` | 结束后句柄失效，继续推帧会被静默丢弃 |

- **首帧决定就绪**：第一帧视频到达后才进入 `Capturing`；10 秒内没有首帧 → `MEDIA_ERROR`
- **不自动预览**：TRTC 不会把自定义帧渲染到 `cameraContainer`，需要本地预览时由宿主自己渲染

#### 结果流（Result Stream）

```objc
id<TCloudEffectResultStreamListener> listener = ...;
[rt setResultStreamListener:listener];

- (void)onVideoFrame:(CVPixelBufferRef)pixelBuffer timestampMs:(uint64_t)timestampMs;
- (void)onAudioFrame:(NSData *)pcm sampleRate:(int)sr channels:(int)ch timestampMs:(uint64_t)ts;
```

- **设置后停止自动渲染**：TRTC 的自定义渲染与内置渲染互斥，结果不再挂到 `videoContainer`；
  需要预览时用回调帧自己渲染。设置为 `nil` 可恢复自动渲染。
- **帧是借用的**：回调返回后失效；异步使用必须先拷贝。
- 回调运行在 TRTC 内部队列，不是主线程；不要在回调里做耗时操作。
- 视频帧为 NV12 的 `CVPixelBuffer`；音频帧为 PCM，`sampleRate` / `channels` 以回调参数为准。
- 只回调 `effectUserId` 这一路结果流。

### 10.4 实时状态 `TCloudEffectRealtimeState`

| 状态 | 数值 | 说明 |
|---|---|---|
| `Idle` | `0` | 未开始 |
| `Capturing` | `1` | 已采集本地画面（预览） |
| `Connecting` | `2` | 进房、推流中 |
| `Creating` | `3` | 特效任务创建中 |
| `Live` | `4` | 任务已开播（**计费起点**）；结果流在后台订阅，订阅成功不改变状态，超时通过错误回调上报 `MEDIA_ERROR` |
| `Ending` | `5` | 正在停止 |
| `Ended` | `6` | 已结束 |
| `Failed` | `7` | 失败 |

### 10.5 权限与容器

- **权限由宿主申请**：摄像头模式需要摄像头 + 麦克风授权，缺失时通过
  `onError(CAMERA_PERMISSION_DENIED)` 上报。外部输入模式不要求摄像头权限；
  `withAudio:NO` 时也不要求麦克风权限。
- 摄像头模式下，本地预览与结果画面都由 SDK 渲染到您提供的 `UIView`；
  **外部输入不会自动渲染本地预览**，需要时由宿主自己渲染外部源。
- **结果音频默认不在本地播放**：订阅后 SDK 把远端音量置 0，避免主播听到自己延迟后的声音（回声）。
  采集与推流不受影响；SDK 不提供开关。
- 内置链路接入需要宿主在 Podfile 里声明 `TXLiteAVSDK_TRTC`（SDK 不打包 TRTC）。

### 10.6 示例

```objc
TCloudEffectRealtimeOptions *options = [[TCloudEffectRealtimeOptions alloc] init];
options.rtcInfo = rtcInfo;
[options setPrompt:@"将画面背景变为雪山，保留人物动作"];
[options setModel:TCloudEffectModelEditingVuV2];   // 默认即 v2；也可显式指定
[options setImageUrls:@[@"https://example.com/ref-1.png"]]; // 选填，0~2 张
options.videoContainer = resultView;     // AI 结果渲染到这里
options.cameraContainer = previewView;   // 本地预览（可选）

TCloudEffectRealtimeClient *rt = [TCloudEffectRealtime createRealtimeClient:options];
rt.onErrorListener = ^(NSString *message, TCloudEffectError *error) {
    NSLog(@"%@ %@", message, TCloudEffectErrorCodeName(error.code));
};
rt.onStateChangeListener = ^(TCloudEffectRealtimeState state) {
    if (state == TCloudEffectRealtimeStateLive) { /* 已开播（计费起点） */ }
};

[[rt createCameraInput:[[TCloudEffectVideoProfile alloc] initWithWidth:1280
                                                               height:720
                                                            frameRate:24
                                                              bitrate:1600]] start];
```

---

## 11. 更新日志

| 日期 | 版本 | 说明 |
|---|---|---|
| 2026-12-30 | 1.6.0 | 新增 XX 模型 `TCloudEffectModelEditingXx22`（`editing_xx_2_2`，枚举值 `3`）：支持自然语言提示词与预设场景，仅支持 1 张参考图，不提供提示词增强（设置 `enhancePrompt` 时忽略不发送）；`TCloudEffectResolution` 新增 4 个显式方向枚举（`720x1280` / `1280x720` / `1080x1920` / `1920x1080`），旧值 `P720` / `P1080` 标记废弃并保持兼容（XX 模型按方向发送 `1280x720` / `720x1280` / `1920x1088` / `1088x1920`）；提示词长度上限调整为 `4096` 字符。 |
| 2026-12-14 | 1.5.0 | 新增 `prompt` / `imageUrls` / `enhancePrompt` / `model` / `resolution`；`prompt` 与 `editingType` 二选一；移除 `TCloudEffectEditingTypeUnspecified`；参考图只接受 http(s) URL（移除 `ssupload:`）；`updateEffect` 新增对象形式 `TCloudEffectUpdateOptions` / `updateEffectWithOptions:`，且 `imageUrls` 不设置表示清空参考图。 |
| 2026-11-26 | 1.4.1 | 文档：新增「接入方式与两条链路」章节，明确控制面 / 实时链路的职责与交接点，补充方式 A / 方式 B 的接入时序图；未变更接口与行为。 |
| 2026-11-20 | 1.4.0 | 新增实时链路入口 `TCloudEffectRealtime`：SDK 内置 TRTC，输入摄像头 + 麦克风即可把 AI 处理后的视频 + 音频渲染到 `videoContainer`；结果音频默认不在本地播放（音量置 0，避免回声）；新增 `TCloudEffectVideoProfile`、`TCloudEffectRealtimeState` 与错误码 `CAMERA_PERMISSION_DENIED`、`MEDIA_ERROR`；**破坏性变更**：删除静态 `anchorUserSig` / `effectUserSig` 字段与 setter，改为必须通过 `userSigProvider` 提供短时签名；控制面信封鉴权改用 `effectUserId`（主播签名不再上行）；新增 Android / iOS 外部输入 `createExternalInput`（自定义采集）。；新增结果流监听 `setResultStreamListener`（视频/音频；设置后停止自动渲染） |
| 2026-11-17 | 1.3.0 | 诊断日志增强：任务日志统一带 TaskId 前缀，失败日志补充错误码与 RequestId；`setLogger` 现在能收到任务层的全部日志。 |
| 2026-11-10 | 1.2.0-beta | Beta 测试版：提供特效任务的创建、切换与结束，以及统一的状态、错误码与指令结果枚举。 |
| 2026-10-22 | 1.0.0 | 首次发布 |
