#pragma once
#include "core/account/ports.h"
#include <windows.h>
namespace kongdesktop::platform::windows::account {
std::optional<std::wstring> ChooseAvatarFile(HWND);
kongdesktop::account::Avatar ReadAvatarFile(std::wstring_view, const kongdesktop::account::Cancellation&);
}
