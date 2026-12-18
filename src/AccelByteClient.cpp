#include "AccelByteClient.hpp"

#include <accelbyte/SDK/Client/AccelByteInstance.h>
#include <accelbyte/wrappers/iam/Iam.h>

#include <chrono>
#include <exception>
#include <future>
#include <memory>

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
bool g_loggedIn{false};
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
    if (g_login.valid()) g_login.wait();  // never destroy the SDK under a running request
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
}

}  // namespace ab
