#include "UserSigSource.h"

#include <cstdlib>

#include "UserSigSigner.h"

namespace ussig {

Credentials Resolve(const DemoConfig& config, const std::string& userId, std::wstring* error) {
    Credentials credentials;
    if (userId.empty()) {
        if (error) *error = L"userId 为空，无法签名";
        return credentials;
    }
    if (config.trtcAppId.empty() || config.secretKey.empty()) {
        if (error) *error = L"demo.ini 缺少 [trtc] sdkAppId 或 secretKey";
        return credentials;
    }

    const std::string appIdText = WideToUtf8(config.trtcAppId);
    const int appId = std::atoi(appIdText.c_str());
    if (appId <= 0) {
        if (error) *error = L"sdkAppId 不合法";
        return credentials;
    }

    credentials.appId = appIdText;
    credentials.userSig = usersig::Sign(appId, WideToUtf8(config.secretKey), userId);
    if (credentials.userSig.empty()) {
        if (error) *error = L"本地签名失败：请检查 sdkAppId / secretKey";
    }
    return credentials;
}

}  // namespace ussig
