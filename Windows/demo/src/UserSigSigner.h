#pragma once

#include <string>

/**
 * Local TRTC userSig signer for the demos.
 *
 * ⚠️ SECURITY: this is demo-only. A SecretKey baked into a client or a local config file
 *    is a leaked SecretKey. Production must sign userSig on your business server and hand
 *    the client a short-lived signature (the SDK's userSigProvider).
 *
 * The algorithm matches the Web demo / tls-sig-api-v2:
 *   HMAC-SHA256(secret, "TLS.identifier:<uid>\nTLS.sdkappid:<appid>\nTLS.time:<ts>\nTLS.expire:<ttl>\n")
 *   -> JSON document -> zlib (stored blocks) -> Tencent base64url.
 */
namespace usersig {

/**
 * @param sdkAppId     TRTC SDKAppID (numeric)
 * @param secretKey    TRTC SDK SecretKey
 * @param userId       identity to sign for
 * @param ttlSeconds   validity, default 24 hours
 * @param nowSeconds   current UNIX seconds; 0 means "now" (tests pass a fixed value)
 * @return userSig, or "" when the inputs are invalid
 */
std::string Sign(int sdkAppId, const std::string& secretKey, const std::string& userId,
                 long long ttlSeconds = 86400, long long nowSeconds = 0);

}  // namespace usersig
