# 实时视频编辑 Windows SDK（C/C++）· 接口文档

> **最近更新时间**：2026-12-30　　**SDK 版本**：1.6.0　　**适用**：Windows 7 SP1 及以上（C++17）

本文描述实时视频编辑 Windows SDK 的对外接口、参数、返回值、状态与错误码。
Windows 的**主接口是 C++ 类接口**（第 2 节）；C ABI（`tcloud_effect.h`）是它之上的
薄包装，供 OBS 插件 / 纯 C 宿主使用（第 3–8 节）。**实时链路入口**是第二个 C++ 入口，
只随静态库提供，见第 9 节。接入流程与注意事项详见**集成文档**。

> 枚举数值、状态机、错误码、线程模型在所有平台完全一致；
> 差异只在调用形态（C++ 方法 / C 函数）与产物形态（见集成文档第 3 节）。

---

## 1. 接口概览

> **与集成文档的对应关系**：集成文档按「您的现状」分接入方式，本文按**入口**组织。对照如下：
>
> | 集成文档中的接入方式 | 本文对应的入口 |
> |---|---|
> | 方式一：全链路快速接入 | 实时链路入口（`tcloudeffect_realtime.hpp`），采集与渲染由 SDK 托管 |
> | 方式三：作为帧处理器接入 | 实时链路入口（`tcloudeffect_realtime.hpp`），接入方喂帧、收帧 |
> | 方式二：接入已有 TRTC 房间 | 任务管理入口（`tcloud_effect.hpp` / `.h`） |

实时链路入口（第 9 节，`tcloudeffect_realtime.hpp`）：SDK 自己进房、推流、订阅。
方式一由 SDK 托管采集与渲染，方式三由接入方喂帧、收帧——两者共用同一份实现，行为不会漂移。
它与任务管理接口**编在同一个静态库**里。

| 接口 / 对象 | 说明 |
|---|---|
| `TCloudEffectRealtime::createRealtimeClient(options)` | 创建实时链路客户端（只装配），参数非法抛 `TCloudEffectError` |
| `TCloudEffectRealtimeOptions::setVideoContainer(view)` / `setCameraContainer(view)` | **方式一**：AI 结果的渲染窗口 / 本地摄像头预览窗口（可选） |
| `TCloudEffectRealtimeClient::createCameraInput(profile, withAudio)` | **方式一**：声明由 SDK 托管摄像头（+麦克风）采集 |
| `TCloudEffectRealtimeClient::createExternalInput(profile, withAudio)` | **方式三**：外部输入句柄：发布参数 + 是否向云端送音频 |
| `TCloudEffectRealtimeClient::start()` / `stop()` | 启动（进房 → 建任务 → 订阅）/ 结束（停订阅 → 停任务 → 退房） |
| `TCloudEffectExternalInput::pushVideoFrame` / `pushAudioFrame` | **方式三**：喂帧；`client` 上有同名等价方法 |
| `TCloudEffectCameraInput::start()` / `deactivate()` | **方式一**：启动 / 停止摄像头采集 |
| `TCloudEffectRealtimeClient::setResultStreamListener` | 逐帧收 AI 视频/音频帧（走 SDK 渲染时不会回调） |
| `TCloudEffectRealtimeClient::updateEffect` / `clearEffect` | 换图（首次调用即建任务）/ 结束任务但保留推流 |

任务管理 C++ 主接口（第 2 节）：

| 接口 / 对象 | 说明 |
|---|---|
| `TCloudEffect::createEffectClient(options)` | 创建（装配）特效客户端，参数非法抛 `TCloudEffectError` |
| `TCloudEffectClient::start()` | 启动建流 |
| `TCloudEffectClient::updateEffect(options)` / `updateEffect(imageUrl, editingType)` | 对象形式切换编辑要求与参考图 / 旧版位置参数形式 |
| `TCloudEffectClient::stop()` | 发出结束请求并停止计费 |
| `TCloudEffectClient::setOnStateChangeListener` / `setOnErrorListener` / `setLogger` | 注册回调 |
| `TCloudEffectClient::getTaskId` / `getEffectUserId` / `getRemainingSeconds` | 只读标识 |
| `TCloudEffectClient::destroy()` / `destroyAndWait(timeoutMs)` | 释放客户端；后者等待内部线程退出 |

C ABI 兼容层（第 3 节起）提供同一组能力的 `tce_*` 函数。

---

## 2. 引入与主接口（C++）

Windows 提供两个头文件、两种交付形态：

| 头文件 | 语言 | 链接方式 | 导出面 |
|---|---|---|---|
| `tcloud_effect.hpp` | C++17 | **静态库**：`tcloud_effect_static.lib`（`lib/x64/`、`lib/win32/`） | `TCloudEffect*` 类接口（主接口） |
| `tcloud_effect.h` | C99 | DLL：`tcloud_effect.dll`（`lib/x64/`、`lib/win32/`）；也可静态链接 | `tce_*` C ABI（兼容层） |

> ⚠️ C++ 接口**只随静态库提供**；DLL 只导出 C ABI。不要把 C++ 头与 DLL 一起使用，
> 也不要把静态库与 DLL 导入库同时链接进同一个宿主。
> C++ 接口要求静态链接时使用与应用程序相同的工具链与运行时库（MSVC `/MD` 或 `/MDd`）。

C++ 接口与 Web / Android / iOS 的任务管理接口逐字同名；第 3–8 节是 C ABI 兼容层的参考，
纯 C 宿主（OBS 插件等）按那几节接入即可。

### 2.1 创建：`TCloudEffect::createEffectClient(options)`

```cpp
#include "tcloud_effect.hpp"

TCloudEffectRtcInfo rtc;
rtc.setAppId(appId)
   .setRoomId(roomId)
   .setAnchorId(anchorId)                 // 主播身份（服务端拉流目标）
   .setEffectUserId(effectUserId)         // 特效身份：订阅它拿画面；任务管理也以它鉴权
   .setUserSigProvider([](const std::string& userId) {
       return sigCache.get(userId);       // 查缓存，不要在这里发网络请求
   });

TCloudEffectOptions options;
options.setRtcInfo(std::move(rtc))
       .setPrompt("将画面背景变为雪山，保留人物动作")
       .setModel(TCloudEffectModel::EDITING_VU_V2)      // 默认为 VU V2；也可显式指定非旧版模型
       .setImageUrls({"https://example.com/ref-1.png"}) // 选填，0~2 张
       .setEnhancePrompt(true)                          // 选填
       .setResolution(TCloudEffectResolution::R1080x1920)    // 选填
       .setModerationLevel(TCloudEffectModerationLevel::STRICT)
       .setRegion(TCloudEffectRegion::CN);              // 可选；默认中国大陆

// 预设场景的旧调用方式仍然兼容：改用 setImageUrl + setEditingType，
// 它与 setPrompt 二选一，不能同时设置。
// options.setImageUrl(imageUrl)
//        .setEditingType(TCloudEffectEditingType::VIRTUAL_TRYON);

std::unique_ptr<TCloudEffectClient> client =
    TCloudEffect::createEffectClient(std::move(options));   // 同步返回，state = IDLE
```

参数非法时**同步抛 `TCloudEffectError`**（`getCode() == INVALID_REQUEST`；凭据取不到时为
`SIGNATURE_INVALID`），且不触发任何监听器。运行期错误仍只走 `setOnErrorListener`。

### 2.2 `TCloudEffectOptions` / `TCloudEffectRtcInfo`

`TCloudEffectOptions`：

| 成员 | 说明 |
|---|---|
| `setRtcInfo(value)` | 房间与身份信息，见下表 |
| `setPrompt(std::string)` | 与 `setEditingType` **二选一**。目标效果的自然语言描述，非空、不超过 4096 字符 |
| `setEditingType(TCloudEffectEditingType)` | 与 `setPrompt` **二选一**。编辑场景；使用 `prompt` 时不设置 |
| `setImageUrls(std::vector<std::string>)` | 参考图，最多 2 张（VU V1 与 XX 模型只 1 张），每张需为公网可访问的 `http(s)` 图片地址；设置后覆盖 `setImageUrl` 的值 |
| `setImageUrl(std::string)` | 旧版单张参考图；与 `setImageUrls` 互斥 |
| `setEnhancePrompt(std::optional<bool>)` | 是否启用提示词增强；`std::nullopt` = 不发送（由服务端决定，默认开启）；**只在 `prompt` 路径生效**，XX 模型下不发送 |
| `setModel(TCloudEffectModel)` | 后端模型；不设置时默认 `EDITING_VU_V2`；仅显式设置旧版模型 `EDITING_VU_V1` 时不支持 `prompt` |
| `setResolution(TCloudEffectResolution)` | 输出分辨率；不设置由服务端决定（720p） |
| `setModerationLevel(level)` | `STRICT`（默认）/ `OFF` |
| `setRegion(region)` | `CN`（默认）/ `GLOBAL` |
| `setCallbackDispatcher(fn)` | 把回调投递到指定线程；平台额外，见 2.4 |

所有 setter 返回对象自身，可链式调用；对应 `getXxx()` 读取。可选字段的 getter 返回
`std::optional`：`getEditingType()` / `getEnhancePrompt()` / `getModel()` / `getResolution()`。
未调用对应 setter 即表示不设置（不发送该字段）。

> **互斥关系**：`prompt` 与 `editingType` 必须且只能设置一个；`imageUrl` 与 `imageUrls`
> 不能同时设置。默认模型为 `EDITING_VU_V2`，可直接使用 `prompt`；仅显式设置 `EDITING_VU_V1` 时不支持 `prompt`。

**`TCloudEffectEditingType` 取值**（没有 `UNSPECIFIED`；未设置用 `std::nullopt` 表达）

| 枚举成员 | 数值 | 说明 |
|---|---|---|
| `TCloudEffectEditingType::STYLE_TRANSFER` | `1` | 风格渲染 |
| `TCloudEffectEditingType::VIRTUAL_TRYON` | `2` | 虚拟换衣 |
| `TCloudEffectEditingType::SUBJECT_REPLACEMENT` | `3` | 角色替换 |
| `TCloudEffectEditingType::BACKGROUND_REPLACEMENT` | `4` | 背景替换 |

**`TCloudEffectModel` 取值**

| 枚举成员 | 数值 | 协议值 | 说明 |
|---|---|---|---|
| `TCloudEffectModel::EDITING_VU_V1` | `1` | `editing_vu_v1` | 旧版模型，不支持 `prompt` |
| `TCloudEffectModel::EDITING_VU_V2` | `2` | `editing_vu_v2` | 支持 `prompt` |
| `TCloudEffectModel::EDITING_XX_2_2` | `3` | `editing_xx_2_2` | XX 模型，支持 `prompt`，只支持 1 张参考图 |

> 不设置 `model` 时，SDK 默认使用 `EDITING_VU_V2`，请求中发送 `Model=editing_vu_v2`；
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

**`TCloudEffectResolution` 取值**

| 枚举成员 | 数值 | 协议值 | 说明 |
|---|---|---|---|
| `TCloudEffectResolution::R720x1280` | `3` | `720x1280` | 竖屏 720p |
| `TCloudEffectResolution::R1280x720` | `4` | `1280x720` | 横屏 720p |
| `TCloudEffectResolution::R1080x1920` | `5` | `1080x1920` | 竖屏 1080p |
| `TCloudEffectResolution::R1920x1080` | `6` | `1920x1080` | 横屏 1080p |
| `TCloudEffectResolution::P720`（已废弃） | `1` | `720p` | 兼容旧值 |
| `TCloudEffectResolution::P1080`（已废弃） | `2` | `1080p` | 兼容旧值 |

> 不设置 `resolution` 表示不发送该字段，由服务端决定（默认 720p）。
>
> 新值在控制面与实时链路上映射一致：VU 模型折叠为 `720p` / `1080p`；XX 模型 `720x1280` / `1280x720`
> 原样发送，`1080x1920` → `1088x1920`、`1920x1080` → `1920x1088`。
> 旧值 `P720` / `P1080` 已废弃但保持原有行为：Realtime 按采集画面方向转像素对，控制面按横屏处理。

`TCloudEffectRtcInfo`：

| 成员 | 必填 | 说明 |
|---|---|---|
| `setAppId` | 是 | 实时音视频应用的 SDKAppID（数字字符串） |
| `setRoomId` | 是 | 房间号，`[A-Za-z0-9_-]{1,32}` |
| `setAnchorId` | 是 | 主播身份：服务端拉取该路流作为特效输入；必须与 `effectUserId` 不同 |
| `setEffectUserId` | 是 | 特效画面身份：订阅它获得画面；**任务管理请求也以该身份鉴权** |
| `setUserSigProvider` | 是 | `std::function<std::string(const std::string&)>`，按 userId 现取签名 |

> ⚠️ provider 在**每个请求**发出前都会被调用（保活每 10 秒一次），必须线程安全、不阻塞、
> 返回缓存值。返回空串会让该请求以 `SIGNATURE_INVALID` 失败。
> 主播身份进房/推流所需的签名由您的 RTC 层自行获取；任务管理只会用特效身份调用 provider。

### 2.3 `TCloudEffectClient`

| 方法 | 说明 |
|---|---|
| `start()` | 开始建流；重复调用无副作用。成功 = `onStateChange` 收到 `ACTIVE`（计费起点） |
| `updateEffect(const TCloudEffectUpdateOptions&)` | 对象形式：`{ prompt, imageUrls, enhancePrompt, editingType }`，规则见下 |
| `updateEffect(imageUrl, editingType = std::nullopt)` | 旧版位置参数形式：换图/换场景，返回 `TCloudEffectUpdateResult`；只代表本地已下发，不代表服务端已生效 |
| `stop()` | 结束任务、停止计费；完成看 `onStateChange` 收到 `ENDED`；幂等 |
| `setOnStateChangeListener(fn)` | `fn(TCloudEffectTaskState)`，只回调新状态；空函数表示清除 |
| `setOnErrorListener(fn)` | `fn(const std::string& message, const TCloudEffectError& error)`，唯一错误通道 |
| `setLogger(fn)` | 诊断日志 `fn(const std::string&)` |
| `getTaskId()` | 任务号；创建前为空串 |
| `getEffectUserId()` | 特效画面身份（订阅它获得画面） |
| `getRemainingSeconds()` | 单场剩余秒数；**创建前为 0，不代表无限** |
| `destroy()` | 非阻塞释放；返回后不再回调；析构等价调用；幂等 |
| `destroyAndWait(timeoutMs)` | 释放并等待内部线程退出；卸载本库前必须调用 |

监听器与日志在 `start()` 之前设置。C++ 接口**不提供状态快照**；需要当前状态请在
`onStateChange` 回调里自行保存。

`TCloudEffectUpdateResult`：`ACCEPTED`（本地已下发）/ `NOT_READY`（任务未 ACTIVE，建议排队重试）/
`REJECTED`（本地校验失败）/ `RELEASED`（任务已结束）。

**`updateEffect` 规则**

- `prompt` 与 `editingType` **最多设置一个**；两者都不设置时，沿用上一次生效的编辑要求。
- `TCloudEffectUpdateOptions::setImageUrls` 未调用 = 本次不使用参考图（服务端清空）；
  调用并传入空 vector = 显式清空；传入非空数组则替换。这与旧版“不传则保持当前图”不同。
- `enhancePrompt` 只在 `prompt` 路径生效（XX 模型下不发送）；修改接口不传 `model`，模型由创建任务时确定。
- 旧版位置参数形式 `updateEffect(imageUrl, editingType)` 中，`imageUrl` 传空串表示不发送参考图
  （服务端清空），`editingType` 传 `std::nullopt` 表示沿用当前值。

### 2.4 回调线程与 dispatcher

默认回调在 SDK 工作线程上执行。需要 UI 线程时通过
`TCloudEffectOptions::setCallbackDispatcher` 传入投递函数：

```cpp
options.setCallbackDispatcher([](std::function<void()> task) {
    PostToUiThread(std::move(task));   // 必须恰好执行一次
});
```

`destroy()` 之后，已投递但尚未执行的任务会变成 no-op（宿主仍应执行一次以释放资源）。

### 2.5 生命周期与卸载

1. `createEffectClient(options)` —— 只装配，不启动
2. `setOnStateChangeListener` / `setOnErrorListener` / `setLogger`
3. `start()` —— 异步；收到 `ACTIVE` 即已开播（计费起点）
4. `updateEffect(...)` / `stop()`
5. `destroy()`（或析构）；如需在卸载模块前确认工作线程已结束，可在卸载前调用
   `destroyAndWait(timeoutMs)`。

### 2.6 错误对象

```cpp
class TCloudEffectError : public std::exception {
  TCloudEffectErrorCode getCode() const;
  const std::string& getMessage() const;   // 一句话，可写日志
  const std::string& getDetail() const;    // 仅排障，勿展示给终端用户
  bool isRetryable() const;                // SERVICE_UNAVAILABLE / RESOURCE_UNAVAILABLE
  const char* what() const noexcept;
};
```

### 2.7 枚举与名字转换

枚举数值与 Web / Android / iOS 完全一致（见第 8 节）；C++ 用 `enum class`，成员为
`UPPER_SNAKE`。名字转换函数与 Web / iOS 同名：

```cpp
TCloudEffectTaskStateName(TCloudEffectTaskState::ACTIVE);              // "active"
TCloudEffectEditingTypeName(TCloudEffectEditingType::VIRTUAL_TRYON);   // "virtual_tryon"
TCloudEffectModelName(TCloudEffectModel::EDITING_VU_V2);               // "editing_vu_v2"
TCloudEffectResolutionName(TCloudEffectResolution::R1080x1920);          // "1080x1920"
TCloudEffectModerationLevelName(TCloudEffectModerationLevel::OFF);     // "off"
TCloudEffectRegionName(TCloudEffectRegion::GLOBAL);                    // "global"
TCloudEffectUpdateResultName(TCloudEffectUpdateResult::NOT_READY);     // "NOT_READY"
TCloudEffectErrorCodeName(TCloudEffectErrorCode::MEDIA_ERROR);         // "MEDIA_ERROR"
TCloudEffect::getVersion();                                            // "1.6.0"
```

---

> **以下 3–8 节为 C ABI 兼容层**（`tcloud_effect.h`）。C++ 宿主按第 2 节接入即可；
> 需要跨语言 / 纯 C 接入时继续阅读。

## 3. `tce_client_create(options)`

### 3.1 功能说明

```c
TCE_API tce_client* TCE_CALL tce_client_create(const tce_options* options);
```

创建一个特效客户端（**只装配，不启动**）。参数非法时**同步返回 `NULL`**，且不触发任何回调。

接入顺序：

1. `tce_client_set_state_listener(...)` / `tce_client_set_error_listener(...)` / `tce_client_set_log_listener(...)`（可选）
2. `tce_client_start(client)`

以上方法见 4.1。

**任务开播（收到 `TCE_TASK_STATE_ACTIVE`）才开始计费**；失败统一通过错误监听器上报。

**建流是异步的**：`tce_client_start()` 之后，服务端仍需完成特效处理的初始化，期间任务状态为
`TCE_TASK_STATE_INITIALIZING`（`tce_task_state_name()` 为 `initializing`），属正常现象，
请勿重复调用创建接口。

### 3.2 请求参数 `tce_options`

> ⚠️ 必须**先零初始化**（`tce_options opt = {};` 或 `memset`），再只填需要的字段；
> 保持 0 / `NULL` 的字段取默认值。

| 字段 | 类型 | 是否必填 | 说明 |
|---|---|---|---|
| `struct_size` | `size_t` | 是 | 必须**精确等于** `sizeof(tce_options)`，用于 ABI 版本握手；不相等时创建失败 |
| `rtc_info` | `tce_rtc_info` | 是 | 房间与身份信息，见 3.3 |
| `prompt` | `const char*` | 与 `editing_type` 二选一 | 目标效果的自然语言描述，非空、不超过 4096 字符；使用它时不能显式指定旧版 `model` |
| `editing_type` | `int` | 与 `prompt` 二选一 | 编辑场景，取值见 3.5；`0` = 未设置（使用 `prompt` 时保持 0） |
| `image_urls` | `const char* const*` | 否 | 参考图数组，最多 2 张（VU V1 与 XX 模型只 1 张）；非 `NULL` 时**取代** `image_url` |
| `image_urls_count` | `int` | 否 | `image_urls` 的元素个数，0~2；`image_urls` 非 `NULL` 且 count 为 0 表示显式无参考图 |
| `image_url` | `const char*` | 否 | 旧版单张参考图，需为公网可访问的 `http(s)` 图片地址；设置 `image_urls` 时不要再设置 |
| `enhance_prompt` | `int` | 否 | 提示词增强：`-1` = 未设置（服务端默认）、`0` = 关闭、`1` = 开启；只在 `prompt` 路径生效，XX 模型下不发送 |
| `model` | `int` | 否 | 后端模型，取值见 3.5.1；`0` = 未设置（此时默认 `EDITING_VU_V2`） |
| `resolution` | `int` | 否 | 输出分辨率，取值见 3.5.2；`0` = 未设置（服务端默认 720p） |
| `moderation_level` | `int` | 否 | 内容审核级别，取值见 3.6，默认 `TCE_MODERATION_STRICT` |
| `region` | `int` | 否 | 服务区域，见 3.8，默认 `TCE_REGION_CN` |
| `user_sig_provider` | `tce_user_sig_provider` | 是 | userSig 的现取来源，见 3.4；**不再接受静态 userSig** |
| `user_sig_user_data` | `void*` | 否 | 传给 `user_sig_provider` 的上下文指针 |
| `post` | `tce_post_fn` | 否 | 回调投递器，用于把回调切到指定线程，见 6.3 |
| `post_user_data` | `void*` | 否 | 传给 `post` 的上下文指针 |

**说明**：服务接入地址已内置在 SDK 中，无需配置；用 `region` 选择中国大陆或全球后端。
每次请求使用 `rtc_info` 中的应用 ID 与**特效身份**（`effect_user_id`）及其 userSig 进行鉴权；
主播身份不再用于任务管理鉴权。

> ⚠️ **ABI 兼容性**：`struct_size` 按**精确相等**匹配，新增字段后旧版头文件编译出的调用方
> 会因为 `struct_size` 不一致而创建失败。升级到 1.5.0 时必须使用**新的头文件重新编译**，
> 不能只替换动态库。

**创建失败的判定**（返回 `NULL` 的情形）：`struct_size` 不匹配；`app_id` 为空；`room_id` /
`anchor_id` / `effect_user_id` 为空或不符合命名规则；`anchor_id` 与 `effect_user_id` 相同；
未设置 `user_sig_provider` 或 provider 对特效身份返回空；`prompt` 与 `editing_type` 同时设置
或同时未设置；使用 `prompt` 时显式指定了旧版 `model`；`image_url` / `image_urls`
不合法；`editing_type`、`model`、`resolution` 越界。

### 3.3 `tce_rtc_info`

| 字段 | 类型 | 是否必填 | 说明 |
|---|---|---|---|
| `app_id` | `const char*` | 是 | 实时音视频应用的 SDKAppID（数字字符串） |
| `room_id` | `const char*` | 是 | 房间号，需为字符串 |
| `anchor_id` | `const char*` | 是 | 主播身份，即推流使用的用户身份。服务端拉取该路流作为特效处理输入 |
| `effect_user_id` | `const char*` | 是 | 特效画面在房间中的用户身份，由您自行指定，订阅该身份可获得特效画面；**任务管理请求也以该身份鉴权** |

**说明**：`room_id`、`anchor_id`、`effect_user_id` 仅支持字母、数字、下划线与连字符，
长度不超过 32 个字符。userSig 只有一条来源：`user_sig_provider`，按 `user_id` 现取
（任务管理只会用 `effect_user_id` 调用它）；主播身份进房/推流所需的签名由您的 RTC 层自行获取。

> **注意**
> `anchor_id` 与 `effect_user_id` 必须使用不同的身份值：两者相同时，C++ `createEffectClient`
> 会抛出 `TCloudEffectError`、C ABI 返回 `NULL`（创建失败，不建任务、不计费）。两者也不可
> 互换：互换不会被创建期拦截，但任务开播并开始计费后，若约 15 秒内没有视频上行，后端会
> 自动关闭会话，无法获取特效画面。

### 3.4 `tce_user_sig_provider`

```c
typedef const char* (TCE_CALL *tce_user_sig_provider)(void* user_data, const char* user_id);
```

用于按需提供 userSig。它是**唯一的凭证来源**：SDK 会在创建任务时以及**每个请求**发出前
各调用一次（保活请求每 10 秒一次），入参是请求将要使用的身份 —— 任务管理固定传入
`effect_user_id`。

> **注意**
> - 实现必须线程安全 —— 它在 SDK 内部线程上被调用，**不是 UI 线程**。
> - 不得阻塞，不得回调本 SDK。
> - 返回值只在本次调用返回前需要有效，SDK 会自行拷贝；返回 `NULL` 或 `""` 时该次请求以
>   `TCE_ERROR_SIGNATURE_INVALID` 失败。
> - **请勿等到收到 `SIGNATURE_INVALID` 再更换 userSig。** 过期后保活请求将发送失败，
>   服务端随即自动结束任务并停止计费，届时只能重新创建任务。

```cpp
static const char* TCE_CALL provide_sig(void* user_data, const char* user_id) {
    SigCache* cache = static_cast<SigCache*>(user_data);
    return cache->get(user_id);          // 返回缓存值，不要在这里发网络请求
}

opt.user_sig_provider  = &provide_sig;
opt.user_sig_user_data = &sig_cache;
```

### 3.5 `editing_type` 取值

| 枚举成员 | 数值 | 说明 |
|---|---|---|
| `TCE_EDITING_TYPE_STYLE_TRANSFER` | `1` | 风格渲染 |
| `TCE_EDITING_TYPE_VIRTUAL_TRYON` | `2` | 虚拟换衣 |
| `TCE_EDITING_TYPE_SUBJECT_REPLACEMENT` | `3` | 角色替换 |
| `TCE_EDITING_TYPE_BACKGROUND_REPLACEMENT` | `4` | 背景替换 |

> 新协议**不再有 `UNSPECIFIED` 成员**：`0` 表示“未设置”。创建时必须且只能设置
> `prompt` 与 `editing_type` 之一；`tce_client_update_effect` / `tce_client_update_effect_ex`
> 中 `editing_type = 0` 表示沿用当前（或改用 `prompt`）。

#### 3.5.1 `model` 取值

默认为 VU V2；也可显式指定；`0` = 未设置。

| 枚举成员 | 数值 | 协议值 | 说明 |
|---|---|---|---|
| `TCE_MODEL_EDITING_VU_V1` | `1` | `editing_vu_v1` | 旧版模型，不支持 `prompt` |
| `TCE_MODEL_EDITING_VU_V2` | `2` | `editing_vu_v2` | 支持 `prompt` |
| `TCE_MODEL_EDITING_XX_2_2` | `3` | `editing_xx_2_2` | XX 模型，支持 `prompt`，只支持 1 张参考图 |

#### 3.5.2 `resolution` 取值

`0` = 未设置，由服务端决定（默认 720p）。

| 枚举成员 | 数值 | 协议值 | 说明 |
|---|---|---|---|
| `TCE_RESOLUTION_720X1280` | `3` | `720x1280` | 竖屏 720p |
| `TCE_RESOLUTION_1280X720` | `4` | `1280x720` | 横屏 720p |
| `TCE_RESOLUTION_1080X1920` | `5` | `1080x1920` | 竖屏 1080p |
| `TCE_RESOLUTION_1920X1080` | `6` | `1920x1080` | 横屏 1080p |
| `TCE_RESOLUTION_720P`（已废弃） | `1` | `720p` | 兼容旧值 |
| `TCE_RESOLUTION_1080P`（已废弃） | `2` | `1080p` | 兼容旧值 |

### 3.6 `moderation_level` 取值

| 枚举成员 | 数值 | 说明 |
|---|---|---|
| `TCE_MODERATION_STRICT` | `0` | 严格审核（默认） |
| `TCE_MODERATION_OFF` | `1` | 关闭审核 |

**说明**：`TCE_MODERATION_OFF` 可能被服务端调整为严格审核，实际生效的审核策略以服务端为准。
该字段为 `int` 类型，超出范围的取值会导致创建失败（与 Web / Android / iOS 一致）。

### 3.7 示例

```cpp
tce_options opt = {};
opt.struct_size = sizeof(opt);

opt.rtc_info.app_id          = "1400000000";
opt.rtc_info.room_id         = "room_123";
opt.rtc_info.anchor_id       = "push_room_123";
opt.rtc_info.effect_user_id  = "ai_room_123_a1b2";

// 方式二：prompt —— prompt 与 editing_type 二选一
opt.prompt           = "将画面背景变为雪山，保留人物动作";
opt.model            = TCE_MODEL_EDITING_VU_V2;   // 默认为 VU V2；也可显式指定非旧版模型
const char* refs[]   = {"https://example.com/ref-1.png"};  // 选填，0~2 张
opt.image_urls       = refs;
opt.image_urls_count = 1;
opt.enhance_prompt   = 1;                          // -1 未设置 / 0 关闭 / 1 开启
opt.resolution       = TCE_RESOLUTION_1080X1920;      // 选填
opt.moderation_level = TCE_MODERATION_STRICT;

// 方式一：预设场景（旧调用兼容）
// opt.image_url    = "https://example.com/ref.png";
// opt.editing_type = TCE_EDITING_TYPE_VIRTUAL_TRYON;

// 唯一凭证来源：按 userId 现取（查缓存，不阻塞）
opt.user_sig_provider  = &provide_sig;
opt.user_sig_user_data = &sig_cache;

// create 只装配；先挂监听/日志，再 start
tce_client* client = tce_client_create(&opt);
if (client == nullptr) {
    return;   // 参数非法，未触发任何回调
}

tce_client_set_state_listener(client, &on_state, nullptr);
tce_client_set_error_listener(client, &on_error, nullptr);
tce_client_start(client);
```

### 3.8 `region` 取值

| 枚举成员 | 数值 | 说明 |
|---|---|---|
| `TCE_REGION_CN` | `0` | 中国大陆（默认） |
| `TCE_REGION_GLOBAL` | `1` | 全球 |

**说明**：区域只决定访问哪个后端，不作为请求字段下发。超出范围的取值按 `TCE_REGION_CN` 处理。

---

## 4. `tce_client` 句柄对象

### 4.1 监听、日志与启动

监听器与日志通过句柄设置，设置完成后再调用 `tce_client_start()`：

| 接口 | 说明 |
|---|---|
| `tce_client_set_state_listener(client, fn, user_data)` | 状态监听；收到 `TCE_TASK_STATE_ACTIVE` 即已开播并开始计费。传 `NULL` 可清除 |
| `tce_client_set_error_listener(client, fn, user_data)` | 创建期与运行期的错误均通过该回调上报。传 `NULL` 可清除 |
| `tce_client_set_log_listener(client, fn, user_data)` | 诊断日志。传 `NULL` 可清除 |
| `tce_client_start(client)` | 启动建流，返回 `0`；重复调用无副作用；句柄为 `NULL` 或发生异常时返回 `-1` |

```c
typedef void (TCE_CALL *tce_state_listener)(void* user_data, int state);
typedef void (TCE_CALL *tce_error_listener)(void* user_data, int code,
                                            const char* message, const char* detail);
typedef void (TCE_CALL *tce_log_listener)(void* user_data, const char* message);
```

> 日志是一行纯文本。任务创建成功后，每条日志以 `[taskId=<任务号>]` 开头，便于把一次任务的建流、
> 查询、保活、指令串起来，并与服务端日志对齐；建流之前（例如参数提示）不带前缀。

### 4.2 只读信息

| 接口 | 返回类型 | 说明 |
|---|---|---|
| `tce_client_get_task_id(client)` | `const char*` | 任务标识，为不透明字符串，仅用于透传与问题定位；创建前为 `""` |
| `tce_client_get_effect_user_id(client)` | `const char*` | 特效画面在房间中的用户身份，订阅该身份可获得特效画面 |
| `tce_client_get_remaining_seconds(client)` | `long long` | 任务剩余时长（秒）。任务开播前为 `0`，不代表无时长限制 |
| `tce_client_get_state(client)` | `int` | 当前任务状态，取值见第 5 节 |

> - 返回的字符串**在 `tce_client_destroy()` 之前有效**；如需长期保存，请自行拷贝。
> - 句柄为 `NULL` 时，前三个接口分别返回 `""`、`""`、`0`，`tce_client_get_state` 返回 `TCE_TASK_STATE_IDLE`。

当前状态与错误也可通过状态监听器 / 错误监听器获取；如需在界面展示，请在回调中保存最新一份。

### 4.3 `tce_client_update_effect(client, imageUrl, editingType)`

旧版位置参数形式：切换参考图与特效类型。两者通过同一接口下发，可只传其中一项。
新代码请使用 4.3.1 的对象形式 `tce_client_update_effect_ex`；旧版位置参数形式保留兼容。

```c
TCE_API int TCE_CALL tce_client_update_effect(tce_client* client,
                                              const char* image_url,
                                              int editing_type);
```

**参数**

| 参数 | 类型 | 是否必填 | 说明 |
|---|---|---|---|
| `image_url` | `const char*` | 否 | 新的单张参考图，要求同 3.2；传 `NULL` 或 `""` 表示不发送参考图（服务端清空） |
| `editing_type` | `int` | 否 | 新的编辑场景，取值同 3.5；传 `0`（未设置）则沿用当前值 |

**返回值**

| 返回值 | 数值 | 说明 |
|---|---|---|
| `TCE_UPDATE_ACCEPTED` | `0` | 请求已发出，不代表已生效 |
| `TCE_UPDATE_NOT_READY` | `1` | 任务当前不在 `TCE_TASK_STATE_ACTIVE` 状态，请排队重试 |
| `TCE_UPDATE_REJECTED` | `2` | 本地校验未通过（参考图不合法、`editing_type` 越界，或句柄为 `NULL`） |
| `TCE_UPDATE_RELEASED` | `3` | 任务已结束或处于终态 |

判定顺序：先看是否终态（`RELEASED`），再做参考图与 `editing_type` 的本地校验（`REJECTED`），
最后看任务是否已开播（`NOT_READY`），全部通过才发送（`ACCEPTED`）。

> **注意**
> `TCE_UPDATE_ACCEPTED` 仅表示请求已受理；切换结果不另行回调，失败通过错误监听器上报。
> 请勿因未收到回执而重发，以免重复触发切换。切换是否生效以**画面变化**为准。
> 该接口可在回调内安全调用。

```cpp
int result = tce_client_update_effect(client, "https://example.com/ref2.png", 0);
if (result == TCE_UPDATE_NOT_READY) {
    // 任务尚未开播或已结束，请稍后重试
}
```

### 4.3.1 对象形式 `tce_client_update_effect_ex(client, options)`

```c
TCE_API int TCE_CALL tce_client_update_effect_ex(tce_client* client,
                                                 const tce_update_options* options);
```

参数结构体（同样先零初始化，`struct_size == sizeof(tce_update_options)`）：

```c
typedef struct tce_update_options {
    size_t struct_size;
    const char* prompt;
    const char* const* image_urls;
    int image_urls_count;
    int enhance_prompt;   // -1 = 未设置 / 0 = 关闭 / 1 = 开启
    int editing_type;     // 0 = 未设置
} tce_update_options;
```

| 字段 | 类型 | 说明 |
|---|---|---|
| `prompt` | `const char*` | 新的完整编辑要求，非空、不超过 4096 字符；与 `editing_type` 最多设置一个 |
| `editing_type` | `int` | 新的预设场景，取值同 3.5；与 `prompt` 最多设置一个 |
| `image_urls` | `const char* const*` | 新的参考图，最多 2 张（VU V1 与 XX 模型只 1 张）。`NULL` = 不发送参考图（服务端清空）；非 `NULL` 且 count 为 0 = 显式清空；非空数组则替换 |
| `image_urls_count` | `int` | `image_urls` 的元素个数 |
| `enhance_prompt` | `int` | 仅 `prompt` 路径生效；XX 模型下不发送 |

规则：

- `prompt` 与 `editing_type` 最多设置一个；两者都不设置时，沿用上一次生效的编辑要求。
- `image_urls` 的“不传（`NULL`）”表示**清空参考图**，与旧版“不传则保持当前图”不同。
- 修改接口不传 `model`，模型由创建任务时确定。
- 返回值与判定顺序同 4.3。

### 4.4 `tce_client_stop(client)`

结束特效任务并停止计费。幂等、非阻塞、无返回值；结束以状态监听器收到
`TCE_TASK_STATE_ENDED` 为准。句柄为 `NULL` 时为空操作。

```c
tce_client_stop(client);
```

**说明**：`tce_client_stop()` 调用后立即返回，表示结束请求已发出。若请求未能送达，服务端会在
心跳超时后自动结束任务并停止计费。该接口可在回调内安全调用。

> `tce_client_stop()` 只停任务，**不释放句柄**；释放请调用 4.5 的 `tce_client_destroy()`。

### 4.5 `tce_client_destroy(client)`

```c
TCE_API void TCE_CALL tce_client_destroy(tce_client* client);
```

销毁句柄并释放资源。非阻塞，调用约束如下：

- 传 `NULL` 为空操作；
- **不要对同一句柄调用两次**，销毁后也不得再使用该句柄（包括 4.2 中返回的字符串）；
- 返回后**不会再有任何回调**，即使它们已经排进了 `opt.post` 的队列（此时为 no-op）；
- 不等待在途请求：底层线程可能比该调用多存活最多一个请求超时（约 20 秒）。需要在卸载本库
  之前回收线程时，改用 4.6 的 `tce_client_destroy_and_wait()`。

> ⚠️ 建议在回调之外调用 `tce_client_destroy()`（头文件仅声明 `stop` 与 `updateEffect` 可在回调内调用）。

### 4.6 `tce_client_destroy_and_wait(client, timeoutMs)`

```c
TCE_API int TCE_CALL tce_client_destroy_and_wait(tce_client* client, int timeout_ms);
```

销毁句柄，并**阻塞等待**内部工作线程退出。语义与 4.5 相同，多一条"线程已结束"的保证。

| | `tce_client_destroy()` | `tce_client_destroy_and_wait()` |
|---|---|---|
| 是否阻塞 | 否 | 是（最长 `timeout_ms` 毫秒） |
| 返回后是否仍有本库代码在跑 | 可能有，最长一个请求超时 | 返回 1 时没有 |
| 需要它的场景 | 常规退出 | 退出前需要确认工作线程已结束后卸载模块 |

- 返回 `1`：内部线程已完全回收，此后卸载本库是安全的；
- 返回 `0`：等待超时，仍有请求在途。此时**不要**继续卸载本库——线程会在代码页被 unmap
  之后继续执行并崩溃；
- `timeout_ms` 传 0 表示只检查、不等待；传 `NULL` 返回 1；
- **必须在回调之外调用**（它会阻塞）。

> 建议卸载前先 `tce_client_stop()`，让线程届时已经空闲，这个调用通常只需毫秒级；
> 只有在恰好有请求在途时才会等满超时。

---

## 5. 任务状态

### 5.1 客户端状态（`tce_client_get_state` / 状态监听器）

| 枚举成员 | 数值 | 说明 |
|---|---|---|
| `TCE_TASK_STATE_IDLE` | `0` | 未开始 |
| `TCE_TASK_STATE_CREATING` | `1` | 正在创建任务 |
| `TCE_TASK_STATE_INITIALIZING` | `2` | 任务已创建，正在初始化，尚未开播 |
| `TCE_TASK_STATE_ACTIVE` | `3` | 已开播，处于计费中 |
| `TCE_TASK_STATE_ENDING` | `4` | 正在结束 |
| `TCE_TASK_STATE_ENDED` | `5` | 已结束 |
| `TCE_TASK_STATE_FAILED` | `6` | 已失败，原因见错误监听器回调中的 `code` / `message` |

**说明**：`TCE_TASK_STATE_ACTIVE` 表示任务已开播并开始计费（计费只发生在这一个状态），
不代表特效画面已经渲染成功。任务可能由于达到单场时长上限（当前默认 **5 分钟**）、
心跳超时等原因进入 `TCE_TASK_STATE_ENDED`；如需继续使用，请重新创建任务。

> `tce_client_get_state` 是 **C 包装的便利投影**：缓存值在状态回调投递到您的回调时更新；
> 配置了 `tce_options.post` 时，即您的投递任务执行时。C++ 接口不提供状态快照，
> 请在 `onStateChange` 回调里自行保存最后状态。

- 判断“是否计费中”可用 `tce_task_is_billable(state)`；
- 需要日志里的状态名时，可用 `tce_task_state_name(state)`（未知值返回 `""`）。

---

## 6. 错误监听器 `tce_client_set_error_listener`

创建期与运行期的错误统一通过该回调上报。**这是 SDK 唯一的错误通道**。

### 6.1 回调签名

```c
typedef void (TCE_CALL *tce_error_listener)(void* user_data, int code,
                                            const char* message, const char* detail);
```

| 参数 | 类型 | 说明 |
|---|---|---|
| `code` | `int` | 错误码（`tce_error_code` 数值），见第 7 节 |
| `message` | `const char*` | 错误描述，可直接写入日志 |
| `detail` | `const char*` | 原始错误信息（可能含服务端原文），仅用于问题定位，不建议展示给终端用户 |

**说明**：切换特效失败与任务异常结束均为异步发生，同样通过该回调上报。
字符串仅在本次调用内有效，需要留存请自行拷贝。

### 6.2 判断是否可重试

```c
if (tce_error_is_retryable(code)) {
    // 建议稍后重试
}
```

`TCE_ERROR_SERVICE_UNAVAILABLE` 与 `TCE_ERROR_RESOURCE_UNAVAILABLE` 返回 `1`，其余返回 `0`
（未知错误码同样返回 `0`）。

### 6.3 回调线程

默认在 **SDK 内部工作线程**上直接执行。若需要固定到某个线程（UI 线程、游戏循环），请提供
`opt.post`：

```c
typedef void (TCE_CALL *tce_task_fn)(void* task_user_data);
typedef void (TCE_CALL *tce_post_fn)(void* user_data, tce_task_fn task, void* task_user_data);
```

`post` 收到任务后，必须在您选择的线程上**恰好执行一次** `task(task_user_data)`；所有权随指针转移。

---

## 7. 错误码

| 错误码 | 数值 | 说明 | 建议处理 |
|---|---|---|---|
| `TCE_ERROR_INVALID_REQUEST` | `2` | 请求参数不合法，如必填项缺失、格式错误、`editing_type` 不支持、参考图地址不合法 | 检查参数后重试；无需重试相同请求 |
| `TCE_ERROR_SIGNATURE_INVALID` | `1` | 鉴权失败：userSig 无效、已过期，或请求时间戳与服务端偏差过大 | 检查 `tce_user_sig_provider` 是否能为**特效身份**返回有效签名；必要时核对系统时钟 |
| `TCE_ERROR_CONCURRENCY_LIMIT` | `3` | 并发任务数超出限制 | 结束部分任务后重试 |
| `TCE_ERROR_SESSION_NOT_FOUND` | `5` | 任务不存在，可能已结束或被回收 | 重新创建任务 |
| `TCE_ERROR_RESOURCE_UNAVAILABLE` | `4` | 特效资源暂时不可用；或任务在开播前就已结束 | 可稍后重试 / 重新创建 |
| `TCE_ERROR_SERVICE_UNAVAILABLE` | `0` | 服务暂时不可用，未识别的错误均归于此错误码 | 可稍后重试 |

**说明**：当前版本可能产生的错误码为上表所列；未识别的服务端错误统一映射为
`TCE_ERROR_SERVICE_UNAVAILABLE`。枚举中的 `TCE_ERROR_CAMERA_PERMISSION_DENIED`（`6`）与
`TCE_ERROR_MEDIA_ERROR`（`7`）属于媒体 / 实时链路，**本 SDK 的任务管理接口不会产生**；保留数值是为了
与 Web / Android / iOS 的错误码契约逐字一致。

---

## 8. 枚举与常量

| 类型 / 接口 | 说明 |
|---|---|
| `tce_task_state` | 客户端任务状态（数值即对外契约，跨端一致） |
| `tce_editing_type` | 编辑场景枚举（数值即对外契约；`0` = 未设置，无 `UNSPECIFIED` 成员） |
| `tce_model` | 后端模型枚举（数值即对外契约；`0` = 未设置） |
| `tce_resolution` | 输出分辨率枚举（数值即对外契约；`0` = 未设置） |
| `tce_moderation_level` | 内容审核级别枚举（数值即对外契约） |
| `tce_region` | 服务区域枚举（数值即对外契约） |
| `tce_update_result` | `tce_client_update_effect` / `_ex` 返回值枚举 |
| `tce_error_code` | 错误码枚举 |
| `tce_options` / `tce_rtc_info` | 创建参数结构体（零初始化后使用） |
| `tce_update_options` | `tce_client_update_effect_ex` 的对象参数结构体（零初始化后使用） |
| `tce_client` | 不透明句柄 |
| `tce_state_listener` / `tce_error_listener` / `tce_log_listener` | 回调函数类型 |
| `tce_user_sig_provider` | userSig 现取函数类型 |
| `tce_post_fn` / `tce_task_fn` | 回调投递器与延迟任务类型 |
| `tce_task_is_billable(int state)` | 状态是否处于计费中 |
| `tce_error_is_retryable(int code)` | 错误码是否建议重试 |
| `tce_task_state_name(int state)` | 状态 → 名字（`active` 等），未知返回 `""` |
| `tce_editing_type_name(int editing_type)` | 编辑场景 → 名字（`virtual_tryon` 等），未知或 `0` 返回 `""` |
| `tce_model_name(int model)` | 模型 → 协议值（`editing_vu_v2` 等），未知或 `0` 返回 `""` |
| `tce_resolution_name(int resolution)` | 分辨率 → 协议值（`1080p` 等），未知或 `0` 返回 `""` |
| `tce_moderation_level_name(int level)` | 审核级别 → 名字（`strict` / `off`），未知返回 `""` |
| `tce_region_name(int region)` | 服务区域 → 名字（`cn` / `global`），未知返回 `""` |
| `tce_update_result_name(int result)` | 指令结果 → 名字（`ACCEPTED` 等），未知返回 `""` |
| `tce_error_code_name(int code)` | 错误码 → 名字（`SERVICE_UNAVAILABLE` 等），未知返回 `""` |
| `tce_version(void)` | 库版本号，如 `"1.6.0"` |

---

## 9. 实时链路入口

头文件 `tcloudeffect_realtime.hpp`，命名与任务管理接口一致（全局命名空间、`TCloudEffect` 前缀）。
与 Android / iOS 的 realtime 接口**同名同义**，状态枚举数值也是跨端契约。

> 只在**静态库**里提供；构建时需要 `-DTCE_WITH_TRTC=ON -DTRTC_ROOT=<TRTC SDK 目录>`。
> 未启用时编成 stub：任务管理照常可用，`start()` 会以 `MEDIA_ERROR` 失败。

### 9.1 入口

```cpp
static std::unique_ptr<TCloudEffectRealtimeClient> createRealtimeClient(
    TCloudEffectRealtimeOptions options);      // 参数非法抛 TCloudEffectError

static const char* getVersion();               // 例如 "1.6.0"
```

创建是**同步**的，只做装配、不启动，也**不触发任何回调**。校验规则与任务管理接口一致：
`appId` / `roomId` / `anchorId` / `effectUserId` 必填、`anchorId ≠ effectUserId`、
`userSigProvider` 必须存在。

### 9.2 `TCloudEffectRealtimeOptions`

构造函数**必须**传入 `TCloudEffectRtcInfo`（它携带 `userSigProvider`，进房与任务管理共用）：

```cpp
TCloudEffectRealtimeOptions opt(rtc);          // 唯一必填项
opt.setImageUrl("https://…/ref.png")           // 空 = 先只进房推流，等 updateEffect 才建任务
   .setEditingType(TCloudEffectEditingType::VIRTUAL_TRYON)
   .setModerationLevel(TCloudEffectModerationLevel::STRICT)
   .setRegion(TCloudEffectRegion::CN)          // 可选；默认为中国大陆
   .setVideoProfile({1280, 720, 24, 1600});

// 方式一：把原生窗口交给 SDK，由它来采集与渲染
opt.setVideoContainer(resultView);             // AI 结果渲染到这里（Windows 传 HWND）
opt.setCameraContainer(previewView);           // 本地摄像头预览（可选，不给就只采集不预览）

// 也可以改用 prompt：setPrompt + setModel，二选一，不要同时 setEditingType
// opt.setPrompt("将画面背景变为雪山，保留人物动作")
//    .setModel(TCloudEffectModel::EDITING_VU_V2);
```

| 方法 | 默认值 | 说明 |
|---|---|---|
| `setImageUrl(std::string)` | `""` | 空串表示不预置参考图 |
| `setImageUrls(std::vector<std::string>)` | 空 | 新多图形式（`EDITING_VU_V2` 下 0~2 张，VU V1 与 XX 模型只 1 张），设置后覆盖 `setImageUrl` |
| `setPrompt(std::string)` | `""` | 自然语言提示词，与 `setEditingType` 二选一 |
| `setEditingType(...)` | 未设置 | 与 `setPrompt` 二选一；**未设置是合法的**（使用 `prompt` 时保持未设置） |
| `setEnhancePrompt(std::optional<bool>)` | 未设置 | 提示词增强，仅 `prompt` 路径生效 |
| `setModel(...)` | 未设置 | 后端模型；默认为 VU V2；也可显式指定非旧版模型 |
| `setResolution(...)` | 未设置 | 输出分辨率；未设置由服务端决定（720p） |
| `setModerationLevel(...)` | `STRICT` | 只有 `STRICT` / `OFF` |
| `setRegion(...)` | `CN` | 与任务管理接口、Android / iOS 一致；海外业务显式传 `GLOBAL` |
| `setUseSubCloud(bool)` | `true` | 是否使用 TRTC 子实例；默认不影响宿主自身的 TRTC 主实例，仅确认宿主不使用主实例时可设为 `false` |
| `setVideoProfile(...)` | `1280×720@24`, 1600 kbps | 发布参数；`bitrate` 默认 1600，传 0 时回退按 1600 kbps 处理（不做自适应） |
| `setVideoContainer(TCloudEffectNativeView)` | `nullptr` | **方式一**：AI 结果的渲染目标。Windows 传 `HWND`、macOS 传 `NSView *`；传空则结果帧只走 `setResultStreamListener()` |
| `setCameraContainer(TCloudEffectNativeView)` | `nullptr` | **方式一**：本地摄像头预览目标。**可选**：不提供就只采集、不在本地预览 |
| `setCallbackDispatcher(...)` | 未设置 | 类型同任务管理接口 `CallbackDispatcher`；不设时回调跑在库的工作线程 |

`getRtcInfo()` / `getImageUrl()` / `getImageUrls()` / `getPrompt()` / `getEnhancePrompt()` /
`getModel()` / `getResolution()` / `getEditingType()` / `getModerationLevel()` / `getRegion()` /
`getUseSubCloud()` / `getVideoProfile()` / `getVideoContainer()` / `getCameraContainer()` /
`getCallbackDispatcher()` 为对应只读访问；可选字段的 getter 返回
`std::optional`。

> `TCloudEffectNativeView` 是 `void *` 的别名：Windows 上传 `HWND`、macOS 上传 `NSView *`。
> 与 Android 的 `ViewGroup`、iOS 的 `UIView` 同义，命名沿用 iOS 的
> `videoContainer`（结果渲染）/ `cameraContainer`（本地预览）语义。

### 9.3 `createCameraInput(profile, withAudio = false)`

```cpp
TCloudEffectCameraInput createCameraInput(const TCloudEffectVideoProfile& profile,
                                          bool withAudio = false);
```

方式一：声明由 SDK 托管摄像头采集。帧由 SDK 内部从摄像头取得、编码后直接上行，宿主不参与逐帧处理。

| 要点 | 说明 |
|---|---|
| 时机 | `start()` **之前**调用；`start()` 使用这里的 profile 与音频开关 |
| `withAudio` | 默认 `false`，与 Android / iOS 一致：为 `false` 时不接管麦克风，也不需要麦克风权限 |
| 互斥 | 与 `createExternalInput(...)` **只能选其一**：TRTC 的自定义采集与自带摄像头采集互斥；后调用者生效 |
| 渲染 | `options.setVideoContainer(...)` 提供了窗口时由 SDK 直接渲染，**不再逐帧回调**结果；不提供则结果帧只走 `setResultStreamListener()` |
| 设备独占 | 摄像头是**设备级独占**的：宿主若已在使用摄像头，SDK 打开会失败（TRTC 的设备相关 API 以最后一次调用为准） |
| 权限 | SDK 不代宿主申请权限，需宿主自行处理 |
| 所有权 | 句柄**不持有** client；client 必须比句柄活得久 |

`TCloudEffectCameraInput` 的方法：

| 方法 | 说明 |
|---|---|
| `start()` | 转发到 `client.start()`（幂等）；真正打开摄像头从这一刻开始 |
| `deactivate()` | 停止摄像头采集（不再有上行画面）；**不影响已建任务与计费**。之后句柄 `isActive() == false` |
| `isActive()` | 句柄是否绑定到 client |

```cpp
auto camera = client->createCameraInput({1280, 720, 24, 1600}, /*withAudio=*/true);
camera.start();          // 等价于 client->start()，两种写法都可用
```

### 9.4 `createExternalInput(profile, withAudio = false)`

```cpp
TCloudEffectExternalInput createExternalInput(const TCloudEffectVideoProfile& profile,
                                             bool withAudio = false);
```

| 要点 | 说明 |
|---|---|
| 时机 | `start()` **之前**调用；`start()` 使用这里的 profile 与音频开关 |
| `withAudio` | 默认 `false`，与 Android 一致：不显式要求就不接管麦克风；为 `false` 时 `pushAudioFrame` 被丢弃 |
| 互斥 | 与 `createCameraInput(...)` **只能选其一**：TRTC 的自定义采集与自带摄像头采集互斥；后调用者生效 |
| 所有权 | 句柄**不持有** client；client 必须比句柄活得久 |
| 空句柄 | 默认构造的句柄 `isActive() == false`，push 是 no-op，可安全放成成员变量 |

`TCloudEffectExternalInput` 的方法：

| 方法 | 说明 |
|---|---|
| `pushVideoFrame(const TCloudEffectVideoFrame&)` | 推一帧；返回后缓冲即可复用（库内部深拷贝） |
| `pushAudioFrame(const TCloudEffectAudioFrame&)` | 推一帧音频；仅 `withAudio = true` 时生效 |
| `deactivate()` | 停止推帧；之后 push 变 no-op，句柄可安全销毁 |
| `isActive()` | 句柄是否绑定到 client |

### 9.5 `TCloudEffectRealtimeClient`

**监听器（必须在 `start()` 之前注册）**

| 方法 | 说明 |
|---|---|
| `setOnStateChangeListener(OnStateChangeListener)` | `void(TCloudEffectRealtimeState)` |
| `setOnErrorListener(OnErrorListener)` | `void(const std::string& message, const TCloudEffectError&)`，签名同任务管理接口 |
| `setLogger(Logger)` | `void(const std::string&)`，库内日志 |
| `setResultStreamListener(TCloudEffectResultStreamListener)` | `{onVideoFrame, onAudioFrame}`，两个字段可只设一个；都不设则链路仍跑，只是没有帧出来 |

**生命周期**

| 方法 | 说明 |
|---|---|
| `start(const TCloudEffectVideoProfile& = {})` | 异步：进房（`anchorId`）→ 等首帧 → 开推 → 建任务 → 订阅 `effectUserId` → `LIVE`。`profile` 的 width/height 均 > 0 时覆盖已有发布参数；**不传参时使用默认 `1280×720@24, 1600 kbps`，会覆盖之前 `createExternalInput` / `setVideoProfile` 设的值**——要沿用请把同一 profile 再传给 `start(profile)` |
| `stop()` | 停订阅 → 结束任务（停计费）→ 停推 → 退房。幂等、非阻塞 |
| `destroy()` | 只释放，不等待；之后不再有任何回调 |
| `destroyAndWait(int timeoutMs)` → `bool` | 释放，并同步等已排队的任务执行完（内部推一个栅栏任务）；**宿主卸载模块前必须调**。⚠️ `timeoutMs` 当前未生效，**恒返回 `true`**——与任务管理的 `TCloudEffectClient::destroyAndWait` 不同（那个会真正等待线程、超时返回 `false`） |

**数据入口**

| 方法 | 说明 |
|---|---|
| `createCameraInput(profile, withAudio = false)` → `TCloudEffectCameraInput` | **方式一**：声明由 SDK 托管摄像头（+麦克风）采集，见 9.3 |
| `createExternalInput(profile, withAudio = false)` → `TCloudEffectExternalInput` | **方式三**：建外部输入句柄，见 9.4 |
| `pushVideoFrame(const TCloudEffectVideoFrame&)` | 首帧到达把状态从 `IDLE` 推到 `CAPTURING`；可在采集线程直接调 |
| `pushAudioFrame(const TCloudEffectAudioFrame&)` | s16 交错；未开音频时直接丢弃 |

**控制**

| 方法 | 说明 |
|---|---|
| `updateEffect(imageUrl, editingType = std::nullopt)` / `updateEffect(const TCloudEffectUpdateOptions&)` → `TCloudEffectUpdateResult` | 换图 / 换编辑要求。**未 `LIVE` 时内部排队**。特殊用法：创建时 `imageUrl` 为空、首次调用传非空 URL → 在**这一刻**才建任务（此时才开始计费） |
| `clearEffect()` | 结束特效任务但保持进房与推流，画面回到原始、停止计费 |

**只读**

| 方法 | 说明 |
|---|---|
| `getState()` | 状态快照（实时链路**有**快照，与任务管理不同） |
| `getEffectUserId()` | 特效画面身份（库内部已订阅它） |
| `getTaskId()` | 任务标识；建任务前为 `""` |
| `getRemainingSeconds()` | 剩余秒数；开播前为 `0` |
| `getStats()` → `Stats` | `sentFrames` / `droppedFrames` / `resultFrames` / `rttMs` / `lossPermille` |

### 9.6 帧与参数结构

```cpp
enum class TCloudEffectPixelFormat : int { I420 = 0, NV12 = 1, BGRA = 2, RGBA = 3 };

struct TCloudEffectVideoFrame {
    const uint8_t* data[4];    // I420: Y/U/V 三平面；BGRA / RGBA: 单平面打包；NV12 枚举保留但输入不支持
    uint32_t linesize[4];      // 每平面行字节数；传 0 时：I420 的 Y=width、U/V=width/2；BGRA/RGBA=width×4
    uint32_t width, height;
    TCloudEffectPixelFormat format = TCloudEffectPixelFormat::I420;
    int64_t timestampMs;       // 单调时钟毫秒；输入传 0 = 库自己打时间戳
};

struct TCloudEffectAudioFrame {  // PCM s16 交错
    const int16_t* samples;
    uint32_t framesPerChannel;   // = 总采样数 / channels
    uint32_t sampleRate = 48000;
    uint32_t channels = 2;
    int64_t timestampMs;
};

struct TCloudEffectVideoProfile { uint32_t width = 1280, height = 720, frameRate = 24, bitrate = 1600; };
```

**像素格式支持**：

- **输入**（`pushVideoFrame`）：只接受 `I420`（宽高须为偶数且 U/V 平面非空）、`BGRA`、`RGBA`；
  传入 `NV12` 会被**丢弃并记日志**。
- **输出**（`onVideoFrame`）：可能为 `I420` / `BGRA` / `RGBA`，具体格式视采集与编码路径而定，请以 `frame.format` 为准。

**输入与输出共用这两个结构**，区别在生命周期：

- **输入**：库内部拷贝，`pushVideoFrame` 返回后宿主可立刻复用缓冲。
- **输出**：**借用语义**，只在回调期间有效；回调返回后指针失效，需要留存必须自己拷。

### 9.7 状态机 `TCloudEffectRealtimeState`

| 枚举成员 | 数值 | 说明 |
|---|---|---|
| `IDLE` | `0` | 未启动 |
| `CAPTURING` | `1` | 已收到首帧本地画面 |
| `CONNECTING` | `2` | 进房 / 开推中 |
| `CREATING` | `3` | 建特效任务中 |
| `LIVE` | `4` | 任务已开播（**计费起点**）；结果流在后台订阅，订阅成功不改变状态，超时通过错误监听器上报 `MEDIA_ERROR` |
| `ENDING` | `5` | 结束中 |
| `ENDED` | `6` | 已结束 |
| `FAILED` | `7` | 失败，原因见错误监听器 |

- `LIVE` 只表示任务已开播并开始计费，**不保证订阅已建立，也不保证第一帧已经到达**宿主。
- 状态名用 `TCloudEffectRealtimeStateName(state)`（`"live"` 等，未知返回 `""`）。
- 与任务管理的 `TCE_TASK_STATE_*`（7 态）**不是同一个枚举**，不要互相映射。

### 9.8 日志与错误

```cpp
// 把库内日志接到宿主的日志系统（OBS 用 blog）；传 nullptr 恢复默认 stderr
void TCloudEffectRealtimeSetLogSink(void (*sink)(int level, const char* message));
// level: 0 = info, 1 = warn, 2 = error
```

错误类型与错误码完全复用任务管理接口（`TCloudEffectError`、`TCE_ERROR_*`），本链路额外会产生
`TCE_ERROR_MEDIA_ERROR`（推流/取流异常、stub 构建下 `start()` 失败）。

### 9.9 与任务管理入口的差异（速查）

| | 实时链路入口 | 任务管理入口 |
|---|---|---|
| 头文件 | `tcloudeffect_realtime.hpp` | `tcloud_effect.hpp` / `.h` |
| 谁进房推流 | SDK | 接入方 |
| 谁采集 | 方式一：SDK（`createCameraInput`）；方式三：接入方喂帧 | 接入方 |
| 谁渲染 | 方式一：SDK（`setVideoContainer`）；方式三：接入方收帧后自行渲染 | 接入方 |
| 状态枚举 | `TCloudEffectRealtimeState`（8 态，含 `CAPTURING` / `LIVE`） | `TCE_TASK_STATE_*`（7 态） |
| 状态快照 | `getState()` 有 | C++ 无（需自己记） |
| 结束任务但不退房 | `clearEffect()` | — |
| 依赖 TRTC | 链接期可缺（退化为 stub） | 不需要 |
| 交付形态 | 仅静态库 | 静态库 + dll（C ABI） |

---

## 10. 更新日志

| 日期 | 版本 | 说明 |
|---|---|---|
| 2026-12-30 | 1.6.0 | 新增 XX 模型 `editing_xx_2_2`（枚举值 `3`）：支持 `prompt` 与预设场景、只支持 1 张参考图、没有提示词增强；输出分辨率按采集画面方向转成 WxH 像素对（720p → `1280x720` / `720x1280`，1080p → `1920x1088` / `1088x1920`）；提示词长度上限调整为 4096 字符（4K）；新增「方式一：全链路快速接入」，SDK 托管摄像头采集与结果渲染（`createCameraInput` / `setVideoContainer` / `setCameraContainer`）；Windows 交付支持 x64 / Win32 与 Demo。；新增显式方向分辨率：`TCloudEffectResolution` 支持 `720x1280`（竖屏 720p）、`1280x720`（横屏 720p）、`1080x1920`（竖屏 1080p）、`1920x1080`（横屏 1080p）；`TCloudEffectClient` 与 `TCloudEffectRealtimeClient` 统一按显式值映射（VU 模型折叠为 `720p` / `1080p`，XX 模型发送对应像素对，1080 档对齐 `1088x1920` / `1920x1088`）；旧值 `P720` / `P1080` 已废弃但仍保持原有行为。|
| 2026-12-28 | 1.5.0 | 新增 `prompt` / `imageUrls` / `enhancePrompt` / `model` / `resolution`，与 `editingType` 二选一，参考图只接受 http(s) URL，`ImageUrls` 不传表示清空参考图；C ABI 新增 `tce_options` 字段与 `tce_update_options` / `tce_client_update_effect_ex`（`struct_size` 精确匹配，需用新头文件重新编译）；SDK 默认模型调整为 `editing_vu_v2`（未设置 `model` 时生效，显式 `EDITING_VU_V1` 保持旧行为）；实时链路默认使用 TRTC 子实例（`useSubCloud`，默认 `true`），不占用宿主 TRTC 主实例。 |
| 2026-11-26 | 1.4.1 | 文档：新增「接入方式与两条链路」章节，明确控制面职责与 `effectUserId` 交接点，并补充控制面接入时序图；新增第 9 节「实时链路（方式 A）」——入口、Options、外部输入句柄、客户端方法、帧结构、8 态状态机、日志与错误、与控制面差异速查，第 1 节概览补充实时链路入口表。未变更接口与行为。 |
| 2026-11-25 | 1.4.0 | 对齐 Web / Android / iOS 1.4.0：移除静态 userSig（`user_sig_provider` 改为必填）、控制面鉴权身份改为特效身份、强制 `anchor_id` 与 `effect_user_id` 不同、补齐媒体错误码与公开枚举名字转换函数、启动时记录生效区域。**新增 C++ 主接口（仅静态库）**，`tce_*` C ABI 保留为薄包装；移除排障用 endpoint 覆盖项；demo 改为静态链接 C++ 接口。 |
| 2026-11-20 | 1.0.0 | 首个版本：公开 C ABI（`tcloud_effect.h`）、任务状态机、轮询与保活、状态/错误/日志回调、错误码映射与诊断日志。Windows 版本发布。 |

> 接口契约与同批次的 Android / Web / iOS SDK 保持一致，便于跨端对齐协议行为。
