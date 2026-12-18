#include "AccelByteClient.hpp"

#include <accelbyte/SDK/Client/AccelByteInstance.h>

#include <exception>
#include <memory>

namespace ab {
namespace {
using Sdk = decltype(accelbyte::AccelByteInstance::init().from_settings().build());
std::unique_ptr<Sdk> g_sdk;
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

void Shutdown() { g_sdk.reset(); }
bool IsReady() { return g_sdk != nullptr; }

}  // namespace ab
