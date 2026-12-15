#pragma once
#include "platform/windows/dynamic_island/codex_channel.h"
#include "apps/codex_bridge/usage.h"
#include "vendor/nlohmann/json.hpp"

namespace kongdesktop::codex {
inline std::optional<Packet> ParseHook(const std::string& input) {
    if (input.size() > 4 * 1024 * 1024) return {};
    const auto json = nlohmann::json::parse(input, nullptr, false);
    if (!json.is_object() || (json.contains("agent_id") && !json["agent_id"].is_null())) return {};
    for (const auto* key : {"session_id", "turn_id", "hook_event_name", "cwd"})
        if (json.contains(key) && !json[key].is_string()) return {};
    Packet p{};
    const auto event = json.value("hook_event_name", "");
    if (event == "UserPromptSubmit") p.event = Event::Submit;
    else if (event == "PermissionRequest") p.event = Event::Permission;
    else if (event == "PostToolUse") p.event = Event::Resume;
    else if (event == "Stop") p.event = Event::Stop;
    else if (event == "Interrupt") p.event = Event::Interrupt;
    else return {};
    auto session = json.value("session_id", ""), turn = json.value("turn_id", "");
    if (session.empty() || turn.empty() || session.size() > 256 || turn.size() > 256) return {};
    p.turn = std::hash<std::string>{}(session + '\0' + turn) & ~HistoryBit;
    auto cwd = text::Wide(json.value("cwd", ""));
    while (!cwd.empty() && (cwd.back() == L'/' || cwd.back() == L'\\')) cwd.pop_back();
    const auto project = cwd.substr(cwd.find_last_of(L"/\\") + 1);
    if (project.find(L':') == std::wstring::npos)
        wcsncpy_s(p.project, project.c_str(), _TRUNCATE);
    if (p.project[48] >= 0xd800 && p.project[48] <= 0xdbff) p.project[48] = 0;
    try { p.usage=LocalUsage(session,turn); } catch (...) { /* Metadata is optional. */ }
    if (!p.usage.Valid()) p.usage={};
    COPYDATASTRUCT data{MessageTag, sizeof(p), &p};
    if (!Decode(&data)) return {};
    return p;
}
}
