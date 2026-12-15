#include "platform/windows/dynamic_island/wechat_preview.h"
#include <ole2.h>
#include <uiautomation.h>
#include <wrl/client.h>
#include <algorithm>
#include <functional>

namespace kongdesktop::platform::windows::wechat {
namespace {
using Microsoft::WRL::ComPtr;
using Element = IUIAutomationElement;
std::wstring Property(Element* element, PROPERTYID property) {
    VARIANT value{};
    element->GetCurrentPropertyValue(property, &value);
    std::wstring result;
    if (value.vt == VT_BSTR && value.bstrVal) result.assign(value.bstrVal, SysStringLen(value.bstrVal));
    VariantClear(&value);
    return result;
}
ComPtr<IUIAutomationElementArray> Children(IUIAutomation* automation, Element* root,
                                          TreeScope scope, CONTROLTYPEID type) {
    VARIANT id{};
    id.vt = VT_I4;
    id.lVal = type;
    ComPtr<IUIAutomationCondition> condition;
    ComPtr<IUIAutomationElementArray> items;
    if (SUCCEEDED(automation->CreatePropertyCondition(UIA_ControlTypePropertyId, id, &condition)))
        root->FindAll(scope, condition.Get(), &items);
    return items;
}
std::wstring SingleLine(std::wstring_view text, std::size_t limit) {
    std::wstring result;
    for (auto c : text) {
        if (result.size() == limit) break;
        if (c <= L' ' || c == 127 || c == 0x2028 || c == 0x2029) {
            if (result.empty() || result.back() == L' ') continue;
            c = L' ';
        }
        result.push_back(c);
    }
    if (!result.empty() && (result.back() == L' ' || IS_HIGH_SURROGATE(result.back()))) result.pop_back();
    return result;
}
}

std::optional<Preview> Parse(std::wstring_view id, std::wstring_view row) {
    constexpr std::wstring_view prefix = L"session_item_";
    if (id.substr(0, prefix.size()) != prefix || row.size() > 8192) return {};
    const auto title = id.substr(prefix.size());
    if (title.empty() || title.find_first_of(L"\r\n") != title.npos ||
        row.substr(0, row.find(L'\n')) != title || row.size() <= title.size()) return {};
    row.remove_prefix(title.size() + 1);
    while (!row.empty() && row.back() == L'\n') row.remove_suffix(1);
    const auto split = row.rfind(L'\n');
    if (split == row.npos) return {};
    // Require a same-day clock as the final line. Muted rows have a trailing
    // label, older rows use dates, and neither is a safe preview candidate.
    const auto time = row.substr(split + 1);
    if (time.size() != 5 || time[2] != L':') return {};
    for (auto i : {0, 1, 3, 4}) if (time[i] < L'0' || time[i] > L'9') return {};
    const int hour = 10 * (time[0] - L'0') + time[1] - L'0';
    const int minute = 10 * (time[3] - L'0') + time[4] - L'0';
    if (hour >= 24 || minute >= 60) return {};
    auto message = row.substr(0, split);
    const auto first = message.substr(0, message.find(L'\n'));
    if (first == L"置顶" || first == L"置顶聊天" || first == L"置顶会话" || first == L"Sticky on Top")
        message.remove_prefix(std::min(first.size() + 1, message.size()));
    if (message.empty() || message.front() != L'[') return {};
    const auto end = message.find_first_not_of(L"0123456789", 1);
    if (end == message.npos || end < 2 || end > 7 || message[1] == L'0') return {};
    const auto suffix = message.substr(end, 2);
    if (suffix == L"条]" || suffix == L"條]") message.remove_prefix(end + 2);
    else if (message[end] == L']') message.remove_prefix(end + 1);
    else return {};
    Preview result{SingleLine(title, 100), SingleLine(message, 256), hour * 60 + minute,
                   std::hash<std::wstring>{}(std::wstring(id) + L"\n" + std::wstring(row))};
    if (result.title.empty() || result.body.empty()) return {};
    return result;
}

std::optional<Preview> Changes::Update(const std::vector<Preview>& rows, int minute) {
    std::unordered_set<std::size_t> next;
    const Preview* match = nullptr;
    bool ambiguous = false;
    for (const auto& row : rows) {
        next.insert(row.fingerprint);
        if (!initialized_ || previous_.count(row.fingerprint) ||
            (row.minute != minute && row.minute != minute - 1)) continue;
        if (match) ambiguous = true;
        match = &row;
    }
    previous_ = std::move(next);
    initialized_ = true;
    if (!match || ambiguous) return {};
    return *match;
}

std::optional<std::vector<Preview>> ReadSessions(HWND window) {
    std::vector<Preview> result;
    ComPtr<IUIAutomation> automation;
    if (FAILED(CoCreateInstance(CLSID_CUIAutomation8, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&automation)))) return {};
    ComPtr<IUIAutomation2> settings;
    if (SUCCEEDED(automation.As(&settings))) {
        settings->put_ConnectionTimeout(500);
        settings->put_TransactionTimeout(500);
    }
    ComPtr<Element> root;
    if (FAILED(automation->ElementFromHandle(window, &root)) || !root ||
        Property(root.Get(), UIA_ClassNamePropertyId) != L"mmui::MainWindow") return {};
    auto lists = Children(automation.Get(), root.Get(), TreeScope_Descendants, UIA_ListControlTypeId);
    int count = 0;
    if (!lists || FAILED(lists->get_Length(&count))) return {};
    for (int i = 0; i < count; ++i) {
        ComPtr<Element> list;
        if (FAILED(lists->GetElement(i, &list)) || !list) continue;
        const auto name = Property(list.Get(), UIA_NamePropertyId);
        if (name != L"会话" && name != L"對話" && name != L"Chats") continue;
        auto cells = Children(automation.Get(), list.Get(), TreeScope_Children, UIA_ListItemControlTypeId);
        int length = 0;
        if (!cells || FAILED(cells->get_Length(&length)) || length == 0) return {};
        for (int j = 0; j < std::min(length, 32); ++j) {
            ComPtr<Element> cell;
            if (FAILED(cells->GetElement(j, &cell)) || !cell) return {};
            if (Property(cell.Get(), UIA_ClassNamePropertyId) != L"mmui::ChatSessionCell") continue;
            const auto id = Property(cell.Get(), UIA_AutomationIdPropertyId);
            const auto text = Property(cell.Get(), UIA_NamePropertyId);
            if (id.empty() || text.empty()) return {};
            auto preview = Parse(id, text);
            if (preview) result.push_back(std::move(*preview));
        }
        return result;
    }
    return {};
}
}
