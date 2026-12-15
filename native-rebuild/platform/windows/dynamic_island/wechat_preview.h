#pragma once
#include <windows.h>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace kongdesktop::platform::windows::wechat {
struct Preview {
    std::wstring title, body;
    int minute;
    std::size_t fingerprint;
};
std::optional<Preview> Parse(std::wstring_view automationId, std::wstring_view row);
// A failed read must not be mistaken for a list with zero unread messages.
std::optional<std::vector<Preview>> ReadSessions(HWND window);

// Only fingerprints survive the current read. The first snapshot is silent.
class Changes {
public:
    std::optional<Preview> Update(const std::vector<Preview>& rows, int minute);
private:
    bool initialized_ = false;
    std::unordered_set<std::size_t> previous_;
};
}
