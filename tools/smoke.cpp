// Console check of the SDK parts without the game window: login (saved session or guest), then the leaderboard.
// Build: cmake -DLETRIS_SMOKE=ON ... then build target letris_smoke. Run it from the folder with the SDK json files.
#include "../src/AccelByteClient.hpp"

#include <chrono>
#include <cstdio>
#include <string>
#include <thread>

using Clock = std::chrono::steady_clock;

int main()
{
    std::string error;
    if (!ab::Init(error)) {
        std::printf("init failed: %s\n", error.c_str());
        return 1;
    }
    const bool resume = ab::HasSavedLogin();
    std::printf("saved login: %s\n", resume ? "yes" : "no");
    auto t0 = Clock::now();
    if (resume) ab::BeginResumeLogin(); else ab::BeginGuestLogin();
    ab::LoginState st;
    while ((st = ab::PollLogin(error)) == ab::LoginState::Pending) std::this_thread::sleep_for(std::chrono::milliseconds(20));
    std::printf("login via %s: %s %s (%lld ms)\n", resume ? "stored refresh token" : "device id",
                st == ab::LoginState::Succeeded ? "ok" : "FAILED", error.c_str(),
                (long long)std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - t0).count());
    if (st != ab::LoginState::Succeeded) { ab::Shutdown(); return 2; }

    t0 = Clock::now();
    ab::RefreshLeaderboard(5);
    std::vector<ab::LeaderboardEntry> entries;
    ab::LeaderboardState ls;
    while ((ls = ab::PollLeaderboard(entries, error)) == ab::LeaderboardState::Loading || ls == ab::LeaderboardState::Idle)
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    std::printf("leaderboard: %s %s (%lld ms)\n", ls == ab::LeaderboardState::Ready ? "ok" : "FAILED", error.c_str(),
                (long long)std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - t0).count());
    for (const auto& e : entries) std::printf("  %d. %.6s %d%s\n", e.rank, e.userId.c_str(), (int)e.points, e.isMe ? " (me)" : "");

    std::printf("--- SDK log (last 40 lines) ---\n");
    for (const auto& line : ab::RecentLog(40)) std::printf("%s\n", line.c_str());
    ab::Shutdown();
    return 0;
}
