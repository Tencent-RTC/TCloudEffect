#include "EffectUserId.h"

#include <windows.h>
#include <bcrypt.h>

#include <cstdio>
#include <cstdlib>

namespace effectid {
namespace {

/** 4 位 hex 随机后缀：优先系统 CSPRNG，失败时退回 tick+rand。 */
std::string RandomHex4() {
    unsigned char bytes[2] = {0, 0};
    // BCryptGenRandom 返回 NTSTATUS，0 即成功。
    if (BCryptGenRandom(nullptr, bytes, sizeof(bytes), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) {
        const unsigned int fallback =
            static_cast<unsigned int>(::GetTickCount()) ^ static_cast<unsigned int>(::rand());
        bytes[0] = static_cast<unsigned char>(fallback & 0xFF);
        bytes[1] = static_cast<unsigned char>((fallback >> 8) & 0xFF);
    }
    char buffer[8];
    std::snprintf(buffer, sizeof(buffer), "%02x%02x", bytes[0], bytes[1]);
    return std::string(buffer);
}

}  // namespace

std::string MakeEffectUserId(const std::string& roomId) {
    const std::string suffix = RandomHex4();
    const std::string withRoom = "ai_" + roomId + "_" + suffix;
    if (withRoom.size() <= 32) return withRoom;
    return "ai_" + suffix + RandomHex4();
}

}  // namespace effectid
