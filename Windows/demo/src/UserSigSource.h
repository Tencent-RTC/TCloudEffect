#pragma once

#include <string>

#include "DemoConfig.h"

/**
 * 在本机用 demo.ini 的 [trtc] sdkAppId + secretKey 生成 userSig。
 *
 * ⚠️ 仅用于 demo：SecretKey 不能出现在正式客户端里。生产环境必须由您的业务服务器
 *    签发短时 userSig，客户端通过接口获取。
 *
 * 失败返回的 userSig 为空，并在 error 里给出可读原因。
 */
namespace ussig {

struct Credentials {
    /** demo.ini 里的 sdkAppId。 */
    std::string appId;
    /** 签名结果；为空表示失败。 */
    std::string userSig;
};

Credentials Resolve(const DemoConfig& config, const std::string& userId, std::wstring* error);

}  // namespace ussig
