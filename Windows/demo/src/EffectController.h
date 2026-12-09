#pragma once

#include <windows.h>

#include <atomic>
#include <functional>
#include <memory>
#include <string>

#include "tcloud_effect.hpp"

/**
 * 云特效 SDK（C++ 接口）的薄封装。
 *
 * 职责只有四件事：
 *   1. 把配置翻译成 TCloudEffectOptions 并创建 client；
 *   2. 把三个回调经 callback dispatcher 统一 **PostMessage 到 UI 线程**
 *      （SDK 的 worker 线程不碰控件）；
 *   3. 转发 start / update / stop / destroy；
 *   4. 暴露 taskId、状态、剩余秒数等只读信息。
 *
 * ⚠️ 线程契约：Listener 的所有方法都在 **UI 线程** 上被调用（回调已经过 dispatcher
 *    桥接），所以实现里可以直接操作控件。
 * ⚠️ C++ 接口不提供状态快照，`State()` 返回的是最后一次 onStateChange 的缓存值。
 */
class EffectController {
public:
    struct Config {
        std::string appId;
        std::string roomId;
        std::string anchorId;
        std::string effectUserId;
        std::string imageUrl;
        int editingType = 2;
        int moderation = 0;
        int region = 0;  // 0 中国大陆 / 1 全球

        /**
         * SDK 的 userSig 现取来源（必填）。SDK 每个控制请求（含 10 秒一次的保活）
         * 都会调用它，所以实现必须查缓存、不能阻塞。
         */
        TCloudEffectRtcInfo::UserSigProvider userSigProvider;
    };

    class Listener {
    public:
        virtual ~Listener() {}
        virtual void OnEffectState(TCloudEffectTaskState state) = 0;
        virtual void OnEffectError(TCloudEffectErrorCode code, const std::string& message,
                                   const std::string& detail) = 0;
        virtual void OnEffectLog(const std::string& line) = 0;
    };

    EffectController();
    ~EffectController();

    EffectController(const EffectController&) = delete;
    EffectController& operator=(const EffectController&) = delete;

    /** 仅组装，不启动。返回 false 表示参数非法或凭据取不到。 */
    bool Create(const Config& config, Listener* listener, HWND notifyWnd, UINT taskMessage);

    /** 开始建流。重复调用无副作用。 */
    bool Start();

    /** 换参考图 / 换场景。 */
    TCloudEffectUpdateResult Update(const std::string& imageUrl, int editingType);

    /** 发停止请求（异步；结果通过 OnEffectState(ENDED) 观察）。 */
    void Stop();

    /** 销毁句柄。返回后**不会再有任何回调**。 */
    void Destroy();

    bool IsValid() const { return client_ != nullptr; }

    /** 最后一次 onStateChange 的缓存（C++ 接口不提供状态快照）。 */
    TCloudEffectTaskState State() const { return state_.load(); }
    std::string TaskId() const;
    const std::string& EffectUserId() const { return effectUserId_; }
    long long RemainingSeconds() const;

    /** UI 线程收到 taskMessage 后调用：执行 dispatcher 投递过来的回调体。 */
    static void RunPendingTask(void* payload);

private:
    std::unique_ptr<TCloudEffectClient> client_;
    Listener* listener_ = nullptr;
    std::atomic<HWND> notifyWnd_;
    UINT taskMessage_ = 0;
    std::string effectUserId_;
    std::atomic<TCloudEffectTaskState> state_{TCloudEffectTaskState::IDLE};
};
