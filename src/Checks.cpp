#include "Checks.h"

#include <quench/core/Json.h>

#include <SDL3/SDL_time.h>

#include <algorithm>
#include <array>
#include <format>

namespace demo {

using namespace quench;

namespace {

constexpr std::array kItems{
    CheckItem{"water.motion", "water", "The sea in motion",
              "Check the waves, foam and hull motion while looking toward the lagoon.",
              "set sea breeze\nset view lagoon\nset freeze 0"},
};

CheckStatus parseStatus(std::string_view text) {
    if (text == "ok") return CheckStatus::Ok;
    if (text == "problem") return CheckStatus::Problem;
    if (text == "skipped") return CheckStatus::Skipped;
    return CheckStatus::Pending;
}

} // namespace

std::span<const CheckItem> checkItems() { return kItems; }

const char* checkStatusName(CheckStatus status) {
    switch (status) {
    case CheckStatus::Pending: return "pending";
    case CheckStatus::Ok: return "ok";
    case CheckStatus::Problem: return "problem";
    case CheckStatus::Skipped: return "skipped";
    }
    return "pending";
}

std::vector<CheckResult> emptyCheckResults() {
    std::vector<CheckResult> results;
    for (const CheckItem& item : kItems) results.push_back({.id = std::string(item.id)});
    return results;
}

Result<std::vector<CheckResult>> parseCheckResults(const std::string& text) {
    Result<json::Value> parsed = json::parse(text);
    if (!parsed) return Error{parsed.error()};
    if (!parsed->isObject() || (*parsed)["version"].numberOr(0.0) != 1.0) return Error{"not a version 1 check file"};
    std::vector<CheckResult> results = emptyCheckResults();
    for (const json::Value& entry : (*parsed)["items"].array) {
        const std::string id = entry["id"].stringOr("");
        const auto found =
            std::find_if(results.begin(), results.end(), [&](const CheckResult& r) { return r.id == id; });
        if (found == results.end()) continue;
        found->status = parseStatus(entry["status"].stringOr("pending"));
        found->note = entry["note"].stringOr("");
        found->backend = entry["backend"].stringOr("");
        found->time = entry["time"].stringOr("");
    }
    return results;
}

std::string writeCheckResults(const CheckRun& run, std::span<const CheckResult> results) {
    json::Value v = json::Value::makeObject();
    v.object["version"] = json::Value::makeNumber(1);
    v.object["app"] = json::Value::makeString(run.app);
    v.object["app_version"] = json::Value::makeString(run.version);
    v.object["build"] = json::Value::makeString(run.build);
    v.object["backend"] = json::Value::makeString(run.backend);
    v.object["driver"] = json::Value::makeString(run.driver);
    v.object["device"] = json::Value::makeString(run.device);
    v.object["platform"] = json::Value::makeString(run.platform);
    v.object["written"] = json::Value::makeString(utcNow());
    json::Value items = json::Value::makeArray();
    int counts[4] = {};
    for (std::size_t i = 0; i < results.size() && i < kItems.size(); ++i) {
        const CheckResult& r = results[i];
        ++counts[int(r.status)];
        json::Value item = json::Value::makeObject();
        item.object["id"] = json::Value::makeString(r.id);
        item.object["section"] = json::Value::makeString(std::string(kItems[i].section));
        item.object["title"] = json::Value::makeString(std::string(kItems[i].title));
        item.object["status"] = json::Value::makeString(checkStatusName(r.status));
        item.object["note"] = json::Value::makeString(r.note);
        item.object["backend"] = json::Value::makeString(r.backend);
        item.object["time"] = json::Value::makeString(r.time);
        items.array.push_back(std::move(item));
    }
    v.object["items"] = std::move(items);
    json::Value summary = json::Value::makeObject();
    for (const CheckStatus s : {CheckStatus::Pending, CheckStatus::Ok, CheckStatus::Problem, CheckStatus::Skipped})
        summary.object[checkStatusName(s)] = json::Value::makeNumber(counts[int(s)]);
    v.object["summary"] = std::move(summary);
    return json::write(v) + "\n";
}

std::string utcNow() {
    SDL_Time now = 0;
    SDL_DateTime t{};
    if (!SDL_GetCurrentTime(&now) || !SDL_TimeToDateTime(now, &t, false)) return {};
    return std::format("{:04}-{:02}-{:02}T{:02}:{:02}:{:02}Z", t.year, t.month, t.day, t.hour, t.minute, t.second);
}

} // namespace demo
