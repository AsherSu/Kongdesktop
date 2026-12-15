#pragma once
#include "core/dynamic_island/codex_activity.h"
#include "vendor/nlohmann/json.hpp"
#include <windows.h>
#include <cmath>
#include <cctype>
#include <cwchar>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string_view>

namespace kongdesktop::codex {
// Match a turn against its own boundary. Subtract cumulative counters, since
// last_token_usage is one model request and a turn can make many requests.
inline TokenUsage ReadCounters(std::string_view tail,const std::string& turn,bool complete) {
    TokenUsage result;
    bool boundary=false, sampled=false;
    const auto delta=[&](std::uint64_t in,std::uint64_t out,std::uint64_t cached) {
        if (result.input>=in && result.output>=out && result.cached>=cached &&
            result.input-in>=result.cached-cached) {
            result.input-=in; result.output-=out; result.cached-=cached;
        } else result.input=result.output=result.cached=0;
        return result;
    };
    while (!tail.empty()) {
        auto pos=tail.rfind('\n');
        auto line=tail.substr(pos==tail.npos?0:pos+1);
        tail=pos==tail.npos ? std::string_view{} : tail.substr(0,pos);
        if ((!complete && tail.empty()) || line.size()>16384) continue;
        const auto prefix=line.substr(0,256);
        if (prefix.find("\"event_msg\"")==prefix.npos ||
            (prefix.find("\"token_count\"")==prefix.npos && prefix.find("\"task_started\"")==prefix.npos)) continue;
        const auto msg=nlohmann::json::parse(line,nullptr,false);
        if (!msg.is_object() || !msg.contains("payload") || !msg["payload"].is_object() ||
            !msg.contains("type") || msg["type"]!="event_msg") continue;
        const auto& p=msg["payload"];
        if (!p.contains("type")) continue;
        if (p["type"]=="task_started") {
            if (boundary || !p.contains("turn_id") || p["turn_id"]!=turn) {
                result.input=result.output=result.cached=0;
                return result;
            }
            boundary=true;
            continue;
        }
        if (p["type"]!="token_count" || (sampled && !boundary)) continue;
        if (!sampled && p.contains("rate_limits")) {
            const auto& limits=p["rate_limits"];
            for (const auto* key:{"primary","secondary"}) {
                if (!limits.contains(key) || (limits.contains("limit_id") && limits["limit_id"]!="codex")) continue;
                const auto& r=limits[key];
                if (!r.contains("used_percent") || !r["used_percent"].is_number() || !r.contains("window_minutes")) continue;
                if (r.contains("resets_at") && r["resets_at"].is_number() && r["resets_at"].get<double>()<=std::time(nullptr)) continue;
                const double used=r["used_percent"].get<double>();
                if (used<0 || used>100) continue;
                const int left=static_cast<int>(std::round(100-used));
                if (r["window_minutes"]==300) result.fiveHourLeft=left;
                if (r["window_minutes"]==10080) result.weekLeft=left;
            }
        }
        if (!p.contains("info") || !p["info"].contains("total_token_usage")) continue;
        const auto& counts=p["info"]["total_token_usage"];
        auto number=[&](const char* key) -> std::uint64_t {
            return counts.contains(key) && counts[key].is_number_unsigned()?counts[key].get<std::uint64_t>():0;
        };
        const auto in=number("input_tokens"),out=number("output_tokens"),cached=number("cached_input_tokens");
        if (in>1000000000000000ULL || out>1000000000000000ULL || !number("total_tokens") ||
            in+out!=number("total_tokens") || cached>in) continue;
        if (sampled) return delta(in,out,cached);
        result.session=in+out;
        if (boundary) return result; // No model request in this turn yet.
        result.input=in; result.output=out; result.cached=cached;
        sampled=true;
    }
    if (!complete || !boundary) result.input=result.output=result.cached=0;
    return result;
}

// UUIDv7 encodes the session creation time. Search just that day's local
// session directory. Never open a path supplied by a hook payload.
inline TokenUsage LocalUsage(const std::string& session,const std::string& turn) {
    if (session.size()!=36 || session[14]!='7') return {};
    for (size_t i=0;i<session.size();++i) {
        if (i==8 || i==13 || i==18 || i==23) { if (session[i]!='-') return {}; }
        else if (!std::isxdigit(static_cast<unsigned char>(session[i]))) return {};
    }
    const auto millis=std::stoull(session.substr(0,8)+session.substr(9,4),nullptr,16);
    const std::time_t created=static_cast<std::time_t>(millis/1000);
    std::tm date{};
    wchar_t day[32]{},home[2048]{};
    if (localtime_s(&date,&created) || !std::wcsftime(day,32,L"%Y\\%m\\%d",&date)) return {};
    auto size=GetEnvironmentVariableW(L"CODEX_HOME",home,2048);
    const bool custom=size!=0;
    if (!custom) size=GetEnvironmentVariableW(L"USERPROFILE",home,2048);
    if (!size || size>=2048) return {};
    namespace fs=std::filesystem;
    const auto dir=fs::path(home)/(custom?L"":L".codex")/L"sessions"/day;
    const auto pattern=dir/("rollout-*-"+session+".jsonl");
    WIN32_FIND_DATAW found{};
    const auto handle=FindFirstFileW(pattern.c_str(),&found);
    if (handle==INVALID_HANDLE_VALUE) return {};
    FindClose(handle);
    if (found.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) return {};
    std::ifstream stream(dir/found.cFileName,std::ios::binary|std::ios::ate);
    const std::streamoff length=stream.tellg();
    if (length<=0) return {};
    const auto bytes=std::min<std::streamoff>(length,1024*1024);
    std::string data(static_cast<size_t>(bytes),'\0');
    stream.seekg(length-bytes);
    if (!stream.read(data.data(),bytes)) return {};
    return ReadCounters(data,turn,bytes==length);
}
}
