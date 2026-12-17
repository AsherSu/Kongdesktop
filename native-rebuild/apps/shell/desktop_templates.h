#pragma once
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <windows.h>

namespace kongdesktop::shell {
struct DesktopApplicationOptions;

class DesktopTemplates {
  public:
    explicit DesktopTemplates(const DesktopApplicationOptions &);
    // A selected package is applied after all session writers have stopped.
    std::optional<std::wstring> Handle(std::wstring_view, HWND owner);
    std::string pending;
    std::string Apply(const std::string &id);
    std::wstring State(std::string notice = {}, bool reopen = false, std::string createdId = {}) const;
    // Used by the native command handler and by isolated round-trip tests.
    std::string Save(std::string name, bool todos);
    std::string Import(const std::filesystem::path &source);
    void Export(const std::string &id, const std::filesystem::path &target) const;

  private:
    std::filesystem::path Package(const std::string &id) const;
    std::filesystem::path root_, wallpaper_;
    std::map<std::string, std::filesystem::path> slots_;
    mutable std::map<std::string, std::string> thumbnails_;
};
} // namespace kongdesktop::shell
