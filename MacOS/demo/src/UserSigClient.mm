#include "UserSigClient.h"

#include <cstdlib>

#include "UserSigSigner.h"

UserSigCredentials FetchUserSig(const DemoConfig& config, const std::string& userId) {
    UserSigCredentials credentials;
    if (userId.empty()) {
        credentials.error = "userId 为空，无法签名";
        return credentials;
    }
    if (config.sdkAppId.empty() || config.secretKey.empty()) {
        credentials.error = "demo.ini 缺少 [trtc] sdkAppId 或 secretKey";
        return credentials;
    }

    const int appId = std::atoi(config.sdkAppId.c_str());
    if (appId <= 0) {
        credentials.error = "sdkAppId 不合法";
        return credentials;
    }

    credentials.appId = config.sdkAppId;
    credentials.userSig = usersig::Sign(appId, config.secretKey, userId);
    if (credentials.userSig.empty()) {
        credentials.error = "本地签名失败：请检查 sdkAppId / secretKey";
    }
    return credentials;
}
