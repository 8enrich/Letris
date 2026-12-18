#pragma once
// Thin facade over the AccelByte C++ SDK. Deliberately free of SDK headers so the game code
// (which includes raylib.h) never sees windows.h / winsock pulled in by the SDK.
#include <string>

namespace ab {

enum class LoginState { Idle, Pending, Succeeded, Failed };

// Builds the SDK instance from accelbyte_sdk_config.json / accelbyte_sdk_oauth.json
// (working directory or ~/.accelbyte). Returns false and fills `error` on failure.
bool Init(std::string& error);
void Shutdown();
bool IsReady();

// Email + password login. The SDK call blocks on the network, so it runs on a worker
// thread: call BeginLogin once, then poll PollLogin() every frame (it never blocks).
void BeginLogin(const std::string& email, const std::string& password);
LoginState PollLogin(std::string& error);  // `error` is filled when the state is Failed
bool IsLoggedIn();
const std::string& UserLabel();  // email of the logged-in user
void Logout();

}  // namespace ab
