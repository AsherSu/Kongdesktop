#pragma once
#include <windows.h>
#include <optional>
#include <string>
#include <vector>

namespace kongdesktop::platform::windows::wallpaper {
// The Windows desktop wallpaper of one monitor, matched by its bounds. Kongdesktop
// sets it to a still of its own wallpaper, so the desktop shows the right
// picture from sign-in until the live wallpaper starts. Best effort.
std::optional<std::wstring> SystemWallpaper(const RECT& monitor);
// Current wallpaper image paths for all monitors known to Windows, including
// detached monitors with an assigned image. No value means that the paths
// could not be enumerated reliably, or a slideshow is configured.
std::optional<std::vector<std::wstring>> SystemWallpaperPaths();
// cover: fill (crop) like Kongdesktop's cover mode; otherwise fit with bars.
bool SetSystemWallpaper(const RECT& monitor, const std::wstring& image, bool cover);
}  // namespace kongdesktop::platform::windows::wallpaper
