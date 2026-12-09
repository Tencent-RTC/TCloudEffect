#include "DemoConfig.h"

#include <cctype>
#include <fstream>

#include "EffectUserId.h"

namespace {

std::string Trim(const std::string& value) {
    const std::string space = " \t\r\n";
    const std::string::size_type first = value.find_first_not_of(space);
    if (first == std::string::npos) return std::string();
    const std::string::size_type last = value.find_last_not_of(space);
    return value.substr(first, last - first + 1);
}

bool StartsWith(const std::string& value, const char* prefix) {
    const std::string p(prefix);
    return value.size() >= p.size() && value.compare(0, p.size(), p) == 0;
}

bool IsValidId(const std::string& value) {
    if (value.empty() || value.size() > 32) return false;
    for (std::string::size_type i = 0; i < value.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(value[i]);
        if (std::isalnum(c) != 0 || c == '_' || c == '-') continue;
        return false;
    }
    return true;
}

int ToInt(const std::string& value, int fallback) {
    if (value.empty()) return fallback;
    try {
        return std::stoi(value);
    } catch (...) {
        return fallback;
    }
}

}  // namespace

bool DemoConfig::Load(const std::string& path, DemoConfig* out, std::string* error) {
    std::ifstream in(path.c_str());
    if (!in) {
        if (error) *error = "无法打开配置文件：" + path;
        return false;
    }

    DemoConfig config;

    std::string section;
    std::string line;
    while (std::getline(in, line)) {
        line = Trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        if (line.front() == '[' && line.back() == ']') {
            section = Trim(line.substr(1, line.size() - 2));
            continue;
        }
        const std::string::size_type eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = Trim(line.substr(0, eq));
        const std::string value = Trim(line.substr(eq + 1));

        if (section == "trtc") {
            if (key == "sdkAppId") config.sdkAppId = value;
            else if (key == "secretKey") config.secretKey = value;
            else if (key == "roomId") config.roomId = value;
            else if (key == "userId") config.anchorId = value;
        } else if (section == "effect") {
            if (key == "effectUserId") config.effectUserId = value;
            else if (key == "imageUrl") config.imageUrl = value;
            else if (key == "editingType") config.editingType = ToInt(value, 0);
            else if (key == "moderation") config.moderation = ToInt(value, 0);
            else if (key == "region") config.region = ToInt(value, 0);
        }
    }

    if (config.effectUserId.empty() && !config.roomId.empty()) {
        config.effectUserId = effectid::MakeEffectUserId(config.roomId);
    }

    *out = std::move(config);
    return out->Validate(error);
}

bool DemoConfig::Validate(std::string* error) const {
    if (sdkAppId.empty()) {
        if (error) *error = "[trtc] sdkAppId 必填（本地签名需要）";
        return false;
    }
    for (std::string::size_type i = 0; i < sdkAppId.size(); ++i) {
        if (sdkAppId[i] < '0' || sdkAppId[i] > '9') {
            if (error) *error = "[trtc] sdkAppId 只能是数字";
            return false;
        }
    }
    if (secretKey.empty()) {
        if (error) {
            *error = "[trtc] secretKey 必填（仅用于 demo 本地签名；生产环境请改为服务端签发）";
        }
        return false;
    }
    if (!IsValidId(roomId)) {
        if (error) *error = "[trtc] roomId 只能是字母/数字/下划线/连字符，长度 1~32";
        return false;
    }
    if (!IsValidId(anchorId)) {
        if (error) *error = "[trtc] userId（主播身份）只能是字母/数字/下划线/连字符，长度 1~32";
        return false;
    }
    if (!IsValidId(effectUserId)) {
        if (error) *error = "[effect] effectUserId 只能是字母/数字/下划线/连字符，长度 1~32";
        return false;
    }
    if (anchorId == effectUserId) {
        if (error) *error = "主播身份 userId 与特效身份 effectUserId 必须不同";
        return false;
    }
    if (!imageUrl.empty()) {
        if (!StartsWith(imageUrl, "http://") && !StartsWith(imageUrl, "https://")) {
            if (error) *error = "[effect] imageUrl 必须是公网可访问的 http(s) 图片地址";
            return false;
        }
        if (editingType < 1 || editingType > 4) {
            if (error) *error = "[effect] 配置了 imageUrl 时 editingType 只能是 1~4";
            return false;
        }
    } else if (editingType < 0 || editingType > 4) {
        if (error) *error = "[effect] editingType 只能是 0~4";
        return false;
    }
    if (moderation < 0 || moderation > 1) {
        if (error) *error = "[effect] moderation 只能是 0（严格）或 1（关闭）";
        return false;
    }
    if (region < 0 || region > 1) {
        if (error) *error = "[effect] region 只能是 0（中国大陆）或 1（全球）";
        return false;
    }
    return true;
}
