#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <string>

#include "tcloud_effect.hpp"

/**
 * Thin C++ wrapper around TCloudEffectClient for the macOS demo.
 *
 * The SDK callback dispatcher is wired to the main queue, so every Listener method runs on
 * the main thread and may touch AppKit objects.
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
        int region = 0;
        TCloudEffectRtcInfo::UserSigProvider userSigProvider;
    };

    class Listener {
    public:
        virtual ~Listener() {}
        virtual void OnState(TCloudEffectTaskState state) = 0;
        virtual void OnError(const std::string& message, const TCloudEffectError& error) = 0;
        virtual void OnLog(const std::string& line) = 0;
    };

    EffectController();
    ~EffectController();

    EffectController(const EffectController&) = delete;
    EffectController& operator=(const EffectController&) = delete;

    /** Assembles only; does not start. On failure `error` explains why. */
    bool Create(const Config& config, Listener* listener, std::string* error);
    bool Start();
    TCloudEffectUpdateResult Update(const std::string& imageUrl, int editingType);
    void Stop();
    void Destroy();

    bool IsValid() const { return client_ != nullptr; }
    TCloudEffectTaskState State() const { return state_.load(); }
    std::string TaskId() const;
    long long RemainingSeconds() const;

private:
    std::unique_ptr<TCloudEffectClient> client_;
    Listener* listener_ = nullptr;
    std::atomic<TCloudEffectTaskState> state_{TCloudEffectTaskState::IDLE};
};
