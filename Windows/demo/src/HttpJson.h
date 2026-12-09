#pragma once

#include <string>

/**
 * 极小的 WinHTTP GET 封装 —— 只为下载场景缩略图。
 *
 * 与云特效 SDK 内部的传输层是两份代码，刻意不共享：这里只是 demo 的 UI 工具，
 * 保持 demo 侧依赖最少。
 */
namespace httpjson {

/** GET 一段二进制（用于下载场景缩略图），超时 8 秒，最大 2MB。 */
bool GetBinary(const std::wstring& url, std::string* bytes, std::wstring* error);

}  // namespace httpjson
