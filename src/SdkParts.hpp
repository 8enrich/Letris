#pragma once
// Four SDK parts that Letris replaces with its own versions. Each one implements a small SDK interface and
// is handed to AccelByteConfig before build(); the rest of the SDK stays untouched.
// Only AccelByteClient.cpp includes this header (it pulls in SDK headers).
#include <accelbyte/SDK/Http/DefaultHttpClient.h>
#include <accelbyte/SDK/Interfaces/IDebugger.h>
#include <accelbyte/SDK/Interfaces/IHttpClient.h>
#include <accelbyte/SDK/Interfaces/IHttpRetry.h>
#include <accelbyte/SDK/Interfaces/TokenStorage.h>
#include <accelbyte/SDK/Types/Error.h>

#include <atomic>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <optional>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace ab::parts {

// 1. Debugger: keeps the last lines the SDK logs, so the game can draw them.
// The SDK calls the debugger from whichever thread runs a request, and the render thread reads it,
// so every access takes the mutex.
class LogBuffer {
public:
    static LogBuffer& Instance()
    {
        static LogBuffer b;
        return b;
    }
    void Add(std::string line)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        lines_.push_back(std::move(line));
        if (lines_.size() > kMaxLines) lines_.pop_front();
    }
    std::vector<std::string> Last(size_t n)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const size_t count = std::min(n, lines_.size());
        return {lines_.end() - count, lines_.end()};
    }

private:
    static constexpr size_t kMaxLines = 64;
    std::mutex mutex_;
    std::deque<std::string> lines_;
};

class LogStripDebugger : public accelbyte::IDebugger {
public:
    void trace(const std::string& msg, const std::vector<accelbyte::LogField>& f = {}) override { Log(accelbyte::LogLevel::Trace, "TRACE", msg, f); }
    void debug(const std::string& msg, const std::vector<accelbyte::LogField>& f = {}) override { Log(accelbyte::LogLevel::Debug, "DEBUG", msg, f); }
    void info(const std::string& msg, const std::vector<accelbyte::LogField>& f = {}) override { Log(accelbyte::LogLevel::Info, "INFO", msg, f); }
    void warn(const std::string& msg, const std::vector<accelbyte::LogField>& f = {}) override { Log(accelbyte::LogLevel::Warn, "WARN", msg, f); }
    void error(const std::string& msg, const std::vector<accelbyte::LogField>& f = {}) override { Log(accelbyte::LogLevel::Error, "ERROR", msg, f); }
    void set_level(accelbyte::LogLevel level) override { level_ = level; }
    accelbyte::LogLevel get_level() const override { return level_; }

private:
    void Log(accelbyte::LogLevel level, const char* name, const std::string& msg, const std::vector<accelbyte::LogField>& fields)
    {
        if (level < level_) return;
        std::string line = std::string(name) + " " + msg;
        for (const auto& f : fields) line += " " + f.key + "=" + f.value;
        LogBuffer::Instance().Add(std::move(line));
    }
    // The SDK writes its HTTP request and response lines only when the level is exactly Trace.
    std::atomic<accelbyte::LogLevel> level_{accelbyte::LogLevel::Trace};
};

// 2. Token storage: keeps the refresh token in a file, so the next start can resume the session.
// The SDK hands over the token already obfuscated (XOR with the device id, then Base64). That is not
// encryption. A shipped game should use the platform's secure storage here instead of a plain file.
class FileTokenStorage : public accelbyte::TokenStorage {
public:
    explicit FileTokenStorage(std::string path) : path_(std::move(path)) {}

    static bool HasAny(const std::string& path)
    {
        std::ifstream in(path);
        if (!in) return false;
        auto j = nlohmann::json::parse(in, nullptr, false);
        return j.is_object() && !j.empty();
    }

    void save(const std::string& key, const accelbyte::StoredTokenData& data) override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto j = Read();
        j[key] = {{"refresh_token", data.encoded_refresh_token}, {"expires_at", data.expires_at_unix}};
        Write(j);
    }
    std::optional<accelbyte::StoredTokenData> load(const std::string& key) override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto j = Read();
        auto it = j.find(key);
        if (it == j.end() || !it->is_object()) return std::nullopt;
        accelbyte::StoredTokenData d;
        d.encoded_refresh_token = it->value("refresh_token", "");
        d.expires_at_unix = it->value("expires_at", int64_t{0});
        if (d.encoded_refresh_token.empty()) return std::nullopt;
        return d;
    }
    void remove(const std::string& key) override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto j = Read();
        j.erase(key);
        Write(j);
    }

private:
    nlohmann::json Read() const
    {
        std::ifstream in(path_);
        if (!in) return nlohmann::json::object();
        auto j = nlohmann::json::parse(in, nullptr, false);
        return j.is_object() ? j : nlohmann::json::object();
    }
    void Write(const nlohmann::json& j) const
    {
        std::ofstream out(path_, std::ios::trunc);
        out << j.dump(2);
    }
    std::string path_;
    std::mutex mutex_;
};

// 3. HTTP client: wraps the SDK's own client and answers 503 to the first `fail_first` requests whose
// URL contains `match`. Used to show the SDK's retries; every other request goes to the real client.
class FlakyHttpClient : public accelbyte::IHttpClient {
public:
    FlakyHttpClient(int fail_first, std::string match) : remaining_(fail_first), match_(std::move(match)) {}

    accelbyte::HttpResult send(const accelbyte::HttpRequest& req) override
    {
        if (req.url.find(match_) != std::string::npos && remaining_.fetch_sub(1) > 0) {
            accelbyte::HttpResponse resp;
            resp.status_code = 503;
            resp.method = req.method;
            resp.url = req.url;
            return resp;
        }
        return inner_.send(req);
    }

private:
    accelbyte::DefaultHttpClient inner_;
    std::atomic<int> remaining_;
    std::string match_;
};

// 4. Retry policy: a game wants an answer in about a second, not the SDK default of 1 s, 2 s, 4 s.
// Retries 503 and transport errors up to `max_retries` times, waiting a fixed `delay_ms` between tries.
// (The SDK still retries only GET, HEAD and OPTIONS unless a request opts in.)
class QuickRetry : public accelbyte::IHttpRetry {
public:
    QuickRetry(int max_retries, int delay_ms) : max_retries_(max_retries), delay_ms_(delay_ms) {}

    accelbyte::RetryDecision should_retry(const accelbyte::HttpRequest&, const accelbyte::HttpResponse* resp,
                                          const accelbyte::Error* err, int attempt) const override
    {
        // `attempt` counts tries so far, starting at 1.
        if (attempt > max_retries_) return {false, 0};
        if (err != nullptr) return {true, delay_ms_};
        if (resp != nullptr && resp->status_code == 503) return {true, delay_ms_};
        return {false, 0};
    }

private:
    int max_retries_;
    int delay_ms_;
};

}  // namespace ab::parts
