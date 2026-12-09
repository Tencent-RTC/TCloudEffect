/*
 * Cloud Effect SDK for Windows (control plane) — public C ABI.
 *
 * This is the ONLY header an integrator needs. Everything else is an implementation
 * detail and may change between minor versions.
 *
 * Scope: the SDK covers the **control plane only** — creating, switching and ending
 * effect tasks. Capture, publishing, subscription and rendering are handled by the
 * host app's own RTC stack; the two sides meet at tce_client_get_effect_user_id():
 * subscribe to that identity to receive the effect picture.
 *
 * Threading model (read this before integrating):
 *   - All API functions are thread-safe and never block on network I/O.
 *   - Callbacks are delivered **inline on whichever thread produced the event**: normally
 *     the SDK's internal worker thread, and the calling thread for transitions caused
 *     directly by tce_client_create()/tce_client_stop()/destroy(). If you need them on one
 *     specific thread (a UI thread, a game loop), supply tce_options.post and marshal them
 *     yourself — that is the only supported way to change callback affinity.
 *   - Never call a blocking API from inside a callback. tce_client_stop() and
 *     tce_client_update_effect() are safe to call from a callback.
 *   - After tce_client_destroy() returns, **no further callback will be invoked**, even
 *     ones already sitting in your `post` queue: they become no-ops.
 */

#ifndef TCLOUD_EFFECT_H
#define TCLOUD_EFFECT_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ linkage */

#if defined(_WIN32) || defined(_WIN64)
#  if defined(TCE_STATIC)
#    define TCE_API
#  elif defined(TCE_EXPORTS)
#    define TCE_API __declspec(dllexport)
#  else
#    define TCE_API __declspec(dllimport)
#  endif
#  define TCE_CALL __cdecl
#else
#  define TCE_API __attribute__((visibility("default")))
#  define TCE_CALL
#endif

/* -------------------------------------------------------------------- enums
 *
 * Numeric values are the cross-platform API contract (identical to Web / Android /
 * iOS). They never appear on the wire — the wire still uses name strings.
 */

/** Task state. */
typedef enum tce_task_state {
    TCE_TASK_STATE_IDLE = 0,          /**< Not started */
    TCE_TASK_STATE_CREATING = 1,      /**< Create request in flight */
    TCE_TASK_STATE_INITIALIZING = 2,  /**< Task exists, not live yet — polling */
    TCE_TASK_STATE_ACTIVE = 3,        /**< Live and **being billed** */
    TCE_TASK_STATE_ENDING = 4,        /**< Stop requested */
    TCE_TASK_STATE_ENDED = 5,         /**< Ended */
    TCE_TASK_STATE_FAILED = 6         /**< Failed */
} tce_task_state;

/** Editing type. 0 (UNSPECIFIED) is a sentinel, not a real type. */
typedef enum tce_editing_type {
    /** Invalid at creation; in tce_client_update_effect() it means "keep the current one". */
    TCE_EDITING_TYPE_UNSPECIFIED = 0,
    TCE_EDITING_TYPE_STYLE_TRANSFER = 1,
    TCE_EDITING_TYPE_VIRTUAL_TRYON = 2,
    TCE_EDITING_TYPE_SUBJECT_REPLACEMENT = 3,
    TCE_EDITING_TYPE_BACKGROUND_REPLACEMENT = 4
} tce_editing_type;

/** Content moderation level. */
typedef enum tce_moderation_level {
    TCE_MODERATION_STRICT = 0,   /**< Default */
    TCE_MODERATION_OFF = 1       /**< The server policy may still raise this */
} tce_moderation_level;

/** Service region. Only selects the backend; it is not a request field. */
typedef enum tce_region {
    TCE_REGION_CN = 0,      /**< Mainland China (default) */
    TCE_REGION_GLOBAL = 1
} tce_region;

/** Return value of tce_client_update_effect(). */
typedef enum tce_update_result {
    /** Request sent. **Does not mean the server accepted it, let alone applied it.** */
    TCE_UPDATE_ACCEPTED = 0,
    /** The task is not ACTIVE → queue and retry, **do not drop it** */
    TCE_UPDATE_NOT_READY = 1,
    /** Local validation failed (invalid reference image / editing type) */
    TCE_UPDATE_REJECTED = 2,
    /** The task ended or is in a terminal state */
    TCE_UPDATE_RELEASED = 3
} tce_update_result;

/**
 * Public error codes. The numeric values are the cross-platform contract (identical to
 * Web / Android / iOS and locked by spec/enums.json).
 *
 * 6 and 7 belong to media / realtime paths. The control plane never produces them, but
 * they are part of the shared enum so integrators can compare codes across platforms.
 */
typedef enum tce_error_code {
    TCE_ERROR_SERVICE_UNAVAILABLE = 0,  /**< Catch-all; **retryable** */
    TCE_ERROR_SIGNATURE_INVALID = 1,
    TCE_ERROR_INVALID_REQUEST = 2,
    TCE_ERROR_CONCURRENCY_LIMIT = 3,
    TCE_ERROR_RESOURCE_UNAVAILABLE = 4, /**< **retryable** */
    TCE_ERROR_SESSION_NOT_FOUND = 5,
    TCE_ERROR_CAMERA_PERMISSION_DENIED = 6, /**< Media only (realtime chain) */
    TCE_ERROR_MEDIA_ERROR = 7               /**< Media only (realtime chain) */
} tce_error_code;

/* ------------------------------------------------------------------ types */

/** Opaque client handle. */
typedef struct tce_client tce_client;

/** Room and identity information. */
typedef struct tce_rtc_info {
    const char* app_id;           /**< RTC SDKAppId (digits). Required. */
    const char* room_id;          /**< Channel/room id: [A-Za-z0-9_-]{1,32}. Required. */
    const char* anchor_id;        /**< Host identity: the stream the server pulls as input.
                                       Must differ from effect_user_id. */
    const char* effect_user_id;   /**< Effect picture identity — subscribe to this. It is also
                                       the identity every control request authenticates as. */
} tce_rtc_info;

/**
 * On-demand source of userSig. Called with the **effect identity** before **every**
 * control request (the keep-alive ticks every 10 seconds); it is also called once with
 * the same identity when the stream is created (`RtcInfo.Token`).
 *
 * Static userSigs are deliberately not accepted: a long-lived bearer credential in a
 * config file or front-end bundle is a leak waiting to happen. Return a short-lived
 * signature instead.
 *
 * Requirements: must be thread-safe, must not block, must not call back into this SDK,
 * and must return a cached value — do not start a network request here. Return NULL or
 * "" to fail the request with TCE_ERROR_SIGNATURE_INVALID.
 *
 * The returned pointer only needs to stay valid until the call returns; the SDK copies it.
 */
typedef const char* (TCE_CALL *tce_user_sig_provider)(void* user_data, const char* user_id);

/** State listener: receives every state transition, including ENDED. */
typedef void (TCE_CALL *tce_state_listener)(void* user_data, int state);

/**
 * Error listener — the only error channel.
 *
 * @param code    one of tce_error_code
 * @param message one sentence, neutral and safe to log
 * @param detail  raw diagnostic text; **do not show it to end users**
 */
typedef void (TCE_CALL *tce_error_listener)(void* user_data, int code,
                                            const char* message, const char* detail);

/** Diagnostic log channel. */
typedef void (TCE_CALL *tce_log_listener)(void* user_data, const char* message);

/** A deferred task body. */
typedef void (TCE_CALL *tce_task_fn)(void* task_user_data);

/**
 * Optional callback dispatcher (the analogue of Android's main-thread Handler).
 *
 * When supplied, every callback is handed to `post`, and it must be invoked **exactly
 * once** on whatever thread you choose. When not supplied, callbacks run directly on
 * the SDK worker thread.
 */
typedef void (TCE_CALL *tce_post_fn)(void* user_data, tce_task_fn task, void* task_user_data);

/**
 * Creation parameters.
 *
 * Zero-initialise the struct first (`tce_options opt = {0};` / `memset`), then fill the
 * fields you need: everything left at 0/NULL takes its default value.
 */
typedef struct tce_options {
    /** Must be exactly `sizeof(tce_options)` for the header you compiled against. */
    size_t struct_size;

    tce_rtc_info rtc_info;

    /** Reference image: public http(s) URL, or an "ssupload:?id=..." reference. Required. */
    const char* image_url;

    /** Required; must not be TCE_EDITING_TYPE_UNSPECIFIED. */
    int editing_type;

    /** int-typed on purpose so 0 (STRICT) is the zero value; out-of-range fails create(). */
    int moderation_level;

    /** Defaults to TCE_REGION_CN. */
    int region;

    /**
     * **Required.** Source of userSig for the effect identity; see tce_user_sig_provider.
     * The SDK no longer accepts static userSigs in tce_rtc_info.
     */
    tce_user_sig_provider user_sig_provider;
    void* user_sig_user_data;

    /** Optional callback dispatcher. See tce_post_fn. */
    tce_post_fn post;
    void* post_user_data;
} tce_options;

/* --------------------------------------------------------------- lifecycle */

/**
 * Creates an effect client (**assembles only, does not start**).
 *
 * Register listeners first, then call tce_client_start(), so every event happens after
 * registration.
 *
 * There is no "ready" callback: going live = the state listener receives
 * TCE_TASK_STATE_ACTIVE; failures always arrive through the error listener.
 *
 * Invalid parameters return NULL synchronously (no listener is fired). Invalid means:
 * missing/empty app_id or image_url, malformed room_id/anchor_id/effect_user_id,
 * anchor_id equal to effect_user_id, editing_type out of range, a missing
 * user_sig_provider (or one returning an empty value).
 */
TCE_API tce_client* TCE_CALL tce_client_create(const tce_options* options);

/** Registers the error listener. Safe to call before start; NULL clears it. */
TCE_API void TCE_CALL tce_client_set_error_listener(tce_client* client,
                                                    tce_error_listener listener,
                                                    void* user_data);

/** Registers the state listener. Receiving TCE_TASK_STATE_ACTIVE means live. */
TCE_API void TCE_CALL tce_client_set_state_listener(tce_client* client,
                                                    tce_state_listener listener,
                                                    void* user_data);

/** Sets the diagnostic log channel. */
TCE_API void TCE_CALL tce_client_set_log_listener(tce_client* client,
                                                  tce_log_listener listener,
                                                  void* user_data);

/** Starts creating the task. Repeated calls have no additional effect. Returns 0. */
TCE_API int TCE_CALL tce_client_start(tce_client* client);

/**
 * Stops the task and stops billing. Idempotent, safe to call repeatedly, non-blocking.
 *
 * There is no completion callback: ending is observed through the state listener
 * receiving TCE_TASK_STATE_ENDED. The real backstop is the server heartbeat timing out.
 */
TCE_API void TCE_CALL tce_client_stop(tce_client* client);

/**
 * Destroys the client. Non-blocking, and no callback is invoked after it returns.
 *
 * Passing NULL is a no-op. Do **not** call it twice on the same handle, and do not use
 * the handle afterwards (the strings returned by the accessors go with it).
 *
 * It does not wait for in-flight requests: the SDK releases itself when they settle,
 * which means the underlying thread may outlive this call for up to one request timeout.
 */
TCE_API void TCE_CALL tce_client_destroy(tce_client* client);

/**
 * Destroys the client **and waits until the internal worker thread is gone**.
 *
 * ⚠️ Required before unloading the module that hosts the SDK. A macOS OBS plugin is
 *    `dlclose`d on unload, and a thread still executing library code would then run in
 *    unmapped pages and crash the process. tce_client_destroy() alone is non-blocking and
 *    may leave that thread running for up to one request timeout.
 *
 * Call it once, last, and **never from inside a callback** (it blocks).
 *
 * @param timeout_ms how long to wait; one request timeout (≈30 s) is the practical upper
 *                   bound because an in-flight HTTP request is not interrupted. 0 checks
 *                   without waiting.
 * @return 1 when nothing of the SDK is running anymore, 0 when the wait timed out.
 */
TCE_API int TCE_CALL tce_client_destroy_and_wait(tce_client* client, int timeout_ms);

/* -------------------------------------------------------------- accessors */

/**
 * Task id (opaque string; pass it through, do not parse or construct it).
 * Returns "" before the task is created. Valid until the client is destroyed.
 */
TCE_API const char* TCE_CALL tce_client_get_task_id(tce_client* client);

/**
 * Identity of the effect picture in the room — **subscribe to this to get the picture**.
 * Valid until the client is destroyed.
 */
TCE_API const char* TCE_CALL tce_client_get_effect_user_id(tce_client* client);

/**
 * Seconds remaining for this task.
 *
 * **It is 0 before the task is created** — do not read 0 as "unlimited".
 */
TCE_API long long TCE_CALL tce_client_get_remaining_seconds(tce_client* client);

/**
 * Current task state, as a tce_task_state value.
 *
 * ⚠️ This is a C-wrapper convenience projection: the value is updated when the state
 *    callback is delivered. With `tce_options.post`, that is when your posted task runs,
 *    so it can lag the internal state until the callback is processed. The C++ interface
 *    has no state snapshot at all — keep the last state in your listener.
 */
TCE_API int TCE_CALL tce_client_get_state(tce_client* client);

/* ---------------------------------------------------------------- actions */

/**
 * Switches the reference image and/or the editing type. Both travel in **the same
 * request**.
 *
 * @param image_url    New reference image; NULL or "" keeps the current image.
 * @param editing_type New editing type; 0 keeps the current value.
 * @return one of tce_update_result.
 *
 * Returns TCE_UPDATE_NOT_READY unless the task is ACTIVE — sending before the stream is
 * up fails with ResourceNotFound on the server.
 *
 * Failure to apply is **asynchronous** and arrives through the error listener.
 */
TCE_API int TCE_CALL tce_client_update_effect(tce_client* client,
                                              const char* image_url,
                                              int editing_type);

/* ------------------------------------------------------------------ misc */

/** True when the task is live and billing. */
TCE_API int TCE_CALL tce_task_is_billable(int state);

/** True when the given tce_error_code is worth retrying. */
TCE_API int TCE_CALL tce_error_is_retryable(int code);

/** Wire name of a state ("active", ...) or "" for unknown values. Never NULL. */
TCE_API const char* TCE_CALL tce_task_state_name(int state);

/** Wire name of an editing type ("virtual_tryon", ...) or "" for unknown/unspecified. */
TCE_API const char* TCE_CALL tce_editing_type_name(int editing_type);

/** Wire name of a moderation level ("strict" / "off") or "" for unknown values. */
TCE_API const char* TCE_CALL tce_moderation_level_name(int moderation_level);

/** Wire name of a region ("cn" / "global") or "" for unknown values. */
TCE_API const char* TCE_CALL tce_region_name(int region);

/** Name of an update result ("ACCEPTED", ...) or "" for unknown values. */
TCE_API const char* TCE_CALL tce_update_result_name(int update_result);

/** Name of an error code ("SERVICE_UNAVAILABLE", ...) or "" for unknown values. */
TCE_API const char* TCE_CALL tce_error_code_name(int error_code);

/** Library version, e.g. "1.4.1". Never NULL. */
TCE_API const char* TCE_CALL tce_version(void);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* TCLOUD_EFFECT_H */
