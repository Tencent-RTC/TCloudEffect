#pragma once

#include <string>

/**
 * 特效画面身份 id 的生成规则。
 *
 *   "ai_" + roomId + "_" + 4 位 hex；超过 32 字节（云特效 SDK 的 ID 上限）时
 *   退化成 "ai_" + 4hex + 4hex。
 *
 * ⚠️ 这和签名没有关系：userSig 由 demo 本地生成，这里只决定「特效那个身份叫什么」。
 */
namespace effectid {

std::string MakeEffectUserId(const std::string& roomId);

}  // namespace effectid
