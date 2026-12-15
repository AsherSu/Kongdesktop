#pragma once
#include "core/music/music_provider_account.h"
#include <filesystem>

namespace kongdesktop::music::auth {
// Each provider uses a separate, path-bound current-user DPAPI file.
Json LoadCredentials(const std::filesystem::path& root, Provider);
void SaveCredentials(const std::filesystem::path& root, Provider, const Json&);
void ClearCredentials(const std::filesystem::path& root, Provider);
}  // namespace kongdesktop::music::auth
