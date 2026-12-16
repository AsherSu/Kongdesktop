#pragma once
#include "core/settings/file_store.h"
#include <string>

namespace kongdesktop::shell {
struct IslandToolsSettings {
    bool clipboardEnabled = true;
    bool stashEnabled = true;
    int clipboardLimit = 20;
};

class IslandToolsPreferences final {
public:
    static bool ValidFile(const std::string& data);
    IslandToolsPreferences(settings::IFileStore&, const std::string& islandPreferencesPath);
    const IslandToolsSettings& Snapshot() const { return preferences_; }
    const std::string& Error() const { return error_; }
    // Failed writes preserve both the confirmed preferences and source file.
    bool Commit(const IslandToolsSettings&);
private:
    void Load();
    settings::IFileStore& files_;
    std::string path_;
    IslandToolsSettings preferences_;
    std::string error_;
};
}
