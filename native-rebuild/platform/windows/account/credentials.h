#pragma once
#include "core/account/ports.h"
#include <filesystem>
#include <mutex>
namespace kongdesktop::platform::windows::account {
class DpapiCredentials final : public kongdesktop::account::ICredentials {
public:
    explicit DpapiCredentials(std::string directory);
    std::optional<kongdesktop::account::Credentials> Load() override;
    void Save(const kongdesktop::account::Credentials&) override;
    void Clear() override;
    std::string DeviceId() override;
    void ReserveWallpaperDownload(std::int64_t day, std::string_view subject, unsigned limit) override;
    void ReleaseWallpaperDownload(std::int64_t day, std::string_view subject) override;
private:
    void ChangeWallpaperQuota(std::int64_t day, std::string_view subject, unsigned limit, bool release);
    kongdesktop::account::Bytes Protect(std::string_view, bool decrypt);
    std::optional<std::string> Read(const std::filesystem::path&);
    void AtomicWrite(const std::filesystem::path&, std::string_view);
    std::filesystem::path root_;
    kongdesktop::account::Bytes entropy_;
    std::mutex mutex_;
};
}
