#pragma once
// Thin facade over the AccelByte C++ SDK. Deliberately free of SDK headers so the game code
// (which includes raylib.h) never sees windows.h / winsock pulled in by the SDK.
#include <string>
#include <vector>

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
// "Login as guest": the SDK logs in with this machine's device id (an anonymous account that
// persists on the device).
void BeginGuestLogin();
// "Continue": logs in with the refresh token the previous login left in the token file.
bool HasSavedLogin();
void BeginResumeLogin();
// The last `count` lines the SDK logged (newest last), for the on-screen log strip.
std::vector<std::string> RecentLog(size_t count);
LoginState PollLogin(std::string& error);  // `error` is filled when the state is Failed
bool IsLoggedIn();
const std::string& UserLabel();  // email of the logged-in user
void Logout();

// --- Leaderboard -------------------------------------------------------------------------
// Scores flow through two SDK modules: Social updates the player's stat (MAX strategy, so only
// a personal best counts) and Leaderboard ranks everyone by that stat. Both codes must exist in
// the namespace; override the defaults with AB_LETRIS_STAT_CODE / AB_LETRIS_LEADERBOARD_CODE.
void SubmitScore(int score);  // fire and forget; no-op when logged out

struct LeaderboardEntry {
    int rank{0};
    std::string userId;
    double points{0};
    bool isMe{false};
};
enum class LeaderboardState { Idle, Loading, Ready, Failed };
void RefreshLeaderboard(int limit = 5);  // async; no-op while a refresh is running
LeaderboardState PollLeaderboard(std::vector<LeaderboardEntry>& entries, std::string& error);

// --- Cloud save --------------------------------------------------------------------------
// One CloudSave player record ("letris-progress") holds the player's personal top-5, so it
// follows the account to any device. The game decides what to store; the facade only moves it.
struct Progress {
    std::vector<int> scores;
    std::vector<int> levels;
};
void LoadProgress();                          // async; no-op when logged out
bool PollProgress(Progress& out, bool& found);  // true once per load; `found` is false for a new player
void SaveProgress(const Progress& progress);  // async fire and forget

}  // namespace ab
