#import <dispatch/dispatch.h>

#include "EffectController.h"

#include <functional>
#include <utility>

EffectController::EffectController() = default;

EffectController::~EffectController() { Destroy(); }

bool EffectController::Create(const Config& config, Listener* listener, std::string* error) {
    Destroy();
    if (listener == nullptr) {
        if (error) *error = "listener 为空";
        return false;
    }

    TCloudEffectRtcInfo rtc;
    rtc.setAppId(config.appId)
        .setRoomId(config.roomId)
        .setAnchorId(config.anchorId)
        .setEffectUserId(config.effectUserId)
        .setUserSigProvider(config.userSigProvider);

    TCloudEffectOptions options;
    options.setRtcInfo(std::move(rtc))
        .setImageUrl(config.imageUrl)
        .setEditingType(static_cast<TCloudEffectEditingType>(config.editingType))
        .setModerationLevel(static_cast<TCloudEffectModerationLevel>(config.moderation))
        .setRegion(static_cast<TCloudEffectRegion>(config.region));

    // Marshal SDK callbacks onto the main queue. dispatch_async_f + a heap std::function
    // avoids capturing C++ objects in an Objective-C block.
    options.setCallbackDispatcher([](std::function<void()> task) {
        std::function<void()>* heap = new std::function<void()>(std::move(task));
        dispatch_async_f(dispatch_get_main_queue(), heap, [](void* context) {
            std::function<void()>* fn = static_cast<std::function<void()>*>(context);
            try {
                (*fn)();
            } catch (...) {
            }
            delete fn;
        });
    });

    try {
        client_ = TCloudEffect::createEffectClient(std::move(options));
    } catch (const TCloudEffectError& e) {
        if (error) {
            *error = e.getMessage();
            if (!e.getDetail().empty()) *error += " (" + e.getDetail() + ")";
        }
        return false;
    } catch (...) {
        if (error) *error = "创建特效客户端失败";
        return false;
    }
    if (!client_) {
        if (error) *error = "创建特效客户端失败";
        return false;
    }

    listener_ = listener;
    client_->setOnStateChangeListener([this](TCloudEffectTaskState state) {
        state_.store(state);
        if (listener_ != nullptr) listener_->OnState(state);
    });
    client_->setOnErrorListener(
        [this](const std::string& message, const TCloudEffectError& error) {
            if (listener_ != nullptr) listener_->OnError(message, error);
        });
    client_->setLogger([this](const std::string& line) {
        if (listener_ != nullptr) listener_->OnLog(line);
    });
    return true;
}

bool EffectController::Start() {
    if (!client_) return false;
    client_->start();
    return true;
}

TCloudEffectUpdateResult EffectController::Update(const std::string& imageUrl, int editingType) {
    if (!client_) return TCloudEffectUpdateResult::RELEASED;
    return client_->updateEffect(imageUrl, static_cast<TCloudEffectEditingType>(editingType));
}

void EffectController::Stop() {
    if (client_) client_->stop();
}

void EffectController::Destroy() {
    if (client_) {
        client_->destroy();
        client_.reset();
    }
    listener_ = nullptr;
    state_.store(TCloudEffectTaskState::IDLE);
}

std::string EffectController::TaskId() const {
    return client_ ? client_->getTaskId() : std::string();
}

long long EffectController::RemainingSeconds() const {
    return client_ ? client_->getRemainingSeconds() : 0;
}
