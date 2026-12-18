#include "AccelByteClient.hpp"

#include <accelbyte/SDK/Client/AccelByteInstance.h>
#include <accelbyte/services/Iam/Iam.h>
#include <accelbyte/services/Leaderboard/Leaderboard.h>
#include <accelbyte/services/Social/Social.h>
#include <accelbyte/wrappers/iam/Iam.h>

#include <chrono>
#include <cstdlib>
#include <exception>
#include <future>
#include <memory>
#include <vector>

namespace ab {
namespace {
using Sdk = decltype(accelbyte::AccelByteInstance::init().from_settings().build());

struct LoginOutcome {
    bool ok{false};
    std::string error;
};

std::unique_ptr<Sdk> g_sdk;
std::future<LoginOutcome> g_login;
std::string g_pendingEmail;
std::string g_email;
std::string g_userId;
bool g_loggedIn{false};

struct BoardOutcome {
    std::vector<LeaderboardEntry> entries;
    std::string error;
    bool ok{false};
};
std::future<BoardOutcome> g_board;
std::vector<std::future<void>> g_submits;
bool g_boardDone{false};
BoardOutcome g_boardResult;

std::string Env(const char* name, const char* fallback)
{
    const char* v = std::getenv(name);
    return (v && *v) ? v : fallback;
}
std::string StatCode() { return Env("AB_LETRIS_STAT_CODE", "letris-highscore"); }
std::string BoardCode() { return Env("AB_LETRIS_LEADERBOARD_CODE", "letris-highscore"); }

std::string Describe(const accelbyte::Error& e)
{
    return e.message + " (http " + std::to_string(e.status_code) + ")";
}
}  // namespace

bool Init(std::string& error)
{
    try {
        g_sdk = std::make_unique<Sdk>(accelbyte::AccelByteInstance::init().from_settings().build());
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}

void Shutdown()
{
    // never destroy the SDK under a running request
    if (g_login.valid()) g_login.wait();
    if (g_board.valid()) g_board.wait();
    g_submits.clear();  // std::async futures wait in their destructor
    g_sdk.reset();
}

bool IsReady() { return g_sdk != nullptr; }

void BeginLogin(const std::string& email, const std::string& password)
{
    if (!g_sdk || g_login.valid()) return;
    g_pendingEmail = email;
    Sdk* sdk = g_sdk.get();
    g_login = std::async(std::launch::async, [sdk, email, password]() {
        LoginOutcome out;
        try {
            auto result = (*sdk)->get<accelbyte::wrappers::Iam>().oauth2().login_with_password(email, password).get();
            if (result.has_value()) {
                // The leaderboard needs our user id, so fetch it while we are on the worker thread.
                auto me = (*sdk)->get<accelbyte::iam::Iam>().users().get_my(accelbyte::iam::UsersGetMyRequest{}).get();
                if (me.has_value()) g_userId = me.value().user_id;
                out.ok = true;
            } else {
                const auto& e = result.error();
                out.error = e.message + " (http " + std::to_string(e.status_code) + ")";
            }
        } catch (const std::exception& e) {
            out.error = e.what();
        }
        return out;
    });
}

LoginState PollLogin(std::string& error)
{
    if (!g_login.valid()) return g_loggedIn ? LoginState::Succeeded : LoginState::Idle;
    if (g_login.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return LoginState::Pending;
    LoginOutcome out = g_login.get();
    if (out.ok) {
        g_loggedIn = true;
        g_email = g_pendingEmail;
        return LoginState::Succeeded;
    }
    error = out.error;
    return LoginState::Failed;
}

bool IsLoggedIn() { return g_loggedIn; }
const std::string& UserLabel() { return g_email; }

void Logout()
{
    if (g_sdk && g_loggedIn) {
        try {
            (*g_sdk)->get<accelbyte::wrappers::Iam>().oauth2().logout().get();
        } catch (const std::exception&) {
        }
    }
    g_loggedIn = false;
    g_email.clear();
    g_userId.clear();
}

void SubmitScore(int score)
{
    if (!g_sdk || !g_loggedIn || g_userId.empty() || score <= 0) return;
    Sdk* sdk = g_sdk.get();
    const std::string userId = g_userId, stat = StatCode();
    g_submits.push_back(std::async(std::launch::async, [sdk, userId, stat, score]() {
        try {
            auto social = (*sdk)->get<accelbyte::social::Social>();
            // First play: the stat item does not exist yet. Creating it again later just fails, which is fine.
            social.user_stat_values().create(accelbyte::social::UserStatValuesCreateRequest(stat, userId)).get();
            accelbyte::social::models::StatItemUpdate body;
            body.update_strategy = "MAX";  // keep the personal best only
            body.value = score;
            accelbyte::social::UserStatValuesUpdateRequest req(stat, userId, body);
            social.user_stat_values().update(req).get();
        } catch (const std::exception&) {
        }
    }));
}

void RefreshLeaderboard(int limit)
{
    if (!g_sdk || !g_loggedIn || g_board.valid()) return;
    g_boardDone = false;
    Sdk* sdk = g_sdk.get();
    const std::string userId = g_userId, code = BoardCode();
    g_board = std::async(std::launch::async, [sdk, userId, code, limit]() {
        BoardOutcome out;
        try {
            accelbyte::leaderboard::GlobalRankingsListAllTimeRequest req(code);
            req.limit = limit;
            auto result = (*sdk)->get<accelbyte::leaderboard::Leaderboard>().global_rankings().list_all_time(req).get();
            if (!result.has_value()) {
                out.error = Describe(result.error());
                return out;
            }
            int rank = 1;
            for (const auto& p : result.value().data) {
                out.entries.push_back({rank++, p.user_id, p.point, p.user_id == userId});
            }
            out.ok = true;
        } catch (const std::exception& e) {
            out.error = e.what();
        }
        return out;
    });
}

LeaderboardState PollLeaderboard(std::vector<LeaderboardEntry>& entries, std::string& error)
{
    if (g_board.valid()) {
        if (g_board.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return LeaderboardState::Loading;
        g_boardResult = g_board.get();
        g_boardDone = true;
    }
    if (!g_boardDone) return LeaderboardState::Idle;
    if (!g_boardResult.ok) {
        error = g_boardResult.error;
        return LeaderboardState::Failed;
    }
    entries = g_boardResult.entries;
    return LeaderboardState::Ready;
}

}  // namespace ab
