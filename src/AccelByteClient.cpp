#include "AccelByteClient.hpp"

#include <accelbyte/SDK/Client/AccelByteInstance.h>
#include <accelbyte/services/CloudSave/CloudSave.h>
#include <accelbyte/services/Iam/Iam.h>
#include <accelbyte/services/Leaderboard/Leaderboard.h>
#include <accelbyte/services/Social/Social.h>
#include <accelbyte/wrappers/iam/Iam.h>

#include "SdkParts.hpp"

#include <chrono>
#include <cstdlib>
#include <exception>
#include <future>
#include <memory>
#include <vector>
#include <nlohmann/json.hpp>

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
struct ProgressOutcome {
    Progress progress;
    bool found{false};
    bool ok{false};
};
std::future<ProgressOutcome> g_progressLoad;
std::vector<std::future<void>> g_progressSaves;
const char* kProgressKey = "letris-progress";

std::future<BoardOutcome> g_board;
std::vector<std::future<void>> g_submits;
bool g_boardDone{false};
BoardOutcome g_boardResult;

// Fire-and-forget uploads keep their std::future alive; drop the finished ones so the list stays short.
void Reap(std::vector<std::future<void>>& futures)
{
    for (auto it = futures.begin(); it != futures.end();) {
        if (it->wait_for(std::chrono::seconds(0)) == std::future_status::ready) it = futures.erase(it);
        else ++it;
    }
}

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

namespace {
std::string TokenFile() { return Env("AB_LETRIS_TOKEN_FILE", "letris-token.json"); }
}  // namespace

bool Init(std::string& error)
{
    try {
        // Settings come from the json files; four parts are replaced by Letris' own versions (SdkParts.hpp).
        // AB_LETRIS_FLAKY=N makes the first N leaderboard requests fail with 503, to watch the retry policy work.
        const int flaky = std::atoi(Env("AB_LETRIS_FLAKY", "0").c_str());
        auto config = accelbyte::AccelByteInstance::init();
        (void)config.from_settings();
        (void)config.with_debugger(std::make_unique<parts::LogStripDebugger>());
        (void)config.with_token_storage(std::make_unique<parts::FileTokenStorage>(TokenFile()));
        (void)config.with_http_retry(std::make_unique<parts::QuickRetry>(3, 250));
        if (flaky > 0) (void)config.with_http_client(std::make_unique<parts::FlakyHttpClient>(flaky, "/leaderboard/"));
        g_sdk = std::make_unique<Sdk>(config.build());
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
    if (g_progressLoad.valid()) g_progressLoad.wait();
    g_progressSaves.clear();
    g_sdk.reset();
}

bool IsReady() { return g_sdk != nullptr; }

namespace {
// Runs `login` (a blocking SDK call) on a worker thread. On success it also fetches the user id,
// which Social, Leaderboard and CloudSave all need.
template <typename LoginFn>
void StartLogin(const std::string& label, LoginFn login)
{
    if (!g_sdk || g_login.valid()) return;
    g_pendingEmail = label;
    Sdk* sdk = g_sdk.get();
    g_login = std::async(std::launch::async, [sdk, login]() {
        LoginOutcome out;
        try {
            auto result = login(**sdk);
            if (result.has_value()) {
                auto me = (*sdk)->get<accelbyte::iam::Iam>().users().get_my(accelbyte::iam::UsersGetMyRequest{}).get();
                if (me.has_value()) g_userId = me.value().user_id;
                out.ok = true;
            } else {
                out.error = Describe(result.error());
            }
        } catch (const std::exception& e) {
            out.error = e.what();
        }
        return out;
    });
}
}  // namespace

void BeginLogin(const std::string& email, const std::string& password)
{
    StartLogin(email, [email, password](auto& sdk) {
        return sdk.template get<accelbyte::wrappers::Iam>().oauth2().login_with_password(email, password).get();
    });
}

void BeginGuestLogin()
{
    StartLogin("guest", [](auto& sdk) {
        return sdk.template get<accelbyte::wrappers::Iam>().oauth2().login_with_device_id().get();
    });
}

bool HasSavedLogin() { return parts::FileTokenStorage::HasAny(TokenFile()); }

void BeginResumeLogin()
{
    StartLogin("saved session", [](auto& sdk) {
        return sdk.template get<accelbyte::wrappers::Iam>().oauth2().login_with_stored_refresh_token().get();
    });
}

std::vector<std::string> RecentLog(size_t count) { return parts::LogBuffer::Instance().Last(count); }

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
    Reap(g_submits);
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

void LoadProgress()
{
    if (!g_sdk || !g_loggedIn || g_userId.empty() || g_progressLoad.valid()) return;
    Sdk* sdk = g_sdk.get();
    const std::string userId = g_userId;
    g_progressLoad = std::async(std::launch::async, [sdk, userId]() {
        ProgressOutcome out;
        try {
            auto result = (*sdk)->get<accelbyte::cloud_save::CloudSave>().user_records().get(
                accelbyte::cloud_save::UserRecordsGetRequest(kProgressKey, userId)).get();
            if (result.has_value()) {
                const auto& v = result.value().value;
                auto s = v.find("scores");
                auto l = v.find("levels");
                if (s != v.end() && l != v.end()) {
                    out.progress.scores = s->second.get<std::vector<int>>();
                    out.progress.levels = l->second.get<std::vector<int>>();
                    out.found = true;
                }
                out.ok = true;
            } else if (result.error().status_code == 404) {
                out.ok = true;  // first time on this account: nothing saved yet
            }
        } catch (const std::exception&) {
        }
        return out;
    });
}

bool PollProgress(Progress& out, bool& found)
{
    if (!g_progressLoad.valid()) return false;
    if (g_progressLoad.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;
    ProgressOutcome r = g_progressLoad.get();
    if (!r.ok) return false;  // network trouble: keep the local scores, try again next login
    out = std::move(r.progress);
    found = r.found;
    return true;
}

void SaveProgress(const Progress& progress)
{
    if (!g_sdk || !g_loggedIn || g_userId.empty()) return;
    Sdk* sdk = g_sdk.get();
    const std::string userId = g_userId;
    const nlohmann::json body = {{"scores", progress.scores}, {"levels", progress.levels}};
    Reap(g_progressSaves);
    g_progressSaves.push_back(std::async(std::launch::async, [sdk, userId, body]() {
        try {
            // PUT creates the record on first save and replaces it afterwards.
            (*sdk)->get<accelbyte::cloud_save::CloudSave>().user_records().update(
                accelbyte::cloud_save::UserRecordsUpdateRequest(kProgressKey, userId, body)).get();
        } catch (const std::exception&) {
        }
    }));
}

}  // namespace ab
