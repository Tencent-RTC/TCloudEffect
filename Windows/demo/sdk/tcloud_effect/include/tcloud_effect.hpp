/*
 * TCloudEffect SDK for Windows / macOS — public C++ interface.
 *
 * This header is the **primary** contract on desktop platforms and mirrors the Web /
 * Android / iOS control-plane API word for word: `TCloudEffect::createEffectClient()`,
 * `TCloudEffectClient::start()`, `updateEffect()`, `setOnStateChangeListener()`,
 * `getTaskId()`, ...
 *
 * Delivery model (read before linking):
 *   - The C++ interface is exported by the **static library** (`tcloud_effect_static.lib`
 *     on Windows, `libtcloud_effect.a` on macOS). It is source-level: link it with the
 *     same toolchain and runtime library as your application.
 *   - The dynamic library (`tcloud_effect.dll`) exports **only** the C ABI declared in
 *     `tcloud_effect.h`. Do not include this header when linking the DLL.
 *   - OBS plugins and pure C hosts use `tcloud_effect.h`; it is a thin wrapper over the
 *     same implementation and keeps every `tce_*` symbol.
 *
 * Threading model (same as the C ABI):
 *   - All methods are thread-safe and never block on network I/O.
 *   - Callbacks run on the SDK worker thread unless a callback dispatcher is supplied via
 *     `TCloudEffectOptions::setCallbackDispatcher`; that is the only supported way to
 *     marshal them onto a UI thread.
 *   - Do not call `destroyAndWait()` from inside a callback (it blocks).
 *   - `createEffectClient()` is synchronous and does **not** start the task. Register the
 *     listeners first, then call `start()`.
 */

#ifndef TCLOUD_EFFECT_HPP
#define TCLOUD_EFFECT_HPP

#include <exception>
#include <functional>
#include <memory>
#include <string>

/* windows.h defines a legacy GDI macro `STRICT` (= 1). Left in place it rewrites the
 * TCloudEffectModerationLevel::STRICT enumerator below into `1`, so the header would
 * only compile if it were included before windows.h. STRICT has had no effect on GDI
 * declarations since VS2005, so dropping it here is safe. */
#ifdef STRICT
#undef STRICT
#endif

/* -------------------------------------------------------------------- enums
 *
 * Numeric values are the cross-platform API contract (spec/enums.json). They never
 * appear on the wire — the wire still uses name strings.
 */

/** Task state. */
enum class TCloudEffectTaskState {
    IDLE = 0,          /**< Not started */
    CREATING = 1,      /**< Create request in flight */
    INITIALIZING = 2,  /**< Task exists, not live yet — polling */
    ACTIVE = 3,        /**< Live and **being billed** */
    ENDING = 4,        /**< Stop requested */
    ENDED = 5,         /**< Ended */
    FAILED = 6         /**< Failed */
};

/** Editing type. `UNSPECIFIED` is a sentinel, not a real type. */
enum class TCloudEffectEditingType {
    /** Invalid at creation; in updateEffect() it means "keep the current one". */
    UNSPECIFIED = 0,
    STYLE_TRANSFER = 1,
    VIRTUAL_TRYON = 2,
    SUBJECT_REPLACEMENT = 3,
    BACKGROUND_REPLACEMENT = 4
};

/** Content moderation level. */
enum class TCloudEffectModerationLevel {
    STRICT = 0, /**< Default */
    OFF = 1     /**< The server policy may still raise this */
};

/** Service region. Only selects the backend; it is not a request field. */
enum class TCloudEffectRegion {
    CN = 0,     /**< Mainland China (default) */
    GLOBAL = 1
};

/** Return value of `updateEffect()`. */
enum class TCloudEffectUpdateResult {
    /** Request sent. **Does not mean the server accepted it, let alone applied it.** */
    ACCEPTED = 0,
    /** The task is not ACTIVE → queue and retry, **do not drop it** */
    NOT_READY = 1,
    /** Local validation failed (invalid reference image / editing type) */
    REJECTED = 2,
    /** The task ended or is in a terminal state */
    RELEASED = 3
};

/** Public error codes (identical to Web / Android / iOS, locked by spec/enums.json). */
enum class TCloudEffectErrorCode {
    SERVICE_UNAVAILABLE = 0, /**< Catch-all; **retryable** */
    SIGNATURE_INVALID = 1,
    INVALID_REQUEST = 2,
    CONCURRENCY_LIMIT = 3,
    RESOURCE_UNAVAILABLE = 4, /**< **retryable** */
    SESSION_NOT_FOUND = 5,
    CAMERA_PERMISSION_DENIED = 6, /**< Media only (realtime chain) */
    MEDIA_ERROR = 7               /**< Media only (realtime chain) */
};

/* ------------------------------------------------------- name conversions */

/** Wire name (`"idle"`, ...) or `""` for an unknown value. Never NULL. */
const char* TCloudEffectTaskStateName(TCloudEffectTaskState state);
/** Wire name (`"virtual_tryon"`, ...) or `""` for unknown/`UNSPECIFIED`. Never NULL. */
const char* TCloudEffectEditingTypeName(TCloudEffectEditingType editingType);
/** Wire name (`"strict"` / `"off"`) or `""` for an unknown value. Never NULL. */
const char* TCloudEffectModerationLevelName(TCloudEffectModerationLevel level);
/** Wire name (`"cn"` / `"global"`) or `""` for an unknown value. Never NULL. */
const char* TCloudEffectRegionName(TCloudEffectRegion region);
/** Name (`"ACCEPTED"`, ...) or `""` for an unknown value. Never NULL. */
const char* TCloudEffectUpdateResultName(TCloudEffectUpdateResult result);
/** Name (`"SERVICE_UNAVAILABLE"`, ...) or `""` for an unknown value. Never NULL. */
const char* TCloudEffectErrorCodeName(TCloudEffectErrorCode code);

/* ------------------------------------------------------------------ types */

/**
 * Error object — the only error channel at runtime (creation errors are thrown).
 *
 * It is also the exception type thrown by `TCloudEffect::createEffectClient()` when the
 * parameters are invalid, matching the Web SDK.
 */
class TCloudEffectError : public std::exception {
public:
    TCloudEffectError(TCloudEffectErrorCode code, std::string message,
                      std::string detail = std::string());

    TCloudEffectErrorCode getCode() const noexcept { return code_; }
    /** One sentence for the integrating developer: neutral and safe to log. */
    const std::string& getMessage() const noexcept { return message_; }
    /** Raw diagnostic text; **do not show it to end users**. */
    const std::string& getDetail() const noexcept { return detail_; }
    bool isRetryable() const noexcept;

    const char* what() const noexcept override { return message_.c_str(); }

private:
    TCloudEffectErrorCode code_;
    std::string message_;
    std::string detail_;
};

/** Room and identity information. Fluent setters return the object itself. */
class TCloudEffectRtcInfo {
public:
    /** Returns the userSig for a userId; must be cheap, non-blocking and thread-safe. */
    using UserSigProvider = std::function<std::string(const std::string& userId)>;

    TCloudEffectRtcInfo& setAppId(std::string value);
    TCloudEffectRtcInfo& setRoomId(std::string value);
    TCloudEffectRtcInfo& setAnchorId(std::string value);
    TCloudEffectRtcInfo& setEffectUserId(std::string value);
    TCloudEffectRtcInfo& setUserSigProvider(UserSigProvider provider);

    const std::string& getAppId() const noexcept { return appId_; }
    const std::string& getRoomId() const noexcept { return roomId_; }
    const std::string& getAnchorId() const noexcept { return anchorId_; }
    const std::string& getEffectUserId() const noexcept { return effectUserId_; }
    const UserSigProvider& getUserSigProvider() const noexcept { return userSigProvider_; }

private:
    std::string appId_;
    std::string roomId_;
    std::string anchorId_;
    std::string effectUserId_;
    UserSigProvider userSigProvider_;
};

/** Creation parameters. Fluent setters return the object itself. */
class TCloudEffectOptions {
public:
    /** Marshals callbacks onto the thread of your choice; called exactly once per task. */
    using CallbackDispatcher = std::function<void(std::function<void()>)>;

    TCloudEffectOptions& setRtcInfo(TCloudEffectRtcInfo value);
    TCloudEffectOptions& setImageUrl(std::string value);
    TCloudEffectOptions& setEditingType(TCloudEffectEditingType value);
    TCloudEffectOptions& setModerationLevel(TCloudEffectModerationLevel value);
    TCloudEffectOptions& setRegion(TCloudEffectRegion value);
    /**
     * Optional callback dispatcher (the C++ analogue of Android's main-thread Handler).
     * Without it, callbacks run on the SDK worker thread.
     */
    TCloudEffectOptions& setCallbackDispatcher(CallbackDispatcher dispatcher);

    const TCloudEffectRtcInfo& getRtcInfo() const noexcept { return rtcInfo_; }
    const std::string& getImageUrl() const noexcept { return imageUrl_; }
    TCloudEffectEditingType getEditingType() const noexcept { return editingType_; }
    TCloudEffectModerationLevel getModerationLevel() const noexcept { return moderationLevel_; }
    TCloudEffectRegion getRegion() const noexcept { return region_; }
    const CallbackDispatcher& getCallbackDispatcher() const noexcept { return dispatcher_; }

private:
    TCloudEffectRtcInfo rtcInfo_;
    std::string imageUrl_;
    TCloudEffectEditingType editingType_ = TCloudEffectEditingType::UNSPECIFIED;
    TCloudEffectModerationLevel moderationLevel_ = TCloudEffectModerationLevel::STRICT;
    TCloudEffectRegion region_ = TCloudEffectRegion::CN;
    CallbackDispatcher dispatcher_;
};

/**
 * The effect client. Created by `TCloudEffect::createEffectClient()`; not copyable.
 *
 * There is no "ready" callback: going live = the state listener receives `ACTIVE`.
 * Failures always arrive through the error listener.
 */
class TCloudEffectClient {
public:
    using OnStateChangeListener = std::function<void(TCloudEffectTaskState state)>;
    using OnErrorListener =
        std::function<void(const std::string& message, const TCloudEffectError& error)>;
    using Logger = std::function<void(const std::string& message)>;

    ~TCloudEffectClient();

    TCloudEffectClient(const TCloudEffectClient&) = delete;
    TCloudEffectClient& operator=(const TCloudEffectClient&) = delete;

    /** Starts creating the task. Repeated calls have no additional effect. */
    TCloudEffectClient& start();

    /**
     * Stops the task and stops billing. Idempotent, non-blocking.
     * Ending is observed through the state listener receiving `ENDED`.
     */
    void stop();

    /**
     * Switches the reference image and/or the editing type (both travel in one request).
     *
     * @param imageUrl    New reference image; an empty string keeps the current image.
     * @param editingType New editing type; `UNSPECIFIED` keeps the current value.
     */
    TCloudEffectUpdateResult updateEffect(
        const std::string& imageUrl,
        TCloudEffectEditingType editingType = TCloudEffectEditingType::UNSPECIFIED);

    /** Register before start(); an empty function clears the listener. */
    TCloudEffectClient& setOnStateChangeListener(OnStateChangeListener listener);
    /** Register before start(); an empty function clears the listener. */
    TCloudEffectClient& setOnErrorListener(OnErrorListener listener);
    /** Register before start(); an empty function clears the logger. */
    TCloudEffectClient& setLogger(Logger logger);

    /** Task id (opaque); empty before the task is created. */
    std::string getTaskId() const;
    /** Identity of the effect picture in the room — **subscribe to this to get the picture**. */
    std::string getEffectUserId() const;
    /** Seconds remaining for this task; **0 before the task is created**. */
    long long getRemainingSeconds() const;

    /**
     * Releases the client. No callback is invoked after it returns. Non-blocking.
     * Safe to call repeatedly; the destructor does the same thing.
     */
    void destroy();

    /**
     * Destroys the client **and waits until the internal worker thread is gone**.
     *
     * Required before unloading the module that hosts the SDK (e.g. an OBS plugin).
     * Never call it from inside a callback.
     *
     * @param timeoutMs how long to wait; 0 checks without waiting.
     * @return true when nothing of the SDK is running anymore.
     */
    bool destroyAndWait(int timeoutMs);

private:
    friend class TCloudEffect;
    struct Impl;

    explicit TCloudEffectClient(std::shared_ptr<Impl> impl);

    std::shared_ptr<Impl> impl_;
};

/** Entry point, word-for-word identical to `TCloudEffect.createEffectClient()` on Web. */
class TCloudEffect {
public:
    /**
     * Creates an effect client (**assembles only, does not start**).
     *
     * Invalid parameters throw `TCloudEffectError` synchronously; no listener is fired.
     * Failures in obtaining the effect identity's userSig also throw
     * (`SIGNATURE_INVALID`).
     */
    static std::unique_ptr<TCloudEffectClient> createEffectClient(TCloudEffectOptions options);

    /** Library version, e.g. "1.4.1". Never NULL. */
    static const char* getVersion();
};

#endif  // TCLOUD_EFFECT_HPP
