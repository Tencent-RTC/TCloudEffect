#include "EffectUserId.h"

#include <cstdio>
#include <cstdlib>

namespace effectid {
namespace {

/** 4 hex chars from the system CSPRNG (arc4random is available on macOS). */
std::string RandomHex4() {
    unsigned char bytes[2] = {0, 0};
    arc4random_buf(bytes, sizeof(bytes));
    char buffer[8];
    std::snprintf(buffer, sizeof(buffer), "%02x%02x", bytes[0], bytes[1]);
    return std::string(buffer);
}

std::string MakeId(const std::string& prefix, const std::string& roomId) {
    const std::string suffix = RandomHex4();
    const std::string withRoom = prefix + "_" + roomId + "_" + suffix;
    if (withRoom.size() <= 32) return withRoom;
    return prefix + "_" + suffix + RandomHex4();
}

}  // namespace

std::string MakeEffectUserId(const std::string& roomId) { return MakeId("ai", roomId); }

std::string MakeViewerUserId(const std::string& roomId) { return MakeId("view", roomId); }

}  // namespace effectid
