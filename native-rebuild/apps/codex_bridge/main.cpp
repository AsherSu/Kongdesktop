#include "apps/codex_bridge/parse.h"
#include <cstdio>
#include <filesystem>

namespace {
using namespace kongdesktop;
using namespace kongdesktop::codex;

bool Forward() {
    std::string input;
    char buffer[8192];
    while (const auto n = std::fread(buffer, 1, sizeof(buffer), stdin)) {
        if (input.size() + n > 4 * 1024 * 1024) return false;
        input.append(buffer, n);
    }
    auto packet = ParseHook(input);
    if (!packet) return false;
    COPYDATASTRUCT data{MessageTag, sizeof(Packet), &*packet};
    const auto hwnd = FindWindowExW(HWND_MESSAGE, nullptr, DispatchClass, DispatchTitle);
    if (!hwnd) return false;
    wchar_t path[2048]{};
    if (!GetModuleFileNameW(nullptr, path, 2048)) return false;
    const auto expected = std::filesystem::path(path).parent_path() / L"KongdesktopShell.exe";
    if (_wcsicmp(WindowPath(hwnd).c_str(), expected.c_str())) return false;
    DWORD_PTR result = 0;
    return SendMessageTimeoutW(hwnd, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&data),
                               SMTO_ABORTIFHUNG | SMTO_BLOCK, 250, &result) && result;
}
}

int main(int argc, char** argv) {
    bool sent = false;
    try { sent = Forward(); } catch (...) {} // A notification failure must not affect the turn.
    if (argc == 2 && !std::strcmp(argv[1], "--check")) return sent ? 0 : 1;
    std::puts("{}");
    return 0;
}
