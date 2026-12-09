#pragma once

#include <string>

/**
 * Demo 运行配置（读取 exe 同目录的 demo.ini）。
 *
 * ⚠️ 为便于本地跑通，demo 直接用 [trtc] secretKey 在本机签 userSig。
 *    SecretKey 是应用密钥：**不要提交到仓库、不要打包进客户端、不要发给别人**。
 *    生产环境必须由您的业务服务器签发短时 userSig，客户端只拿签名。
 */
struct DemoConfig {
    std::wstring trtcAppId;      // 必填：本地签名需要 sdkAppId
    std::wstring roomId;         // [A-Za-z0-9_-]{1,32}
    std::wstring anchorId;       // 主播身份：TRTC 进房的 userId
    std::wstring effectUserId;   // 特效画面身份：只订阅，不进房
    std::wstring imageUrl;       // 参考图，公网 http(s) 可达；留空 = 不预置场景
    int editingType = 0;         // 0 未指定 / 1 style_transfer / 2 virtual_tryon / 3 subject / 4 background
    int moderation = 0;          // 0 strict / 1 off
    int region = 0;              // 0 中国大陆（默认）/ 1 全球

    /** ⚠️ 仅用于 demo 本地签名；生产环境必须由服务端签发 userSig。 */
    std::wstring secretKey;

    /** 从 ini 读取；缺文件或缺字段时返回 false 并在 error 里给出可读原因。 */
    static DemoConfig Load(const std::wstring& iniPath, std::wstring* error);

    /** 本地预校验（比 SDK 更早给出人话提示；SDK 侧还会再校验一次）。 */
    bool Validate(std::wstring* error) const;
};

/** exe 所在目录（带尾部反斜杠）。 */
std::wstring ExecutableDirectory();

std::string WideToUtf8(const std::wstring& text);
std::wstring Utf8ToWide(const std::string& text);
