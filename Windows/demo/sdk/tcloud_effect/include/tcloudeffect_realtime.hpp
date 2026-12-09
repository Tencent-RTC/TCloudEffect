/*
 * tcloudeffect_realtime.hpp
 * -----------------------------------------------------------------------------
 * 云特效「实时链路」C++ 接口 —— 与 Android 的 TCloudEffectRealtime 逐词对齐。
 *
 * 职责边界（很重要）：
 *   本库**只做数据管道** —— 视频帧进、音频帧进 → 云端特效 → AI 后的视频/音频帧出。
 *   它不知道也不关心宿主拿到帧之后做什么（本地预览、编码、合成、丢弃都行）。
 *   库内不做采集、不做渲染、不依赖任何 UI 框架，也不依赖 OBS。
 *
 * 与 Android 的对应：
 *   TCloudEffectRealtime.createRealtimeClient(options)  → TCloudEffectRealtime::createRealtimeClient()
 *   client.createExternalInput(profile[, withAudio])    → client.createExternalInput(profile, withAudio)
 *   input.pushVideoFrame / pushAudioFrame               → 同名（句柄上；client 上也有等价方法）
 *   client.setResultStreamListener(...)                 → client.setResultStreamListener({...})
 *   TCloudEffectRealtimeState                           → TCloudEffectRealtimeState（数值一致）
 *   TCloudEffectVideoFrame / AudioFrame                 → 同名同字段
 *
 * 两条链路的分工（Android 集成文档 1.3）：
 *   - 控制面（tcloud_effect.hpp）：只管建任务，RTC 由调用方维护 = 方式 B；
 *   - 实时链路（本头文件）：库内置 RTC，调用方只喂帧收帧 = 方式 A。
 *   两者共用同一份控制面实现，行为不会漂移。
 *
 * 命名沿用控制面 SDK 的风格（全局命名空间、TCloudEffect 前缀），不放 namespace。
 * -----------------------------------------------------------------------------
 */

#ifndef TCLOUD_EFFECT_REALTIME_HPP
#define TCLOUD_EFFECT_REALTIME_HPP

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

/* 复用控制面的错误类型、编辑类型、审核级别、区域、RTC 凭证结构 */
#include "tcloud_effect.hpp"

/* --------------------------------------------------------------- 状态 */

/**
 * 实时链路状态。**数值是跨端契约**，与 Web / Android / iOS 完全一致，不要改。
 *
 * LIVE 表示特效任务已开播（计费起点）且结果流已订阅，不保证第一帧已经到达宿主。
 */
enum class TCloudEffectRealtimeState : int {
	IDLE = 0,      /**< 未启动 */
	CAPTURING = 1,  /**< 已收到首帧本地画面 */
	CONNECTING = 2, /**< 进房 / 开推中 */
	CREATING = 3,   /**< 建特效任务中 */
	LIVE = 4,       /**< 任务开播且已订阅（计费起点） */
	ENDING = 5,     /**< 结束中 */
	ENDED = 6,      /**< 已结束 */
	FAILED = 7      /**< 失败 */
};

/** 线名（"idle" / "live" ...）；未知值返回 ""。Never nullptr。 */
const char *TCloudEffectRealtimeStateName(TCloudEffectRealtimeState state);

/** 库内日志级别：0 = info，1 = warn，2 = error */
using TCloudEffectRealtimeLogSink = void (*)(int level, const char *message);

/** 把库内日志接到宿主（OBS 用 blog）。传 nullptr 恢复默认 stderr。 */
void TCloudEffectRealtimeSetLogSink(TCloudEffectRealtimeLogSink sink);

/* ---------------------------------------------------------------- 帧 */

/** 像素格式。I420 对应 OBS 的 VIDEO_FORMAT_I420，NV12 对应摄像头默认输出。 */
enum class TCloudEffectPixelFormat : int {
	I420 = 0, /**< 三平面：Y、U、V */
	NV12 = 1, /**< 两平面：Y、UV 交错 */
	BGRA = 2  /**< 单平面打包 */
};

/**
 * 一帧视频。**输入和输出共用这个类型**（与 Android 一致）。
 *
 * 输入方向：库内部会拷贝，`pushVideoFrame()` 返回后宿主可立刻复用缓冲。
 * 输出方向：**借用语义** —— 只在回调期间有效，回调返回后指针失效；
 *           宿主若要留存（例如送给编码器/渲染线程）必须自己拷一份。
 */
struct TCloudEffectVideoFrame {
	const uint8_t *data[4] = {nullptr, nullptr, nullptr, nullptr};
	uint32_t linesize[4] = {0, 0, 0, 0}; /**< 每平面行字节数；传 0 表示等于 width */
	uint32_t width = 0;
	uint32_t height = 0;
	TCloudEffectPixelFormat format = TCloudEffectPixelFormat::I420;
	/** 单调时钟毫秒；输入时传 0 表示由库自己打时间戳 */
	int64_t timestampMs = 0;
};

/** 一帧音频。PCM **s16 交错**（与 TRTC 音频帧一致），输入输出共用。 */
struct TCloudEffectAudioFrame {
	const int16_t *samples = nullptr;
	uint32_t framesPerChannel = 0; /**< 每声道采样数（= 总采样数 / channels） */
	uint32_t sampleRate = 48000;
	uint32_t channels = 2;
	int64_t timestampMs = 0;
};

/** 发布参数。默认对齐手机直播常见档位。 */
struct TCloudEffectVideoProfile {
	uint32_t width = 1280;
	uint32_t height = 720;
	uint32_t frameRate = 24; /**< 与 Android / iOS 同名 */
	uint32_t bitrate = 1600; /**< kbps；0 = 交给 TRTC 自适应 */
};

/* ------------------------------------------------------------ 创建参数 */

/**
 * 实时链路参数（fluent setter，风格同 tcloud_effect.hpp）。
 *
 * 唯一必填项是 `rtcInfo`：它同时携带凭证来源（userSigProvider），进房与控制面共用 ——
 * 这正是 Android `TCloudEffectRealtimeOptions.setRtcInfo()` 的语义。
 */
class TCloudEffectRealtimeOptions {
public:
	using CallbackDispatcher = TCloudEffectOptions::CallbackDispatcher;

	explicit TCloudEffectRealtimeOptions(TCloudEffectRtcInfo rtcInfo);

	TCloudEffectRealtimeOptions &setRtcInfo(TCloudEffectRtcInfo value);
	TCloudEffectRealtimeOptions &setImageUrl(std::string value);
	TCloudEffectRealtimeOptions &setEditingType(TCloudEffectEditingType value);
	TCloudEffectRealtimeOptions &setModerationLevel(TCloudEffectModerationLevel value);
	TCloudEffectRealtimeOptions &setRegion(TCloudEffectRegion value);
	TCloudEffectRealtimeOptions &setVideoProfile(TCloudEffectVideoProfile value);

	/**
	 * 回调派发器。不设置时回调跑在库的工作线程上；宿主应尽量提供
	 * （OBS 用 obs_queue_task(OBS_TASK_UI, ...)），否则状态回调里不能碰 UI。
	 */
	TCloudEffectRealtimeOptions &setCallbackDispatcher(CallbackDispatcher dispatcher);

	const TCloudEffectRtcInfo &getRtcInfo() const noexcept { return rtcInfo_; }
	const std::string &getImageUrl() const noexcept { return imageUrl_; }
	TCloudEffectEditingType getEditingType() const noexcept { return editingType_; }
	TCloudEffectModerationLevel getModerationLevel() const noexcept { return moderationLevel_; }
	TCloudEffectRegion getRegion() const noexcept { return region_; }
	const TCloudEffectVideoProfile &getVideoProfile() const noexcept { return profile_; }
	const CallbackDispatcher &getCallbackDispatcher() const noexcept { return dispatcher_; }

private:
	TCloudEffectRtcInfo rtcInfo_;
	std::string imageUrl_;
	TCloudEffectEditingType editingType_ = TCloudEffectEditingType::VIRTUAL_TRYON;
	TCloudEffectModerationLevel moderationLevel_ = TCloudEffectModerationLevel::STRICT;
	/** 服务区域：默认中国大陆，与控制面及 Android / iOS 保持一致。 */
	TCloudEffectRegion region_ = TCloudEffectRegion::CN;
	TCloudEffectVideoProfile profile_;
	CallbackDispatcher dispatcher_;
};

/**
 * 结果流监听器（对应 Android 的 `setResultStreamListener`）。
 * 两个字段都可以只设一个；都不设则链路仍会跑，只是没有帧出来。
 */
struct TCloudEffectResultStreamListener {
	std::function<void(const TCloudEffectVideoFrame &frame)> onVideoFrame;
	std::function<void(const TCloudEffectAudioFrame &frame)> onAudioFrame;
};

/* -------------------------------------------------------------- 客户端 */

/**
 * 实时链路客户端：帧进 / 帧出。
 *
 * 线程模型（与 tcloud_effect 一致）：
 *   - 所有公开方法线程安全，且**不会阻塞**在网络或渲染上；
 *   - `pushVideoFrame` / `pushAudioFrame` 可在采集线程直接调，内部有界队列满了丢最旧；
 *   - 结果帧借用语义，见 `TCloudEffectVideoFrame` 的注释。
 */
class TCloudEffectRealtimeClient;

/**
 * 外部输入句柄（对齐 Android / iOS 的 `TCloudEffectExternalInput`）。
 *
 * 用法与 Android 一致：
 *
 *     auto input = client->createExternalInput({1280, 720, 24, 1600}, true);
 *     client->start();
 *     input.pushVideoFrame(frame);     // 采集线程每帧
 *     input.pushAudioFrame(audio);     // withAudio=true 时
 *
 * ⚠️ 句柄不持有 client 的所有权：**client 必须比句柄活得久**。会话结束后调 `deactivate()`。
 */
class TCloudEffectExternalInput {
public:
	/** 空句柄（isActive() == false，push 是 no-op）。方便宿主把它放成成员变量。 */
	TCloudEffectExternalInput() = default;

	/** 推一帧视频（I420/NV12/BGRA）。返回后缓冲即可复用（库内部深拷贝）。 */
	void pushVideoFrame(const TCloudEffectVideoFrame &frame);
	/** 推一帧音频（s16 交错）。仅在 `createExternalInput(..., withAudio=true)` 时生效。 */
	void pushAudioFrame(const TCloudEffectAudioFrame &frame);
	/** 停止推帧。之后 push 变成 no-op；句柄可安全销毁。 */
	void deactivate();

	bool isActive() const noexcept { return client_ != nullptr; }

private:
	friend class TCloudEffectRealtimeClient;
	explicit TCloudEffectExternalInput(TCloudEffectRealtimeClient *client) : client_(client) {}
	TCloudEffectRealtimeClient *client_ = nullptr;
};

class TCloudEffectRealtimeClient {
public:
	using OnStateChangeListener = std::function<void(TCloudEffectRealtimeState state)>;
	using OnErrorListener = std::function<void(const std::string &message, const TCloudEffectError &error)>;
	using Logger = std::function<void(const std::string &message)>;

	~TCloudEffectRealtimeClient();

	TCloudEffectRealtimeClient(const TCloudEffectRealtimeClient &) = delete;
	TCloudEffectRealtimeClient &operator=(const TCloudEffectRealtimeClient &) = delete;

	/* ---- 监听器：必须在 start() 之前注册，保证不漏事件 ---- */
	TCloudEffectRealtimeClient &setOnStateChangeListener(OnStateChangeListener listener);
	TCloudEffectRealtimeClient &setOnErrorListener(OnErrorListener listener);
	TCloudEffectRealtimeClient &setLogger(Logger logger);
	/** 等价于 Android 的 setResultStreamListener。设置后库不再做任何"渲染"（本来也不做）。 */
	TCloudEffectRealtimeClient &setResultStreamListener(TCloudEffectResultStreamListener listener);

	/* ---- 生命周期 ---- */

	/**
	 * 创建外部输入（对齐 Android / iOS）：视频参数 + 是否向云端送音频。
	 *
	 * - 调用后 `start()` 就使用这里的 profile / audio 开关；
	 * - 视频帧从返回的句柄 `pushVideoFrame()` 送（也可以用 client 上的同名方法，二者等价）；
	 * - `withAudio` 默认 false，与 Android 一致：不显式要求就不接管麦克风。
	 *
	 * ⚠️ 句柄不持有 client 所有权，client 必须比句柄活得久。
	 */
	TCloudEffectExternalInput createExternalInput(const TCloudEffectVideoProfile &profile,
						      bool withAudio = false);

	/**
	 * 启动：进房(anchorId) → 等首帧 → 开推 → 建任务 → 订阅 effectUserId → LIVE。
	 * 异步；成功以状态进入 LIVE 为准，失败只走 error listener。
	 *
	 * `profile` 覆盖 createExternalInput / options 里的发布参数，传默认值即沿用。
	 */
	TCloudEffectRealtimeClient &start(const TCloudEffectVideoProfile &profile =
						  TCloudEffectVideoProfile());

	/** 停订阅 → 结束任务（停计费）→ 停推 → 退房。幂等、非阻塞。 */
	void stop();

	/** 只释放，不等待。之后不再有任何回调。 */
	void destroy();

	/** 释放并等待内部线程退出（宿主卸载模块前必须调，例如 OBS 的 dlclose）。 */
	bool destroyAndWait(int timeoutMs);

	/* ---- 数据入口 ---- */

	/** 推一帧本地画面；首帧到达把状态从 IDLE 推到 CAPTURING。 */
	void pushVideoFrame(const TCloudEffectVideoFrame &frame);
	/** 推一帧麦克风 PCM（s16 交错）；audioEnabled=false 时直接丢弃。 */
	void pushAudioFrame(const TCloudEffectAudioFrame &frame);

	/* ---- 控制 ---- */

	/**
	 * 换参考图 / 特效类型（type 传 UNSPECIFIED 表示沿用）。未 LIVE 时内部排队。
	 *
	 * 特殊用法：创建时 imageUrl 传空、之后第一次调用本方法传非空 URL，
	 * 库会在**这一刻**才创建特效任务 —— 适合"用户点图才开始计费"的宿主（如 OBS）。
	 */
	TCloudEffectUpdateResult updateEffect(
		const std::string &imageUrl,
		TCloudEffectEditingType editingType = TCloudEffectEditingType::UNSPECIFIED);

	/** 结束特效任务但保持进房/推流（画面回到原始，停止计费）。 */
	void clearEffect();

	/* ---- 只读属性 ---- */

	TCloudEffectRealtimeState getState() const;
	/** 特效画面在房间里的身份（库内部已订阅它）。 */
	std::string getEffectUserId() const;
	std::string getTaskId() const;
	/** 剩余秒数；开播前为 0。 */
	long long getRemainingSeconds() const;

	struct Stats {
		uint32_t sentFrames = 0;    /**< 已推给云端的帧数 */
		uint32_t droppedFrames = 0; /**< 队列满被丢弃的帧数 */
		uint32_t resultFrames = 0;  /**< 收到的 AI 结果帧数 */
		int rttMs = 0;
		int lossPermille = 0;
	};
	Stats getStats() const;

private:
	friend class TCloudEffectRealtime;
	explicit TCloudEffectRealtimeClient(std::shared_ptr<void> impl);

	std::shared_ptr<void> impl_;
};

/* ---------------------------------------------------------------- 入口 */

/** 与控制面 TCloudEffect 对称的入口。 */
class TCloudEffectRealtime {
public:
	/**
	 * 创建实时链路客户端（只装配，不启动）。
	 *
	 * 参数非法时**抛 TCloudEffectError**（与控制面同一套错误类型），不触发任何回调。
	 * 校验直接复用控制面规则：appId / roomId / anchorId / effectUserId 必填、
	 * anchorId ≠ effectUserId、userSigProvider 必须存在。
	 */
	static std::unique_ptr<TCloudEffectRealtimeClient> createRealtimeClient(
		TCloudEffectRealtimeOptions options);

	/** 库版本，例如 "1.0.0"。Never nullptr。 */
	static const char *getVersion();
};

#endif /* TCLOUD_EFFECT_REALTIME_HPP */
