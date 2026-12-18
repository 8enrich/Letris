#pragma once
// Thin facade over the AccelByte C++ SDK. Deliberately free of SDK headers so the game code
// (which includes raylib.h) never sees windows.h / winsock pulled in by the SDK.
#include <string>

namespace ab {

// Builds the SDK instance from accelbyte_sdk_config.json / accelbyte_sdk_oauth.json
// (working directory or ~/.accelbyte). Returns false and fills `error` on failure.
bool Init(std::string& error);
void Shutdown();
bool IsReady();

}  // namespace ab
