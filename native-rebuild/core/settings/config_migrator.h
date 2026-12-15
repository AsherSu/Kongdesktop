#pragma once

#include "core/settings/settings_types.h"

namespace kongdesktop::settings {

class ConfigMigrator final {
public:
    static SettingsSnapshot Migrate(SettingsSnapshot value);
};

}  // namespace kongdesktop::settings
