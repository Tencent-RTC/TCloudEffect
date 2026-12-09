#pragma once

#include <string>

#include "DemoConfig.h"

/** Result of one local signing call. Empty `userSig` means failure. */
struct UserSigCredentials {
    std::string appId;
    std::string userSig;
    std::string error;
};

/**
 * Signs a TRTC userSig **locally** with the demo's [trtc] secretKey.
 *
 * ⚠️ Demo-only. A SecretKey in a client is a leaked key; production must obtain the
 *    signature from your business server.
 */
UserSigCredentials FetchUserSig(const DemoConfig& config, const std::string& userId);
