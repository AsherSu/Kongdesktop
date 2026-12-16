#pragma once
#include "core/dynamic_island/codex_activity.h"
#include "platform/windows/text_util.h"
#include <optional>
#include <cstring>
#include <cwctype>

namespace kongdesktop::codex {
// A one-way, bounded message. Never accept executable names, URLs or actions.
constexpr ULONG_PTR MessageTag = 0x4b434431;
constexpr wchar_t DispatchClass[] = L"KongdesktopIslandNotificationDispatch";
constexpr wchar_t DispatchTitle[] = L"Kongdesktop.Codex.v1";
struct Packet {
    std::uint64_t turn;
    Event event;
    wchar_t project[50];
    TokenUsage usage{};
    char session[37]{};
    char turnId[257]{};
};
inline std::optional<Signal> Decode(const COPYDATASTRUCT* data) {
    // Older bridges can still send live notifications without lookup ids.
    if (!data || data->dwData != MessageTag || !data->lpData ||
        (data->cbData!=sizeof(Packet) && data->cbData!=offsetof(Packet,session))) return {};
    Packet p{};
    std::memcpy(&p, data->lpData, data->cbData);
    if (!p.usage.Valid() || !p.turn || p.turn & HistoryBit || p.event > Event::ModelCompleted ||
        p.project[49] || !std::memchr(p.session,0,sizeof(p.session)) ||
        !std::memchr(p.turnId,0,sizeof(p.turnId))) return {};
    const std::string session(p.session), turnId(p.turnId);
    if ((!session.empty() || !turnId.empty()) &&
        (!SessionIdValid(session) || !TurnIdValid(turnId) || TurnKey(session,turnId)!=p.turn)) return {};
    std::wstring project(p.project);
    for (wchar_t c : project)
        if (c < 32 || c == 127 || c == L'/' || c == L'\\' || c == L':' ||
            (c >= 0x2028 && c <= 0x202e) || (c >= 0x2066 && c <= 0x2069)) return {};
    if (!project.empty() && text::Utf8(project).empty()) return {};
    return Signal{p.event, p.turn, std::move(project),p.usage,session,turnId};
}

inline bool AppPath(std::wstring path) {
    for (auto& c : path) c = c == L'/' ? L'\\' : static_cast<wchar_t>(std::towlower(c));
    const auto sep = path.find_last_of(L'\\');
    const auto name = path.substr(sep + 1);
    if (name == L"codex.exe") return path.find(L"\\resources\\") == std::wstring::npos;
    return name == L"chatgpt.exe" && path.find(L"\\openai.codex_") != std::wstring::npos;
}
inline std::wstring WindowPath(HWND window) {
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return {};
    wchar_t path[2048];
    DWORD len = 2048;
    const bool ok = QueryFullProcessImageNameW(process, 0, path, &len) != 0;
    CloseHandle(process);
    return ok ? std::wstring(path, len) : std::wstring{};
}
inline bool IsApp(HWND window) {
    if (!window || !IsWindowVisible(window) || GetWindow(window, GW_OWNER) ||
        (GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TOOLWINDOW)) return false;
    wchar_t type[64]{};
    GetClassNameW(window, type, 64);
    return !wcscmp(type, L"Chrome_WidgetWin_1") && AppPath(WindowPath(window));
}
inline bool Activate() {
    HWND app = nullptr;
    EnumWindows([](HWND w, LPARAM value) -> BOOL {
        if (!IsApp(w)) return TRUE;
        *reinterpret_cast<HWND*>(value) = w;
        return FALSE;
    }, reinterpret_cast<LPARAM>(&app));
    if (!app) return false;
    if (IsIconic(app)) ShowWindowAsync(app, SW_RESTORE);
    return SetForegroundWindow(app) || app == GetForegroundWindow();
}
}
