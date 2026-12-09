#include "EffectController.h"

#include <utility>

EffectController::EffectController() : notifyWnd_(nullptr) {}

EffectController::~EffectController() { Destroy(); }

bool EffectController::Create(const Config& config, Listener* listener, HWND notifyWnd,
                              UINT taskMessage) {
    Destroy();
    if (listener == nullptr || notifyWnd == nullptr) return false;

    listener_ = listener;
    notifyWnd_.store(notifyWnd);
    taskMessage_ = taskMessage;
    effectUserId_ = config.effectUserId;

    TCloudEffectRtcInfo rtcInfo;
    rtcInfo.setAppId(config.appId)
        .setRoomId(config.roomId)
        .setAnchorId(config.anchorId)
        .setEffectUserId(config.effectUserId)
        .setUserSigProvider(config.userSigProvider);

    TCloudEffectOptions options;
    options.setRtcInfo(std::move(rtcInfo))
        .setImageUrl(config.imageUrl)
        .setEditingType(static_cast<TCloudEffectEditingType>(config.editingType))
        .setModerationLevel(static_cast<TCloudEffectModerationLevel>(config.moderation))
        .setRegion(static_cast<TCloudEffectRegion>(config.region));

    // 回调统一投递到窗口线程；SDK 保证每个 task 恰好执行一次。
    options.setCallbackDispatcher([this](std::function<void()> task) {
        std::function<void()>* payload = new std::function<void()>(std::move(task));
        HWND wnd = notifyWnd_.load();
        if (wnd == nullptr ||
            !::PostMessageW(wnd, taskMessage_, 0, reinterpret_cast<LPARAM>(payload))) {
            // 窗口已经没了：就地执行一次（回调体内部是失效检查，不会碰控件），顺带释放。
            (*payload)();
            delete payload;
        }
    });

    try {
        client_ = TCloudEffect::createEffectClient(std::move(options));
    } catch (const TCloudEffectError&) {
        return false;
    } catch (...) {
        return false;
    }
    if (!client_) return false;

    // 监听器在 start 之前装好：SDK 的成功/失败都只走回调。
    client_->setOnStateChangeListener([this](TCloudEffectTaskState state) {
        state_.store(state);
        if (listener_ != nullptr) listener_->OnEffectState(state);
    });
    client_->setOnErrorListener(
        [this](const std::string& message, const TCloudEffectError& error) {
            if (listener_ != nullptr) {
                listener_->OnEffectError(error.getCode(), message, error.getDetail());
            }
        });
    client_->setLogger([this](const std::string& message) {
        if (listener_ != nullptr) listener_->OnEffectLog(message);
    });
    return true;
}

bool EffectController::Start() {
    if (!client_) return false;
    try {
        client_->start();
    } catch (...) {
        return false;
    }
    return true;
}

TCloudEffectUpdateResult EffectController::Update(const std::string& imageUrl, int editingType) {
    if (!client_) return TCloudEffectUpdateResult::RELEASED;
    try {
        return client_->updateEffect(imageUrl,
                                     static_cast<TCloudEffectEditingType>(editingType));
    } catch (...) {
        return TCloudEffectUpdateResult::REJECTED;
    }
}

void EffectController::Stop() {
    if (client_) client_->stop();
}

void EffectController::Destroy() {
    if (client_) {
        // 返回之后 SDK 不会再回调，也不会再往窗口投递任务。
        client_->destroy();
        client_.reset();
    }
    notifyWnd_.store(nullptr);
    listener_ = nullptr;
    state_.store(TCloudEffectTaskState::IDLE);
}

std::string EffectController::TaskId() const {
    return client_ ? client_->getTaskId() : std::string();
}

long long EffectController::RemainingSeconds() const {
    return client_ ? client_->getRemainingSeconds() : 0;
}

void EffectController::RunPendingTask(void* payload) {
    if (payload == nullptr) return;
    std::function<void()>* body = static_cast<std::function<void()>*>(payload);
    // 即使窗口正在销毁也要执行一次：回调体内部会检查「是否已失效」，
    // 并且 std::function 的释放也挂在这个调用上（不调用就泄漏）。
    try {
        (*body)();
    } catch (...) {
    }
    delete body;
}
