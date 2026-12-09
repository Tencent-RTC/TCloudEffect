#pragma once

#include <string>

/**
 * Demo runtime configuration (demo.ini).
 *
 * ⚠️ SECURITY: the demo signs userSig locally with [trtc] secretKey so it can run
 *    without a backend. A SecretKey in a client or a config file is a leaked key:
 *    do not commit it, do not ship it, do not share the file.
 *    Production must obtain short-lived userSigs from your business server.
 */
struct DemoConfig {
    std::string sdkAppId;
    std::string secretKey;
    std::string roomId;
    std::string anchorId;
    std::string effectUserId;
    std::string imageUrl;
    int editingType = 0;
    int moderation = 0;
    int region = 0;

    /** Reads a .ini file. Returns false and fills `error` on unreadable/invalid input. */
    static bool Load(const std::string& path, DemoConfig* out, std::string* error);

    /** Local pre-validation with readable messages (the SDK validates again). */
    bool Validate(std::string* error) const;
};
