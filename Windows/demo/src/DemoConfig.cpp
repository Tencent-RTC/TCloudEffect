#include "DemoConfig.h"

#include <windows.h>

#include <cstdlib>
#include <cwchar>

namespace {

std::wstring ReadIni(const wchar_t* section, const wchar_t* key, const std::wstring& iniPath,
                     const wchar_t* fallback = L"") {
    wchar_t buffer[1024] = {0};
    ::GetPrivateProfileStringW(section, key, fallback, buffer, _countof(buffer), iniPath.c_str());
    std::wstring value(buffer);
    // 去掉首尾空白：ini 里手写空格很常见
    const std::wstring space = L" \t\r\n";
    const std::wstring::size_type first = value.find_first_not_of(space);
    if (first == std::wstring::npos) return std::wstring();
    const std::wstring::size_type last = value.find_last_not_of(space);
    return value.substr(first, last - first + 1);
}

int ReadIniInt(const wchar_t* section, const wchar_t* key, const std::wstring& iniPath,
               int fallback) {
    return static_cast<int>(
        ::GetPrivateProfileIntW(section, key, fallback, iniPath.c_str()));
}

/** 与云特效 SDK 的 ID_PATTERN 一致：^[a-zA-Z0-9_-]{1,32}$ */
bool IsValidId(const std::wstring& value) {
    if (value.empty() || value.size() > 32) return false;
    for (std::wstring::size_type i = 0; i < value.size(); ++i) {
        const wchar_t c = value[i];
        const bool ok = (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') ||
                        (c >= L'0' && c <= L'9') || c == L'_' || c == L'-';
        if (!ok) return false;
    }
    return true;
}

bool StartsWith(const std::wstring& value, const wchar_t* prefix) {
    const std::wstring::size_type length = wcslen(prefix);
    return value.size() >= length && value.compare(0, length, prefix) == 0;
}

}  // namespace

std::wstring ExecutableDirectory() {
    wchar_t path[MAX_PATH] = {0};
    ::GetModuleFileNameW(nullptr, path, _countof(path));
    std::wstring full(path);
    const std::wstring::size_type slash = full.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return std::wstring();
    return full.substr(0, slash + 1);
}

std::string WideToUtf8(const std::wstring& text) {
    if (text.empty()) return std::string();
    const int length = ::WideCharToMultiByte(CP_UTF8, 0, text.c_str(),
                                             static_cast<int>(text.size()), nullptr, 0, nullptr,
                                             nullptr);
    if (length <= 0) return std::string();
    std::string out(static_cast<std::size_t>(length), '\0');
    ::WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), &out[0], length,
                          nullptr, nullptr);
    return out;
}

std::wstring Utf8ToWide(const std::string& text) {
    if (text.empty()) return std::wstring();
    const int length = ::MultiByteToWideChar(CP_UTF8, 0, text.c_str(),
                                             static_cast<int>(text.size()), nullptr, 0);
    if (length <= 0) return std::wstring();
    std::wstring out(static_cast<std::size_t>(length), L'\0');
    ::MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), &out[0], length);
    return out;
}

DemoConfig DemoConfig::Load(const std::wstring& iniPath, std::wstring* error) {
    DemoConfig config;
    const DWORD attributes = ::GetFileAttributesW(iniPath.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        if (error != nullptr) {
            *error = L"未找到配置文件：" + iniPath + L"\n请从 demo.ini.example 复制一份并填写。";
        }
        return config;
    }

    config.trtcAppId = ReadIni(L"trtc", L"sdkAppId", iniPath);
    config.roomId = ReadIni(L"trtc", L"roomId", iniPath);
    config.anchorId = ReadIni(L"trtc", L"userId", iniPath);

    config.effectUserId = ReadIni(L"effect", L"effectUserId", iniPath);
    config.imageUrl = ReadIni(L"effect", L"imageUrl", iniPath);
    // 默认 0 = 未指定：表示「没有预置场景」，进房后不自动建任务，等用户显式选场景。
    config.editingType = ReadIniInt(L"effect", L"editingType", iniPath, 0);
    config.moderation = ReadIniInt(L"effect", L"moderation", iniPath, 0);
    config.region = ReadIniInt(L"effect", L"region", iniPath, 0);

    // demo 本地签名材料（生产环境请改为服务端签发）。
    config.secretKey = ReadIni(L"trtc", L"secretKey", iniPath);

    return config;
}

bool DemoConfig::Validate(std::wstring* error) const {
    if (trtcAppId.empty()) {
        if (error) *error = L"[trtc] sdkAppId 必填（本地签名需要）";
        return false;
    }
    {
        bool allDigits = true;
        for (std::size_t i = 0; i < trtcAppId.size(); ++i) {
            const wchar_t c = trtcAppId[i];
            if (c < L'0' || c > L'9') {
                allDigits = false;
                break;
            }
        }
        if (!allDigits) {
            if (error) *error = L"[trtc] sdkAppId 只能是数字";
            return false;
        }
    }
    if (secretKey.empty()) {
        if (error) {
            *error = L"[trtc] secretKey 必填（仅用于 demo 本地签名；生产环境请改为服务端签发）";
        }
        return false;
    }
    if (!IsValidId(roomId)) {
        if (error) *error = L"[trtc] roomId 只能是字母/数字/下划线/连字符，长度 1~32";
        return false;
    }
    if (!IsValidId(anchorId)) {
        if (error) *error = L"[trtc] userId（主播身份）只能是字母/数字/下划线/连字符，长度 1~32";
        return false;
    }
    // effectUserId 允许留空：留空时按 demo 规则自动生成 ai_<roomId>_<4hex>。
    if (!effectUserId.empty() && !IsValidId(effectUserId)) {
        if (error) *error = L"[effect] effectUserId 只能是字母/数字/下划线/连字符，长度 1~32";
        return false;
    }
    if (!effectUserId.empty() && anchorId == effectUserId) {
        // ⚠️ 互换/相同的结果是：任务 on_live 成功、计费开始，但画面永远不出现。
        if (error) *error = L"主播身份 userId 与特效身份 effectUserId 必须不同";
        return false;
    }
    // imageUrl / editingType 允许留空：留空表示「不预置场景」，进房后不会自动建任务，
    // 由用户在右侧场景面板选好后点「应用场景」才建（建任务必然带一张参考图，SDK 要求必填）。
    if (!imageUrl.empty()) {
        if (!StartsWith(imageUrl, L"http://") && !StartsWith(imageUrl, L"https://")) {
            if (error) *error = L"[effect] imageUrl 必须是公网可访问的 http(s) 图片地址";
            return false;
        }
        // 预置了参考图就必须同时给出合法场景类型，否则 createEffectClient() 会拒绝。
        if (editingType < 1 || editingType > 4) {
            if (error) *error = L"[effect] 配置了 imageUrl 时 editingType 只能是 1~4";
            return false;
        }
    } else if (editingType < 0 || editingType > 4) {
        if (error) *error = L"[effect] editingType 只能是 0~4";
        return false;
    }
    if (moderation < 0 || moderation > 1) {
        if (error) *error = L"[effect] moderation 只能是 0（严格）或 1（关闭）";
        return false;
    }
    if (region < 0 || region > 1) {
        if (error) *error = L"[effect] region 只能是 0（中国大陆）或 1（全球）";
        return false;
    }
    return true;
}
