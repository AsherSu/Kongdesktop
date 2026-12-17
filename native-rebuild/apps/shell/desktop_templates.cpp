#include "apps/shell/desktop_templates.h"
#include "apps/shell/template_zip.h"
#include "apps/shell/desktop_application.h"
#include "apps/shell/island_notification_preferences.h"
#include "apps/shell/island_tools_preferences.h"
#include "core/calendar/calendar_preferences_codec.h"
#include "core/desktop_icons/desktop_icons_store.h"
#include "core/dock/dock_model.h"
#include "core/dynamic_island/expanded_widgets.h"
#include "core/organizer/organizer_store.h"
#include "core/settings/json_settings_codec.h"
#include "core/spectrum/spectrum.h"
#include "core/taskbar/taskbar_store.h"
#include "core/todo/todo_json_codec.h"
#include "core/wallpaper/library.h"
#include "core/wallpaper/playback_preferences.h"
#include "core/weather/weather_preferences.h"
#include "platform/windows/mpv_process_controller.h"
#include "platform/windows/music_provider_http.h"
#include "platform/windows/wallpaper/static_image.h"
#include "platform/windows/music_desktop_controls.h"
#include "platform/windows/text_util.h"
#include "platform/windows/todo/windows_local_time.h"
#include "vendor/nlohmann/json.hpp"
#include <bcrypt.h>
#include <commdlg.h>
#include <objbase.h>
#include <shellscalingapi.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <set>
#include <sstream>

namespace kongdesktop::shell {
namespace fs = std::filesystem;
namespace {
using Json = nlohmann::json;
using Slots = std::map<std::string, fs::path>;
using platform::windows::EnumerateMpvDisplays;
using platform::windows::MusicDesktopControls;
using platform::windows::WindowsLocalTime;
constexpr size_t MaxManifest = 24 * 1024 * 1024;
void Check(bool ok, const char *message = "模板格式无效或内容已损坏") {
    if (!ok)
        throw std::runtime_error(message);
}
std::string Unique() {
    GUID guid{};
    Check(SUCCEEDED(CoCreateGuid(&guid)));
    wchar_t buffer[40]{};
    StringFromGUID2(guid, buffer, 40);
    return text::Utf8(std::wstring(buffer + 1, 36));
}
bool ValidId(const std::string &id) {
    return id.size() == 36 && id.find_first_not_of("0123456789ABCDEFabcdef-") == std::string::npos;
}
bool ValidName(const std::string &s) {
    return !s.empty() && s.size() <= 240 && s.find_first_not_of(" \t") != std::string::npos &&
           std::none_of(s.begin(), s.end(), [](unsigned char c) { return c < 32; });
}
Json Parse(const std::string &s) {
    return Json::parse(s, [](int depth, Json::parse_event_t, Json &) {
        Check(depth < 64);
        return true;
    });
}
std::string Read(const fs::path &p, size_t max = MaxManifest) {
    auto size = fs::file_size(p);
    Check(size <= max, "配置文件过大");
    std::string s(static_cast<size_t>(size), '\0');
    std::ifstream f(p, std::ios::binary);
    Check(bool(f.read(s.data(), static_cast<std::streamsize>(s.size()))), "读取配置失败");
    return s;
}
struct TempFile {
    fs::path path;
    ~TempFile() {
        std::error_code ec;
        fs::remove(path, ec);
    }
};
void Publish(const fs::path &from, const fs::path &to) {
    Check(MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0,
          "写入文件失败");
}
void Write(const fs::path &p, const std::string &value) {
    fs::create_directories(p.parent_path());
    TempFile temp{p.parent_path() / Unique()};
    std::ofstream out(temp.path, std::ios::binary);
    out.write(value.data(), value.size());
    out.close();
    Check(bool(out), "写入配置失败");
    Publish(temp.path, p);
}
void Copy(const fs::path &src, const fs::path &dst) {
    TempFile temp{dst.parent_path() / Unique()};
    fs::copy_file(src, temp.path);
    Publish(temp.path, dst);
}
std::string Digest(const template_zip::Source &source) {
    struct Hash {
        BCRYPT_HASH_HANDLE value{};
        ~Hash() {
            if (value)
                BCryptDestroyHash(value);
        }
    } hash;
    Check(BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE, &hash.value, nullptr, 0, nullptr, 0, 0) >= 0);
    source([&](const char *data, size_t n) {
        Check(n <= MAXDWORD && BCryptHashData(hash.value, reinterpret_cast<PUCHAR>(const_cast<char *>(data)),
                                              static_cast<ULONG>(n), 0) >= 0);
    });
    unsigned char digest[32];
    Check(BCryptFinishHash(hash.value, digest, sizeof(digest), 0) >= 0);
    std::string hex;
    for (auto b : digest) {
        hex += "0123456789abcdef"[b >> 4];
        hex += "0123456789abcdef"[b & 15];
    }
    return hex;
}
std::string StreamFile(const fs::path &path, uint64_t size, const template_zip::Sink &sink = {}) {
    std::ifstream input(path, std::ios::binary);
    return Digest([&](const template_zip::Sink &hash) {
        std::array<char, 65536> buffer;
        while (size) {
            auto n = static_cast<size_t>(std::min<uint64_t>(size, buffer.size()));
            Check(bool(input.read(buffer.data(), n)), "模板资源读取失败");
            hash(buffer.data(), n);
            if (sink)
                sink(buffer.data(), n);
            size -= n;
        }
        Check(input.peek() == std::char_traits<char>::eof());
    });
}
std::string FileHash(const fs::path &path) { return StreamFile(path, fs::file_size(path)); }
bool MediaExtension(const std::string &ext) {
    static const std::set<std::string> types{".jpg", ".jpeg", ".png", ".bmp",  ".gif", ".webp",
                                             ".mp4", ".webm", ".avi", ".mov",  ".mkv", ".m4v",
                                             ".wmv", ".tiff", ".tif", ".heic", ".avif"};
    return types.count(ext) != 0;
}
bool Ends(const std::string &s, const std::string &suffix) {
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}
// Asset keys are package-relative paths. Extraction uses only the independently
// checked SHA-256 and extension, never a path supplied by a ZIP entry.
std::string AssetName(const Json &asset) {
    auto hash = asset.at("sha256").get<std::string>();
    auto ext = asset.at("extension").get<std::string>();
    Check(hash.size() == 64 && hash.find_first_not_of("0123456789abcdef") == std::string::npos && MediaExtension(ext));
    return hash + ext;
}
struct PackageReader {
    template_zip::Reader zip;
    Json doc;
    explicit PackageReader(const fs::path &path) : zip(path) {
        std::string bytes;
        zip.Extract("template.json", MaxManifest, [&](const char *data, size_t size) { bytes.append(data, size); });
        doc = Parse(bytes);
        Check(doc.at("format") == "Kongdesktop" && doc.at("version") == 1 &&
              ValidName(doc.at("name").get<std::string>()) && doc.at("todos").is_boolean() &&
              doc.at("components").is_object() && doc.at("assets").is_object() && doc.at("assets").size() <= 2048 &&
              zip.Count() == doc.at("assets").size() + 1 && doc.at("wallpapers").is_object() &&
              doc.at("screens").is_array() && doc.at("screens").size() <= 64);
    }
    void Assets(const fs::path &directory = {}) {
        for (const auto &[name, asset] : doc.at("assets").items()) {
            auto file = AssetName(asset);
            Check(name == "assets/" + file && asset.at("size").is_number_unsigned());
            const auto size = asset.at("size").get<uint64_t>();
            Check(size && size <= wallpaper::kMaxWallpaperBytes);
            const auto target = directory / file;
            TempFile temp{};
            std::ofstream output;
            if (!directory.empty() && (!fs::exists(target) || FileHash(target) != asset.at("sha256"))) {
                fs::create_directories(directory);
                temp.path = directory / Unique();
                output.open(temp.path, std::ios::binary);
                Check(bool(output), "无法写入模板资源");
            }
            uint64_t received = 0;
            auto digest = Digest([&](const template_zip::Sink &hash) {
                zip.Extract(name, size, [&](const char *bytes, size_t count) {
                    hash(bytes, count);
                    received += count;
                    if (output.is_open())
                        Check(bool(output.write(bytes, count)), "资源写入失败");
                });
            });
            Check(received == size && digest == asset.at("sha256"), "模板资源校验失败");
            if (output.is_open()) {
                output.close();
                Check(bool(output));
                Publish(temp.path, target);
            }
        }
    }
};
struct Sources {
    std::map<std::string, fs::path> paths;
    Json assets = Json::object();
    std::string Add(const fs::path &path) {
        auto ext = path.extension().u8string();
        std::transform(ext.begin(), ext.end(), ext.begin(),
                       [](unsigned char c) { return static_cast<char>(tolower(c)); });
        Check(MediaExtension(ext) && fs::is_regular_file(path), "找不到模板引用的图片或视频");
        auto size = fs::file_size(path);
        Check(size && size <= wallpaper::kMaxWallpaperBytes, "模板资源过大");
        auto hash = FileHash(path);
        auto name = "assets/" + hash + ext;
        paths.emplace(name, path);
        Check(paths.size() <= 2048, "模板资源过多");
        assets[name] = {{"sha256", hash}, {"size", size}, {"extension", ext}};
        return name;
    }
};
Json Screens() {
    Json result = Json::array();
    for (const auto &d : EnumerateMpvDisplays()) {
        MONITORINFO info{sizeof(info)};
        auto monitor = MonitorFromRect(&d.bounds, MONITOR_DEFAULTTONEAREST);
        if (!GetMonitorInfoW(monitor, &info))
            continue;
        auto r = info.rcWork;
        UINT x = 96, y = 96;
        GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &x, &y);
        result.push_back({{"id", std::to_string(d.id)},
                          {"x", r.left},
                          {"y", r.top},
                          {"w", r.right - r.left},
                          {"h", r.bottom - r.top},
                          {"dpi", x},
                          {"primary", d.primary}});
    }
    return result;
}
const Json &TargetScreen(const Json &source, const Json &screens) {
    for (const auto &s : screens)
        if (s.at("id") == source.at("id"))
            return s;
    for (const auto &s : screens)
        if (s.at("x") == source.at("x") && s.at("y") == source.at("y"))
            return s;
    for (const auto &s : screens)
        if (s.at("primary") == true)
            return s;
    return screens.front();
}
void MapGeometry(Json &value, const Json &before, const Json &after) {
    if (!value.is_structured() || after.empty() || before.empty())
        return;
    if (value.is_object() && value.contains("x") && value.contains("y") && value.at("x").is_number_integer() &&
        value.at("y").is_number_integer()) {
        auto x = value.at("x").get<int>(), y = value.at("y").get<int>();
        const Json *source = nullptr;
        double closest = 1e30;
        for (const auto &s : before) {
            int left = s.at("x"), top = s.at("y"), width = s.at("w"), height = s.at("h");
            Check(width > 0 && height > 0 && width <= 100000 && height <= 100000 && std::abs(double(left)) <= 100000 &&
                  std::abs(double(top)) <= 100000);
            double distance = std::hypot(x - std::clamp<double>(x, left, left + width - 1),
                                         y - std::clamp<double>(y, top, top + height - 1));
            if (distance < closest) {
                closest = distance;
                source = &s;
            }
        }
        const auto &target = TargetScreen(*source, after);
        if (target != *source) {
            auto map = [&](const char *axis, const char *span, const char *size) {
                double relative =
                    (value.at(axis).get<double>() - source->at(axis).get<double>()) / source->at(span).get<double>();
                int extent = std::clamp(value.value(size, 1), 1, 100000) * target.at("dpi").get<int>() / 96;
                int room = std::max(0, target.at(span).get<int>() - std::max(1, extent));
                value[axis] = target.at(axis).get<int>() +
                              std::clamp<int>(static_cast<int>(std::round(std::clamp(relative, 0., 1.) *
                                                                          target.at(span).get<int>())),
                                              0, room);
            };
            map("x", "w", "width");
            map("y", "h", "height");
        }
    }
    for (auto &child : value)
        MapGeometry(child, before, after);
}
// Store cards use fixed DIP dimensions. Map a whole group into the available
// work area so a smaller screen cannot squeeze the gap between its members.
void MapStoreLayout(Json &doc, const Json &target) {
    auto &components = doc.at("components");
    auto &clock = components.at("clock").at("clock");
    auto &calendar = components.at("calendar");
    auto &face = clock.at("profiles").at(clock.at("style").get<std::string>());
    auto &date = calendar.at("profiles").at(calendar.at("theme").get<std::string>());
    auto &tasks = components.at("today");
    const auto &source = doc.at("screens").at(0);
    const double dpi = target.at("dpi").get<double>() / 96.;
    const bool stacked =
        tasks.at("x") == face.at("x") && tasks.at("y").get<double>() == face.at("y").get<double>() + 210;
    auto place = [&](Json &widget, int height) {
        auto position = [&](const char *axis, const char *span, int extent) {
            const double room = std::max(0., target.at(span).get<double>() - extent * dpi);
            const double proportion =
                widget.at(axis).get<double>() / std::max(1., source.at(span).get<double>() - extent);
            widget[axis] =
                target.at(axis).get<int>() + static_cast<int>(std::round(room * std::clamp(proportion, 0., 1.)));
        };
        position("x", "w", 400);
        position("y", "h", height);
    };
    place(face, stacked ? 400 : 190);
    const int offset = static_cast<int>(std::round(210 * dpi));
    date["x"] = face.at("x").get<int>() + offset;
    date["y"] = face.at("y");
    if (stacked) {
        tasks["x"] = face.at("x");
        tasks["y"] = face.at("y").get<int>() + offset;
    } else
        place(tasks, 190);
}
std::string Clean(const std::string &key, std::string data) {
    if (Ends(key, ".paused")) {
        Check(data.size() <= 128 && data.find_first_not_of("0123456789 \n\r\t") == std::string::npos);
        return data;
    }
    const auto value = Parse(data);
    Check(value.is_object());
    const auto kind = key.substr(0, key.find('.'));
    if (key == "island.display") {
        Check(data.size() <= 8192 && value.at("version") == 1);
        for (auto field : {"size", "material", "shape", "screenIdentity", "animationSpeed", "bounce"})
            Check(!value.contains(field) || value.at(field).is_string(), "灵动岛显示配置无效");
    }
    if (key == "island.notifications")
        Check(IslandNotificationPreferences::ValidFile(data));
    if (key == "island.tools")
        Check(IslandToolsPreferences::ValidFile(data));
    if (Ends(key, ".look"))
        Check(data.size() <= 4096 && value.at("version") == 1);
    if (Ends(key, ".event"))
        Check(data.size() <= 8192 && value.at("version") == 1);
    if (Ends(key, ".timer"))
        Check(data.size() <= 4096 && (value.at("version") == 1 || value.at("version") == 2));
    if (key == "glass")
        Check(data.size() <= 512 * 1024 && value.at("components").is_object());
    if (Ends(key, ".media"))
        Check(data.size() <= 256 * 1024 && value.at("items").is_array());
    if (key == "todo") {
        todo::TodoState state;
        WindowsLocalTime time;
        Check(todo::TodoJsonCodec{}.Decode(data, state, time) == todo::Error::None, "待办数据无效");
        Json copy = value;
        copy["outbox"] = Json::array();
        return copy.dump();
    }
    if (key == "taskbar") {
        taskbar::Record record;
        Check(taskbar::Decode(data, record));
        taskbar::Record clean;
        clean.preferences = record.preferences;
        Check(taskbar::Encode(clean, data));
        return data;
    }
    if (key == "wallpaper") {
        wallpaper::PlaybackPreferences p;
        Check(wallpaper::DecodePlaybackPreferences(data, p));
    } else if (key == "icons") {
        desktop_icons::Preferences p;
        Check(desktop_icons::Decode(data, p));
    } else if (key == "dock") {
        dock::Preferences p;
        Check(dock::Decode(data, p, [](std::string_view s) { return std::string(s); }));
    } else if (key == "organizer") {
        organizer::State p;
        Check(organizer::Decode(data, p, [](std::string_view s) { return std::string(s); }));
    } else if (kind == "clock") {
        settings::SettingsSnapshot p;
        Check(settings::JsonSettingsCodec{}.Decode(data, p));
    } else if (kind == "calendar") {
        calendar::Preferences p;
        Check(calendar::CalendarPreferencesCodec{}.Decode(data, p));
    } else if (kind == "weather") {
        weather::Preferences p;
        Check(weather::DecodePreferences(data, p));
    } else if (kind == "spectrum") {
        spectrum::Preferences p;
        Check(spectrum::DecodePreferences(data, p));
    } else if (key == "island" || kind == "today" || kind == "almanac" || kind == "music" || kind == "performance" ||
               kind == "moments" || kind == "countdown" || kind == "pomodoro") {
        if (!Ends(key, ".look") && !Ends(key, ".event") && !Ends(key, ".timer") && !Ends(key, ".media")) {
            widget::Limits limits{400, 190, 152, 152, 720, 720};
            if (kind == "today")
                limits.minWidth = 220;
            if (kind == "almanac")
                limits.minWidth = 320;
            if (kind == "music")
                limits = MusicDesktopControls::Limits;
            if (key == "island")
                limits = {260, 48, 220, 44, 560, 220};
            widget::Preferences p;
            Check(widget::Decode(data, p, limits));
        }
    }
    return data;
}
size_t TaskCount(const Json &tasks) {
    return std::count_if(tasks.begin(), tasks.end(),
                         [](const Json &t) { return !t.contains("deletedAt") || t.at("deletedAt").is_null(); });
}
std::string ConfigText(const std::string &key, const Json &value) {
    if (!Ends(key, ".paused")) {
        Check(value.is_object());
        return value.dump();
    }
    Check(value.is_array() && value.size() <= 15);
    std::string text;
    for (const auto &index : value) {
        Check(index.is_number_integer() && index >= 1 && index <= 15);
        text += std::to_string(index.get<int>()) + "\n";
    }
    return text;
}
void Validate(const Json &doc, const Slots &slots) {
    for (const auto &screen : doc.at("screens")) {
        Check(screen.at("id").is_string() && screen.at("primary").is_boolean());
        for (auto key : {"x", "y", "w", "h", "dpi"}) {
            const auto &value = screen.at(key);
            Check(value.is_number_integer() && value >= -100000 && value <= 100000);
        }
        Check(screen.at("w") > 0 && screen.at("h") > 0 && screen.at("dpi") > 0);
    }
    std::set<std::string> referencedAssets, referencedWallpapers;
    const auto checkRef = [&](const Json &ref) {
        Check(ref.is_string() && doc.at("assets").contains(ref.get<std::string>()));
        referencedAssets.insert(ref.get<std::string>());
    };
    size_t count = 0;
    for (const auto &[key, value] : doc.at("components").items()) {
        Check(slots.count(key) != 0);
        const auto cleaned = Clean(key, ConfigText(key, value));
        if (key == "todo")
            count = TaskCount(Parse(cleaned).at("tasks"));
        if (Ends(key, ".media") || key == "wallpaper") {
            const auto config = Parse(cleaned);
            if (key == "wallpaper")
                for (const auto &display : config.at("displays")) {
                    const auto id = display.at("wallpaperId").get<std::string>();
                    referencedWallpapers.insert(id);
                    const auto &ref = doc.at("wallpapers").at(id);
                    Check(ref.at("title").is_string() && (ref.at("kind") == "image" || ref.at("kind") == "video"));
                    if (ref.at("source") == "local")
                        checkRef(ref.at("path"));
                    else
                        Check(ref.at("source") == "official" && ref.at("path").is_null());
                }
            else
                for (const auto &ref : config.at("items"))
                    checkRef(ref);
        }
    }
    Check(referencedAssets.size() == doc.at("assets").size() &&
              referencedWallpapers.size() == doc.at("wallpapers").size(),
          "模板中存在没有引用的资源");
    Check(doc.at("taskCount").is_number_integer() && doc.at("taskCount") == count);
    Check(doc.at("todos") == doc.at("components").contains("todo"));
}
void WritePackage(const fs::path &target, Json &doc, const Sources &sources, const Slots &slots,
                  PackageReader *original = nullptr) {
    fs::create_directories(target.parent_path());
    doc["assets"] = sources.assets;
    Validate(doc, slots);
    auto manifest = doc.dump(2) + "\n";
    Check(manifest.size() <= MaxManifest, "模板配置过大");
    TempFile temp{target.parent_path() / Unique()};
    template_zip::Writer zip(temp.path);
    zip.Add("template.json", [&](const template_zip::Sink &sink) { sink(manifest.data(), manifest.size()); });
    for (const auto &[entry, asset] : sources.assets.items()) {
        const auto size = asset.at("size").get<uint64_t>();
        Check(entry == "assets/" + AssetName(asset) && size && size <= wallpaper::kMaxWallpaperBytes);
        zip.Add(entry, [&](const template_zip::Sink &sink) {
            const auto file = sources.paths.find(entry);
            if (file != sources.paths.end()) {
                Check(StreamFile(file->second, size, sink) == asset.at("sha256"), "资源在保存时发生了变化");
            } else {
                Check(original != nullptr);
                uint64_t received = 0;
                const auto hash = Digest([&](const template_zip::Sink &update) {
                    original->zip.Extract(entry, size, [&](const char *data, size_t n) {
                        received += n;
                        update(data, n);
                        sink(data, n);
                    });
                });
                Check(received == size && hash == asset.at("sha256"), "模板资源校验失败");
            }
        });
    }
    zip.Finish();
    Publish(temp.path, target);
}

// Edits address an existing instance and a small set of appearance fields.
// Never accept filenames, native configuration documents or task data from the page.
int EditNumber(const Json &value, int lo, int hi) {
    Check(value.is_number_integer() && value >= lo && value <= hi, "组件参数超出范围");
    return value.get<int>();
}
void EditComponent(Json &all, const Json &change) {
    Check(change.size() == 3 && change.at("kind").is_string());
    const auto kind = change.at("kind").get<std::string>();
    const int index = EditNumber(change.at("index"), 0, 255);
    static const std::set<std::string> kinds{"clock", "calendar", "today", "weather", "island", "dock", "taskbar",
        "icons", "organizer", "spectrum", "music", "performance", "almanac", "pomodoro", "countdown", "moments"};
    Check(kinds.count(kind) != 0);
    const auto key = !index || kind == "organizer" ? kind : kind + "." + std::to_string(index);
    auto &raw = all.at(key);
    auto &base = kind == "clock" ? raw.at("clock") :
                 kind == "organizer" ? raw.at("collections").at(static_cast<size_t>(index)) : raw;
    const auto &values = change.at("values");
    Check(values.is_object() && !values.empty() && values.size() <= 24);
    const bool profiled = kind == "clock" || kind == "calendar" || kind == "spectrum";
    const std::string styleKey = kind == "calendar" ? "theme" : "style";
    auto &profiles = base.contains("profiles") ? base.at("profiles") : base;
    if (profiled && values.contains(styleKey)) {
        const auto &style = values.at(styleKey);
        Check(style.is_string());
        const auto selected = style.get<std::string>();
        static const std::set<std::string> themes{"spacious", "split", "todo", "island", "tile", "grid", "countdown", "remaining"};
        Check((kind == "clock" && clock::ValidStyle(selected) && selected != "sevenSegment" && selected != "pixel") ||
              (kind == "calendar" && themes.count(selected)));
        const auto old = base.at(styleKey).get<std::string>();
        auto &target = profiles.at(selected);
        // Carry the visible appearance and geometry over, keeping all other profiles intact.
        target = profiles.at(old);
        if (kind == "clock" && !clock::IsCard(clock::ParseStyle(selected))) {
            target.erase("width");
            target.erase("height");
        }
        base[styleKey] = style;
    }
    auto &profile = profiled ? profiles.at(base.at(styleKey).get<std::string>()) : base;
    auto &window = base.contains("window") ? base.at("window") :
                   kind == "organizer" ? base.at("bounds") : profile;
    for (const auto &[name, value] : values.items()) {
        if (profiled && name == styleKey)continue;
        Json *object = &window;
        if (name == "enabled" || name == "locked") {
            Check(value.is_boolean());
            if (base.contains(name))object = &base;
        } else if (name == "x" || name == "y") {
            EditNumber(value, -32768, 32767);
            if (window.contains("placed"))window["placed"] = true;
            if (window.contains("hasPosition"))window["hasPosition"] = true;
        } else if (name == "width" || name == "height") {
            EditNumber(value, 1, 4096);
            if (kind == "clock") {
                Check(clock::IsCard(clock::ParseStyle(base.at("style").get<std::string>())));
                window[name] = value;
                continue;
            }
        } else if (name == "material") {
            if (kind == "island")object = &all.at("island.display");
            if (kind == "clock")EditNumber(value, 0, 3);
            else Check((value == "none" && kind != "music") || value == "liquid-glass" || value == "frosted-glass" ||
                       value == "acrylic" || (value == "solid" && (kind == "calendar" || kind == "today")));
        } else if (kind == "clock" && name == "scale") {
            Check(EditNumber(value, 40, 300) % 10 == 0);
        } else if ((kind == "clock" || kind == "spectrum") && (name == "color" || name == "alpha")) {
            EditNumber(value, 0, name == "color" ? 0xffffff : 255);
            object = &profile;
            if (name == "color" && kind == "clock")profile["customColor"] = true;
        } else if (kind == "calendar" && (name == "textColor" || name == "panelColor" || name == "highlightColor")) {
            calendar::Rgba parsed;
            Check(value.is_string() && calendar::ParseRgba(value.get<std::string>(), parsed));
        } else if (kind == "spectrum" && (name == "barWidth" || name == "barGap")) {
            EditNumber(value, name == "barWidth" ? 2 : 0, name == "barWidth" ? 24 : 12);
            object = &profile;
        } else if (kind == "dock" && (name == "iconScale" || name == "iconSpacing" || name == "bottomOffset")) {
            if (name == "iconScale")EditNumber(value, 50, 120);
            else if (name == "iconSpacing")EditNumber(value, 4, 24);
            else EditNumber(value, 0, 160);
        } else if (kind == "organizer" && (name == "iconScale" || name == "iconSpacing" || name == "showNames")) {
            object = &base;
            if (name == "showNames")Check(value.is_boolean());
            else if (name == "iconScale")EditNumber(value, 50, 120);
            else EditNumber(value, 0, 24);
        } else if (kind == "icons" && name == "autoHideDelay") {
            EditNumber(value, 3, 60);
        } else if (kind == "island" && (name == "hoverDelayMs" || name == "hoverExpand" || name == "autoHide" ||
                                       name == "size" || name == "shape")) {
            object = &all.at("island.display");
            if (name == "hoverDelayMs")EditNumber(value, 100, 1000);
            else if (name == "size")Check(value == "small" || value == "standard" || value == "large");
            else if (name == "shape")Check(value == "standard" || value == "capsule");
            else Check(value.is_boolean());
        } else if (kind == "pomodoro" && name == "focus") {
            object = &all.at(key + ".timer");
            EditNumber(value, 1, 120);
        } else if ((kind == "taskbar" && (name == "transparent" || name == "autoHide" ||
                    name == "transparentTaskbar" || name == "autoHideTaskbar")) ||
                   (kind == "icons" && (name == "enableAutoHide" || name == "showIconsOnAnyInput"))) {
            Check(value.is_boolean());
        } else Check(false, "模板不支持此参数");
        Check(object->contains(name), "该组件缺少此参数");
        object->at(name) = value;
    }
}

void EditPapers(Json &doc, const Json &edits, const fs::path &libraryPath, Sources &sources) {
    if (edits.empty())return;
    auto &all = doc.at("components");
    auto &papers = doc.at("wallpapers");
    if (!all.contains("wallpaper"))
        all["wallpaper"] = {{"version", 1}, {"pauseFullscreen", false}, {"displays", Json::array()}};
    auto &rows = all.at("wallpaper").at("displays");
    wallpaper::Library library(libraryPath.u8string());
    std::set<std::string> seen;
    for (const auto &edit : edits) {
        const auto display = edit.at("display").get<std::string>();
        Check(edit.size() == 3 && seen.insert(display).second);
        const auto &screens = doc.at("screens");
        Check(std::any_of(screens.begin(), screens.end(), [&](const Json &s){return s.at("id") == display;}));
        auto row = std::find_if(rows.begin(),rows.end(),[&](const Json &r){return r.at("display") == display;});
        if (row == rows.end()) {
            rows.push_back({{"display", display}, {"volume", 0}, {"paused", false}});
            row = rows.end() - 1;
        }
        const auto &fit = edit.at("fit");
        Check(fit == "cover" || fit == "contain");
        (*row)["fit"] = fit;
        if (edit.at("id").is_null()) {
            Check(row->contains("wallpaperId"));
            continue;
        }
        const auto id = edit.at("id").get<std::string>();
        Check(!id.empty() && libraryPath.is_absolute() && library.Load().ok, "壁纸库不可用");
        const auto entry = library.Find(id);
        Check(entry && fs::is_regular_file(fs::u8path(entry->localPath)), "所选壁纸不可用");
        const auto &item = entry->item;
        papers[id] = {{"title",item.title},{"kind",item.kind==wallpaper::MediaKind::Video?"video":"image"},
                      {"width",item.width},{"height",item.height},{"source",entry->protectedMedia?"official":"local"},
                      {"path",nullptr}};
        if (!entry->protectedMedia)papers[id]["path"] = sources.Add(fs::u8path(entry->localPath));
        (*row)["wallpaperId"] = id;
        (*row)["paused"] = false;
    }
    // A photo may be shared with another display or with a Moments widget.
    std::set<std::string> ids,assets;
    for (const auto &row : rows)ids.insert(row.at("wallpaperId").get<std::string>());
    for (auto it=papers.begin();it!=papers.end();) {
        if (!ids.count(it.key()))it=papers.erase(it);
        else {
            if (it->at("path").is_string())assets.insert(it->at("path").get<std::string>());
            ++it;
        }
    }
    for (const auto &[key,component] : all.items())
        if (Ends(key,".media"))for (const auto &ref:component.at("items"))assets.insert(ref.get<std::string>());
    for (auto it=sources.assets.begin();it!=sources.assets.end();)
        if (!assets.count(it.key()))it=sources.assets.erase(it);else ++it;
}

void SaveEditedPackage(const fs::path &source, const fs::path &target, const Json &cmd,
                       const Slots &slots, const fs::path &libraryPath) {
    const auto &changes=cmd.at("changes"), &papers=cmd.at("papers");
    const auto name=cmd.at("name").get<std::string>();
    Check(cmd.size()==8 && ValidName(name) && cmd.at("apply").is_boolean() &&
          changes.is_array() && changes.size()<=512 && papers.is_array() && papers.size()<=64);
    PackageReader original(source);
    auto &doc=original.doc;
    Validate(doc,slots);
    doc["name"]=name;
    for(const auto &change:changes)EditComponent(doc.at("components"),change);
    if(doc.value("layout","")=="store-v1" && !changes.empty())doc["customLayout"]=true;
    Sources sources;
    sources.assets=doc.at("assets");
    EditPapers(doc,papers,libraryPath,sources);
    WritePackage(target,doc,sources,slots,&original);
}
fs::path StoreFolder() {
    wchar_t exe[32768]{};
    auto length = GetModuleFileNameW(nullptr, exe, 32768);
    Check(length && length < 32768);
    return fs::path(exe).parent_path() / "ui/assets/store";
}
// Mock fulfillment uses the built-in catalog. The page only supplies a product ID.
void Acquire(const std::string &id, const fs::path &target, const Slots &slots) {
    const auto folder = StoreFolder();
    auto catalog = Parse(Read(folder / "catalog.json"));
    const auto item = std::find_if(catalog.begin(), catalog.end(), [&](const Json &p) { return p.at("id") == id; });
    Check(item != catalog.end(), "找不到该商城模板");
    const auto &product = *item;
    const auto art = product.at("art").get<std::string>();
    Check(!art.empty() && art.find_first_not_of("abcdefghijklmnopqrstuvwxyz") == std::string::npos);
    Sources sources;
    auto image = sources.Add(folder / (art + ".jpg"));
    const auto wid = "store-" + art;
    const auto material = product.at("material").get<std::string>();
    const auto &clockPos = product.at("clock"), &date = product.at("calendar"), &today = product.at("today");
    settings::SettingsSnapshot time;
    time.clock.enabled = true;
    time.clock.style = clockPos.at("style").get<std::string>();
    Check(clock::ValidStyle(time.clock.style));
    auto &face = time.clock.Active();
    face.x = clockPos.at("x");
    face.y = clockPos.at("y");
    face.width = face.height = 190;
    face.material = material == "liquid-glass" ? clock::kMaterialLiquid : clock::kMaterialFrosted;
    calendar::Preferences cal;
    cal.enabled = true;
    cal.theme = calendar::ParseTheme(date.at("theme").get<std::string>()).value();
    *cal.Active() = {date.at("x"), date.at("y"), 190, 190, true};
    cal.ActiveAppearance().material = calendar::ParseMaterial(material).value();
    std::string clockJson, calJson;
    Check(settings::JsonSettingsCodec{}.Encode(time, clockJson) &&
          calendar::CalendarPreferencesCodec{}.Encode(cal, calJson));
    std::vector<dynamic_island::ExpandedWidget> widgets;
    for (const auto &widget : product.at("island")) {
        const auto &ids = dynamic_island::ExpandedWidgetIds;
        auto it = std::find(ids.begin(), ids.end(), widget.get<std::string>());
        Check(it != ids.end());
        widgets.push_back(static_cast<dynamic_island::ExpandedWidget>(it - ids.begin()));
    }
    auto layout = dynamic_island::EncodeExpandedLayout(widgets);
    Check(layout <= dynamic_island::ExpandedLayoutMaximum);
    Json components;
    components["clock"] = Parse(clockJson);
    components["calendar"] = Parse(calJson);
    components["today"] = {{"version", 1},   {"enabled", true},    {"locked", false},
                           {"placed", true}, {"x", today.at("x")}, {"y", today.at("y")},
                           {"width", 400},   {"height", 190},      {"material", material}};
    components["island"] = {{"version", 1}, {"enabled", true}, {"locked", true}, {"placed", false},   {"x", 0},
                            {"y", 0},       {"width", 260},    {"height", 48},   {"material", "none"}};
    components["island.display"] = {
        {"version", 1},       {"expandedLayout", layout}, {"hoverDelayMs", product.at("delay")},
        {"screen", -1},       {"shape", "capsule"},       {"size", "standard"},
        {"material", "none"}, {"hoverExpand", true},      {"autoHide", true}};
    Json display = {{"display", "1"}, {"fit", "cover"}, {"paused", false}, {"volume", 0}, {"wallpaperId", wid}};
    components["wallpaper"] = {{"version", 1}, {"pauseFullscreen", false}, {"displays", Json::array({display})}};
    Json screen = {{"id", "1"}, {"primary", true}, {"x", 0}, {"y", 0}, {"w", 1920}, {"h", 1080}, {"dpi", 96}};
    Json doc = {{"format", "Kongdesktop"},
                {"version", 1},
                {"name", product.at("name")},
                {"author", product.at("author")},
                {"layout", "store-v1"},
                {"todos", false},
                {"taskCount", 0},
                {"components", components},
                {"screens", Json::array({screen})}};
    doc["wallpapers"][wid] = {{"title", product.at("name")}, {"kind", "image"}, {"width", 2560}, {"height", 1440},
                              {"source", "local"},           {"path", image}};
    WritePackage(target, doc, sources, slots);
}
// Only a catalog entry can choose the native component and style. The user's
// selections are persisted separately so applying can keep current positions.
Json WidgetProduct(const std::string &id, const Json &options, const fs::path &root = {}) {
    std::string base = id;
    if (!root.empty()) {
        const auto file = root / "published" / (id + ".json");
        if (fs::exists(file)) {
            const auto listing = Parse(Read(file, 16384));
            Check(listing.contains("kind"));
            base = listing.at("source").get<std::string>();
        }
    }
    const auto catalog = Parse(Read(StoreFolder() / "widgets.json"));
    auto it = std::find_if(catalog.begin(), catalog.end(), [&](const Json &p) { return p.at("id") == base; });
    Check(it != catalog.end(), "找不到该商城组件");
    const auto &defaults = it->at("options");
    Check(options.is_object() && options.size() == defaults.size());
    for (const auto &[key, initial] : defaults.items()) {
        const auto &value = options.at(key);
        if (initial.is_boolean())
            Check(value.is_boolean());
        else if (initial.is_string())
            Check(value.is_string());
        else
            Check(value.is_number_integer());
    }
    return *it;
}
std::string WidgetConfig(const Json &product, const Json &options, const std::string &current = {}) {
    const auto kind = product.at("kind").get<std::string>(), style = product.at("style").get<std::string>();
    auto number = [&](const char *key, int lo, int hi) {
        auto &value = options.at(key);
        Check(value.is_number_integer() && value >= lo && value <= hi, "组件选项超出范围");
        return value.get<int>();
    };
    auto color = [&](const char *key) {
        calendar::Rgba parsed;
        const auto hex = options.at(key).get<std::string>();
        Check(hex.size() == 7 && calendar::ParseRgba(hex, parsed), "组件颜色无效");
        return parsed;
    };
    auto alpha = [&] { return (number("opacity", 10, 100) * 255 + 50) / 100; };
    const bool locked = options.at("locked");
    std::string result;
    if (kind == "spectrum") {
        spectrum::Preferences p;
        Check(current.empty() || spectrum::DecodePreferences(current, p));
        Check(style == "blocks" || style == "waves");
        p.style = style == "blocks" ? spectrum::Style::Blocks : spectrum::Style::Waves;
        p.window = spectrum::Scaled(p.window, number("scale", 50, 150));
        p.window.enabled = true;
        p.window.locked = locked;
        p.Current().barWidth = number("barWidth", 2, 24);
        p.Current().barGap = number("barGap", 0, 12);
        if (style == "blocks") {
            p.blocks.color = color("color").rgb;
            p.blocks.alpha = alpha();
        }
        Check(spectrum::EncodePreferences(p, result));
        return result;
    }
    const int size = number("size", 160, 320);
    const auto material = options.at("material").get<std::string>();
    Check(material == "none" || material == "liquid-glass" || material == "frosted-glass" || material == "acrylic");
    if (kind == "clock") {
        settings::SettingsSnapshot snapshot;
        settings::JsonSettingsCodec codec;
        Check(current.empty() || codec.Decode(current, snapshot));
        auto &c = snapshot.clock;
        const auto previous = c.Active();
        Check(clock::ValidStyle(style) && clock::IsCard(clock::ParseStyle(style)));
        c.style = style;
        c.enabled = true;
        auto &face = c.Active();
        face.x = previous.x;
        face.y = previous.y;
        face.width = face.height = size;
        face.legacySize = false;
        face.scale = 100;
        face.color = color("color").rgb;
        face.customColor = true;
        face.alpha = alpha();
        face.material = material == "none"           ? clock::kMaterialNone
                        : material == "acrylic"      ? clock::kMaterialAcrylic
                        : material == "liquid-glass" ? clock::kMaterialLiquid
                                                     : clock::kMaterialFrosted;
        face.locked = locked;
        Check(codec.Encode(snapshot, result));
    } else {
        Check(kind == "calendar");
        calendar::Preferences p;
        calendar::CalendarPreferencesCodec codec;
        Check(current.empty() || codec.Decode(current, p));
        const auto previous = *p.Active();
        p.theme = calendar::ParseTheme(style).value();
        Check(calendar::IsSquare(p.theme));
        p.enabled = true;
        p.locked = locked;
        *p.Active() = {previous.x, previous.y, size, size, previous.hasPosition};
        p.ActiveAppearance().material = calendar::ParseMaterial(material).value();
        p.ActiveAppearance().textColor = color("color");
        p.ActiveAppearance().highlightColor = color("highlight");
        Check(codec.Encode(p, result));
    }
    return result;
}
// Local mock author catalog. A desktop refers to an immutable library ZIP.
// A widget lists only a supported renderer and its validated default values.
Json CreateListing(const Json &cmd, const fs::path &root, const Slots &slots) {
    const auto source = cmd.at("source").get<std::string>();
    const auto name = cmd.at("name").get<std::string>();
    const auto author = cmd.at("author").get<std::string>();
    const auto intro = cmd.at("intro").get<std::string>();
    const auto &price = cmd.at("price");
    Check(ValidId(source) && ValidName(name) && ValidName(author) && !intro.empty() && intro.size() <= 1200 &&
          price.is_number_integer() && price >= 0 && price <= 9999, "请检查作品信息和价格");
    Json item = {{"id",Unique()},{"source",source},{"name",name},{"author",author},{"intro",intro},{"price",price}};
    if (cmd.contains("options")) {
        const auto &options=cmd.at("options");
        const auto base=WidgetProduct(source,options);
        WidgetConfig(base,options);
        Check(slots.count(base.at("kind").get<std::string>()) != 0);
        for(auto key:{"kind","style","art"}) item[key]=base.at(key);
        item["options"]=options;
    } else {
        PackageReader package(root / (source+".zip"));
        const auto &doc=package.doc;
        Validate(doc,slots);
        Check(doc.at("todos") == false,"模板包含个人待办，请另存一份不含待办内容的模板");
        package.Assets();
        item["screens"]=doc.at("screens").size();
        item["wallpapers"]=doc.at("wallpapers").size();
        item["assets"]=doc.at("assets").size();
        item["components"]=Json::array();
        for(const auto &[key,value]:doc.at("components").items()) {
            if(key.find('.')==std::string::npos && key!="wallpaper" && key!="glass")item["components"].push_back(key);
        }
    }
    return item;
}
// Only send display settings to the WebView. In particular, do not forward task
// contents, organizer items, Dock targets or paths from an imported package.
void DisplayFields(Json &out, const Json &value) {
    for (auto field : {"enabled", "locked", "placed", "hasPosition", "x", "y", "width", "height", "material",
                       "style", "theme", "scale", "color", "alpha", "customColor", "textColor", "panelColor",
                       "highlightColor", "boardView", "city", "barGap", "barWidth", "size", "shape", "hoverDelayMs",
                       "hoverExpand", "autoHide", "animationSpeed", "bounce", "iconScale", "iconSpacing", "bottomOffset", "showNames",
                       "frosted", "transparent", "acrylic", "transparentTaskbar", "autoHideTaskbar", "hideBehavior",
                       "mode", "layout", "enableAutoHide", "autoHideDelay", "showIconsOnAnyInput", "manuallyHidden",
                       "focus", "shortBreak", "longBreak", "rounds", "autoStart", "sound", "preset", "yearly",
                       "countUp", "accent", "accentAlpha"}) {
        auto it = value.find(field);
        if (it != value.end() && (it->is_boolean() || it->is_number() ||
            (it->is_string() && it->get_ref<const std::string &>().size() <= 128)))
            out[field] = *it;
    }
}
Json ComponentDetails(const Json &all, const Slots &slots) {
    Json result = Json::array();
    for (const auto &[key, raw] : all.items()) {
        if (!slots.count(key) || key == "wallpaper" || key == "todo" || key == "glass")
            continue;
        const auto dot = key.find('.');
        const auto kind = key.substr(0, dot);
        if (dot != key.npos && key.find_first_not_of("0123456789", dot + 1) != key.npos)
            continue;
        if (kind == "organizer") {
            int groupIndex = 0;
            for (const auto &group : raw.at("collections")) {
                Json row = {{"kind", kind}, {"index", groupIndex++}};
                DisplayFields(row, group);
                DisplayFields(row, group.at("bounds"));
                result.push_back(std::move(row));
            }
            continue;
        }
        const int index = dot == key.npos ? 0 : std::stoi(key.substr(dot + 1));
        Json row = {{"kind", kind}, {"index", index}};
        const auto &config = kind == "clock" ? raw.at("clock") : raw;
        DisplayFields(row, config);
        if (config.contains("window"))
            DisplayFields(row, config.at("window"));
        if (kind == "clock" || kind == "calendar" || kind == "spectrum") {
            const auto style = config.at(kind == "calendar" ? "theme" : "style").get<std::string>();
            const auto &profiles = config.contains("profiles") ? config.at("profiles") : config;
            if (profiles.contains(style))
                DisplayFields(row, profiles.at(style));
            if (kind == "clock" && clock::IsCard(clock::ParseStyle(style)) && !row.contains("width")) {
                const auto extent = profiles.at(style).value("legacySize", false) ? 152 : 190;
                row["width"] = row["height"] = extent * row.value("scale", 100) / 100;
            }
        }
        if (kind == "island" && all.contains("island.display")) {
            const auto &display = all.at("island.display");
            DisplayFields(row, display);
            std::vector<dynamic_island::ExpandedWidget> layout;
            if (display.contains("expandedLayout") && display.at("expandedLayout").is_number_unsigned() &&
                dynamic_island::DecodeExpandedLayout(display.at("expandedLayout").get<unsigned>(), layout)) {
                std::string names;
                for (auto widget : layout) {
                    if (!names.empty()) names += ",";
                    names += dynamic_island::ExpandedWidgetIds[static_cast<size_t>(widget)];
                }
                row["expandedLayout"] = names;
            }
        }
        for (auto suffix : {".look", ".timer", ".event", ".media"}) {
            if (!all.contains(key + suffix)) continue;
            const auto &extra = all.at(key + suffix);
            DisplayFields(row, extra);
            if (extra.contains("items")) row["mediaCount"] = extra.at("items").size();
        }
        if (index && all.contains(kind + ".paused")) {
            const auto &paused = all.at(kind + ".paused");
            if (std::find(paused.begin(), paused.end(), index) != paused.end())
                row["paused"] = true;
        }
        result.push_back(std::move(row));
    }
    return result;
}

// Thumbnails are optional. Never extract a video or use a package path as a local filename.
std::string Thumbnail(PackageReader &package, const std::string &name, const fs::path &root) {
    namespace images = platform::windows::wallpaper;
    const auto &asset = package.doc.at("assets").at(name);
    Check(name == "assets/" + AssetName(asset));
    std::string bytes, error;
    package.zip.Extract(name, 16 * 1024 * 1024, [&](const char *data, size_t size) { bytes.append(data, size); });
    Check(Digest([&](const template_zip::Sink &sink) { sink(bytes.data(), bytes.size()); }) == asset.at("sha256"));
    images::StaticImageSource source;
    source.bytes = bytes.size();
    source.read = [&](uint64_t offset, char *data, size_t size, size_t &read) {
        if (offset > bytes.size()) return false;
        read = bytes.copy(data, size, static_cast<size_t>(offset));
        return true;
    };
    images::StaticImage image;
    if (images::LoadStaticImage(L"", &source, 512, 320, false, nullptr, image, error) != images::StaticImageLoad::Loaded)
        return {};
    TempFile temp{root / Unique()};
    if (!images::SaveStaticImageJpeg(image, temp.path.wstring())) return {};
    return music::auth::Base64(Read(temp.path, 128 * 1024));
}
Json TemplateDetails(PackageReader &package, const Slots &slots, const fs::path &root,
                     std::map<std::string, std::string> &cache) {
    const auto &doc = package.doc;
    const auto &all = doc.at("components");
    Json screens = Json::array(), papers = Json::array();
    for (const auto &s : doc.at("screens")) {
        Json screen;
        for (auto key : {"id", "x", "y", "w", "h", "dpi", "primary"}) screen[key] = s.at(key);
        screens.push_back(std::move(screen));
    }
    if (all.contains("wallpaper")) {
        const auto &settings = all.at("wallpaper");
        for (const auto &display : settings.at("displays")) {
            const auto id = display.at("wallpaperId").get<std::string>();
            const auto &info = doc.at("wallpapers").at(id);
            Json paper = {{"id", id}, {"title", info.at("title")}, {"kind", info.at("kind")},
                          {"source", info.at("source")}, {"pauseFullscreen", settings.value("pauseFullscreen", false)}};
            for (auto field : {"display", "fit", "volume", "paused"}) paper[field] = display.at(field);
            for (auto field : {"width", "height"})
                if (info.contains(field) && info.at(field).is_number_unsigned()) paper[field] = info.at(field);
            if (info.at("kind") == "image" && info.at("source") == "local") {
                const auto path = info.at("path").get<std::string>();
                if (!cache.count(path) && cache.size() < 64) {
                    try { cache[path] = Thumbnail(package, path, root); }
                    catch (const std::exception &) { /* Keep the layout for unsupported or oversized images. */ }
                }
                if (cache.count(path) && !cache.at(path).empty()) paper["thumbnail"] = cache.at(path);
            }
            papers.push_back(std::move(paper));
        }
    }
    return {{"screens", screens}, {"wallpapers", papers}, {"components", ComponentDetails(all, slots)}};
}
fs::path Dialog(HWND owner, bool save) {
    wchar_t path[32768]{};
    OPENFILENAMEW dialog{sizeof(dialog)};
    dialog.hwndOwner = owner;
    dialog.lpstrFile = path;
    dialog.nMaxFile = 32768;
    dialog.lpstrFilter = L"Kongdesktop 桌面模板 (*.zip)\0*.zip\0";
    dialog.lpstrDefExt = L"zip";
    dialog.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (save ? GetSaveFileNameW(&dialog) : GetOpenFileNameW(&dialog)) {
        Check(_wcsicmp(fs::path(path).extension().c_str(), L".zip") == 0, "请选择 .zip 格式的桌面模板");
        return path;
    }
    Check(CommDlgExtendedError() == 0, "无法打开文件选择器");
    return {};
}
} // namespace

DesktopTemplates::DesktopTemplates(const DesktopApplicationOptions &o) {
    auto data = fs::u8path(o.applicationSettings.dataDirectory);
    if (!data.is_absolute())
        return;
    root_ = data / "DesktopTemplates";
    auto add = [&](std::string id, const std::string &path, int count = 1, std::string side = {}) {
        if (!fs::u8path(path).is_absolute())
            return;
        for (int i = 0; i < count; ++i) {
            const auto key = i ? id + "." + std::to_string(i) : id;
            auto file = fs::u8path(i ? path + ".instance-" + std::to_string(i) + ".json" : path);
            slots_[key] = file;
            if (!side.empty())
                slots_[key + side] = fs::path(file).concat(side);
        }
        if (count > 1 && id != "today" && id != "music")
            slots_[id + ".paused"] = fs::u8path(path + ".paused");
    };
    add("clock", o.clockPreferencesPath, 16);
    add("calendar", o.calendarPreferencesPath, 16);
    add("today", o.todayTodoPreferencesPath, 32);
    add("weather", o.weatherPreferencesPath, 16);
    add("performance", o.performancePreferencesPath, 16, ".look");
    add("spectrum", o.spectrumPreferencesPath, 16);
    add("almanac", o.almanacPreferencesPath, 16);
    add("music", o.musicDesktop.path, 16);
    add("moments", o.momentsPreferencesPath, 16, ".media");
    add("countdown", o.countdownPreferencesPath, 16, ".event");
    add("pomodoro", o.pomodoroPreferencesPath, 16, ".timer");
    add("dock", o.dock.preferencesPath);
    add("organizer", o.organizerPreferencesPath);
    add("glass", o.glassSettingsPath);
    add("icons", o.desktopIconsPreferencesPath);
    add("taskbar", o.taskbarPaths.stateFile);
    add("island", o.dynamicIslandPreferencesPath);
    if (slots_.count("island")) {
        slots_["island.tools"] = fs::path(slots_.at("island")).concat(".tools-settings");
        auto base = slots_.at("island");
        base.replace_extension();
        slots_["island.display"] = fs::path(base).concat("-display.json");
        slots_["island.notifications"] = fs::path(base).concat("-notifications.json");
    }
    if (slots_.count("calendar"))
        slots_["todo"] = slots_.at("calendar").parent_path() / "todo-data" / "local" / "todo-data.json";
    wallpaper_ = fs::u8path(o.wallpaperOptions.root);
    if (wallpaper_.is_absolute())
        slots_["wallpaper"] = wallpaper_ / "preferences.json";
}
fs::path DesktopTemplates::Package(const std::string &id) const {
    Check(!root_.empty(), "模板目录不可用");
    Check(ValidId(id) || id == "undo");
    return root_ / (id + ".zip");
}
std::string DesktopTemplates::Save(std::string name, bool todos) {
    Check(ValidName(name), "请输入模板名称");
    auto id = Unique();
    auto target = Package(id);
    Sources sources;
    Json doc = {{"format", "Kongdesktop"},
                {"version", 1},
                {"name", name},
                {"todos", todos},
                {"components", Json::object()},
                {"screens", Screens()},
                {"wallpapers", Json::object()},
                {"taskCount", 0}};
    for (const auto &[key, path] : slots_) {
        if (key == "todo" && !todos)
            continue;
        auto source = path;
        if (!fs::exists(source))
            source = fs::path(path).concat(".bak");
        if (!fs::exists(source)) {
            if (key == "todo")
                doc["components"][key] = Json{{"version", 1}, {"tasks", Json::array()}, {"outbox", Json::array()}};
            continue;
        }
        std::string value;
        try {
            value = Clean(key, Read(source));
        } catch (...) {
            auto backup = fs::path(path).concat(".bak");
            Check(source != backup && fs::exists(backup), ("无法读取组件配置 " + key).c_str());
            value = Clean(key, Read(backup));
        }
        if (key == "todo") {
            auto tasks = Parse(value).at("tasks");
            doc["taskCount"] = TaskCount(tasks);
        }
        if (Ends(key, ".media")) {
            auto media = Parse(value);
            for (auto &item : media.at("items"))
                item = sources.Add(fs::u8path(item.get<std::string>()));
            value = media.dump();
        }
        if (key == "wallpaper") {
            wallpaper::Library library(wallpaper_.u8string());
            Check(library.Load().ok, "壁纸库不可用");
            for (const auto &display : Parse(value).at("displays").get<Json::array_t>()) {
                auto wid = display.at("wallpaperId").get<std::string>();
                auto entry = library.Find(wid);
                Check(entry.has_value() && fs::is_regular_file(fs::u8path(entry->localPath)), "找不到已应用的壁纸");
                auto &info = doc["wallpapers"][wid];
                info = {{"title", entry->item.title},
                        {"kind", entry->item.kind == wallpaper::MediaKind::Video ? "video" : "image"},
                        {"width", entry->item.width},
                        {"height", entry->item.height},
                        {"source", entry->protectedMedia ? "official" : "local"},
                        {"path", nullptr}};
                if (!entry->protectedMedia)
                    info["path"] = sources.Add(fs::u8path(entry->localPath));
            }
        }
        if (Ends(key, ".paused")) {
            auto indices = Json::array();
            std::istringstream stream(value);
            int index;
            while (stream >> index)
                indices.push_back(index);
            doc["components"][key] = std::move(indices);
        } else
            doc["components"][key] = Parse(value);
    }
    WritePackage(target, doc, sources, slots_);
    return id;
}
std::string DesktopTemplates::Import(const fs::path &source) {
    auto id = Unique();
    auto target = Package(id);
    fs::create_directories(root_);
    TempFile temp{root_ / Unique()};
    Check(fs::file_size(source) <= template_zip::MaxBytes, "模板超过 ZIP 的 4 GiB 限制");
    fs::copy_file(source, temp.path);
    {
        PackageReader package(temp.path);
        Validate(package.doc, slots_);
        package.Assets();
    }
    Publish(temp.path, target);
    return id;
}
void DesktopTemplates::Export(const std::string &id, const fs::path &target) const { Copy(Package(id), target); }
std::string DesktopTemplates::Apply(const std::string &id) {
    const bool widget = id.rfind("widget:", 0) == 0;
    Json doc;
    auto assets = root_ / "media";
    TempFile snapshot{};
    std::string widgetKey;
    if (widget) {
        const auto sku = id.substr(7);
        Check(ValidId(sku) && !root_.empty());
        const auto options = Parse(Read(root_ / "widgets" / (sku + ".json"), 4096));
        const auto product = WidgetProduct(sku, options, root_);
        widgetKey = product.at("kind").get<std::string>();
        auto source = slots_.at(widgetKey);
        if (!fs::exists(source))
            source = fs::path(source).concat(".bak");
        std::string current;
        doc = {{"format", "Kongdesktop"},  {"version", 1},
               {"name", "上一次组件设置"}, {"todos", false},
               {"taskCount", 0},           {"components", Json::object()},
               {"screens", Json::array()}, {"wallpapers", Json::object()},
               {"widgetKey", widgetKey}};
        if (fs::exists(source)) {
            current = Clean(widgetKey, Read(source));
            doc["components"][widgetKey] = Parse(current);
        }
        // Only this one component belongs in the undo, even if other settings change later.
        snapshot.path = root_ / Unique();
        WritePackage(snapshot.path, doc, Sources{}, slots_);
        doc["components"][widgetKey] = Parse(WidgetConfig(product, options, current));
        Validate(doc, slots_);
    } else {
        PackageReader package(Package(id));
        Validate(package.doc, slots_);
        package.Assets(assets);
        doc = std::move(package.doc);
        if (id == "undo" && doc.contains("widgetKey")) {
            widgetKey = doc.at("widgetKey").get<std::string>();
            Check(widgetKey == "clock" || widgetKey == "calendar" || widgetKey == "spectrum");
        }
    }
    auto resource = [&](const Json &ref) { return assets / AssetName(doc.at("assets").at(ref.get<std::string>())); };
    auto screens = Screens();
    const bool includeTodos = doc.at("todos");
    const bool partial = doc.value("layout", "") == "store-v1";
    if (partial && !screens.empty()) {
        auto primary =
            std::find_if(screens.begin(), screens.end(), [](const Json &s) { return s.at("primary") == true; });
        if (primary != screens.end())
            screens = Json::array({*primary});
        if (doc.value("customLayout",false))MapGeometry(doc.at("components"),doc.at("screens"),screens);
        else MapStoreLayout(doc, screens.front());
    }
    // Keep the previous undo available until the entire switch succeeds.
    if (!widget && id != "undo")
        snapshot.path = Package(Save("上一次桌面", includeTodos));
    std::map<fs::path, std::optional<std::string>> changes, original;
    // Import only wallpaper assets used by this layout. Keep the user's library,
    // and reuse matching content when another template already imported it.
    std::vector<std::string> added;
    wallpaper::Library library(wallpaper_.u8string());
    try {
        for (const auto &[key, path] : slots_) {
            if (key == "todo" && !includeTodos)
                continue;
            if (!widgetKey.empty() && key != widgetKey)
                continue;
            if (partial && !doc.at("components").contains(key))
                continue;
            changes[path] = std::nullopt;
            auto backup = fs::path(path).concat(".bak");
            if (fs::exists(backup))
                changes[backup] = std::nullopt;
            if (!doc.at("components").contains(key))
                continue;
            auto value = Clean(key, ConfigText(key, doc.at("components").at(key)));
            if (!Ends(key, ".paused")) {
                auto config = Parse(value);
                if (Ends(key, ".media"))
                    for (auto &item : config.at("items"))
                        item = resource(item).u8string();
                else if (key == "wallpaper") {
                    Check(library.Load().ok, "壁纸库不可用");
                    std::set<std::string> mapped;
                    Json rows = Json::array();
                    for (auto display : config.at("displays")) {
                        for (const auto &screen : doc.at("screens"))
                            if (!screens.empty() && screen.at("id") == display.at("display")) {
                                display["display"] = TargetScreen(screen, screens).at("id");
                                break;
                            }
                        if (!mapped.insert(display.at("display").get<std::string>()).second)
                            continue;
                        auto wid = display.at("wallpaperId").get<std::string>();
                        const auto &ref = doc.at("wallpapers").at(wid).at("path");
                        auto existing = library.Find(wid);
                        if (ref.is_null())
                            Check(existing && existing->protectedMedia &&
                                      fs::is_regular_file(fs::u8path(existing->localPath)),
                                  "请先在本机下载模板使用的桌面壁纸");
                        else {
                            auto media = resource(ref);
                            auto matches = [&](const wallpaper::LibraryEntry &e) {
                                return e.imported && fs::is_regular_file(fs::u8path(e.localPath)) &&
                                       fs::file_size(fs::u8path(e.localPath)) == fs::file_size(media) &&
                                       FileHash(fs::u8path(e.localPath)) == media.stem().u8string();
                            };
                            if (!existing || !matches(*existing)) {
                                auto it = std::find_if(library.Items().begin(), library.Items().end(), matches);
                                if (it != library.Items().end())
                                    display["wallpaperId"] = it->item.id;
                                else {
                                    auto imported = library.ImportLocal(media.u8string());
                                    Check(imported.ok, "无法导入壁纸资源");
                                    added.push_back(imported.id);
                                    display["wallpaperId"] = imported.id;
                                }
                            }
                        }
                        rows.push_back(std::move(display));
                    }
                    if (partial && fs::exists(path)) {
                        auto current = Parse(Clean(key, Read(path)));
                        config["pauseFullscreen"] = current.at("pauseFullscreen");
                        for (const auto &row : current.at("displays"))
                            if (!mapped.count(row.at("display").get<std::string>()))
                                rows.push_back(row);
                    }
                    config["displays"] = std::move(rows);
                } else if (partial && key == "island.display" && fs::exists(path)) {
                    auto current = Parse(Clean(key, Read(path)));
                    current.update(config);
                    config = std::move(current);
                } else if (!partial && key != "todo" && key != "glass" && !Ends(key, ".media"))
                    MapGeometry(config, doc.at("screens"), screens);
                value = Clean(key, config.dump());
            }
            changes[path] = std::move(value);
        }
        for (const auto &[path, value] : changes) {
            if (fs::exists(path))
                original[path] = Read(path);
            else if (value)
                original[path] = std::nullopt;
        }
        std::vector<fs::path> committed;
        committed.reserve(original.size());
        try {
            for (const auto &[path, previous] : original) {
                const auto &next = changes.at(path);
                if (next == previous)
                    continue;
                if (next)
                    Write(path, *next);
                else
                    fs::remove(path);
                committed.push_back(path);
            }
            if (id != "undo")
                Publish(snapshot.path, Package("undo"));
            else
                fs::remove(Package("undo"));
        } catch (...) {
            bool complete = true;
            for (auto it = committed.rbegin(); it != committed.rend(); ++it) {
                const auto &old = original.at(*it);
                try {
                    if (old)
                        Write(*it, *old);
                    else
                        fs::remove(*it);
                } catch (...) {
                    complete = false;
                }
            }
            if (!complete) {
                snapshot.path.clear(); // Keep the recovery template in the library.
                throw std::runtime_error("部分配置未能恢复，请检查文件权限后重新应用备份");
            }
            throw;
        }
    } catch (...) {
        for (const auto &imported : added)
            library.Remove(imported);
        throw;
    }
    if (!widgetKey.empty())
        return widget ? "已应用组件设置" : "已恢复上一次组件设置";
    return id == "undo" ? "已恢复上一次桌面" : "已应用桌面模板";
}
std::wstring DesktopTemplates::State(std::string notice, bool reopen, std::string createdId) const {
    Json items = Json::array();
    std::error_code ec;
    if (!root_.empty())
        for (auto it = fs::directory_iterator(root_, ec); it != fs::directory_iterator(); it.increment(ec)) {
            const auto &entry = *it;
            const auto id = entry.path().stem().u8string();
            if (entry.path().extension() != ".zip" || !ValidId(id))
                continue;
            try {
                PackageReader package(entry.path());
                const auto &doc = package.doc;
                if (!doc.at("taskCount").is_number_unsigned())
                    continue;
                Json item = {{"id", id}, {"name", doc.at("name")}, {"todos", doc.at("todos")}, {"count", doc.at("taskCount")}};
                try {
                    item["details"] = TemplateDetails(package, slots_, root_, thumbnails_);
                } catch (const std::exception &) { /* Older templates can still be exported. */ }
                items.push_back(std::move(item));
            } catch (const std::exception &) {
                continue;
            }
        }
    Json widgets = Json::array();
    if (!root_.empty()) {
        for (auto it = fs::directory_iterator(root_ / "widgets", ec); it != fs::directory_iterator();
             it.increment(ec)) {
            const auto file = it->path();
            const auto sku = file.stem().u8string();
            if (file.extension() != ".json" || !ValidId(sku))
                continue;
            try {
                auto options = Parse(Read(file, 4096));
                WidgetConfig(WidgetProduct(sku, options, root_), options);
                widgets.push_back({{"id", sku}, {"options", options}});
            } catch (const std::exception &) {
                continue;
            }
        }
    }
    Json published = Json::array();
    if (!root_.empty()) {
        for (auto it = fs::directory_iterator(root_ / "published", ec); it != fs::directory_iterator(); it.increment(ec)) {
            auto file = it->path();
            if (file.extension() != ".json" || !ValidId(file.stem().u8string())) continue;
            try {
                const auto item=Parse(Read(file,16384));
                if(item.at("id")!=file.stem().u8string() || item.value("hidden",false)) continue;
                if(item.contains("kind")) WidgetConfig(WidgetProduct(item.at("source"),item.at("options")),item.at("options"));
                else if(!fs::exists(Package(item.at("source")))) continue;
                published.push_back(item);
            } catch(const std::exception &) {continue;}
        }
    }
    bool widgetUndo = false;
    const bool undo = !root_.empty() && fs::exists(root_ / "undo.zip", ec);
    if (undo) {
        try {
            widgetUndo = PackageReader(Package("undo")).doc.contains("widgetKey");
        } catch (const std::exception &) { /* Keep the library available if the backup is unreadable. */
        }
    }
    return text::Wide(Json{
        {"version", 1},
        {"type", "desktop-templates"},
        {"items", items},
        {"widgets", widgets},
        {"published", published},
        {"createdId", createdId},
        {"notice", notice},
        {"reopen", reopen},
        {"widgetUndo", widgetUndo},
        {"undo", undo}}.dump(-1, ' ', false, Json::error_handler_t::replace));
}
std::optional<std::wstring> DesktopTemplates::Handle(std::wstring_view raw, HWND owner) {
    if (raw.find(L"\"desktop-templates\"") == raw.npos)
        return {};
    try {
        auto cmd = Parse(text::Utf8(std::wstring(raw)));
        if (cmd.at("scope") != "desktop-templates" || cmd.at("version") != 1)
            return {};
        auto action = cmd.at("action").get<std::string>();
        if (action == "list")
            return State();
        if (action == "save") {
            Save(cmd.at("name"), cmd.at("todos"));
            return State("模板已保存");
        }
        if (action == "publish") {
            Check(!root_.empty() && cmd.size() == (cmd.contains("options") ? 9u : 8u));
            auto listing=CreateListing(cmd,root_,slots_);
            const auto id=listing.at("id").get<std::string>();
            Write(root_ / "published" / (id+".json"), listing.dump());
            return State("作品已发布到本机商城");
        }
        const bool importing = action == "import" || action == "import-apply";
        std::string id;
        if (importing) {
            auto source = Dialog(owner, false);
            if (source.empty())
                return State();
            id = Import(source);
            if (action == "import")
                return State("模板已导入");
        } else
            id = action == "undo" ? std::string("undo") : cmd.at("id").get<std::string>();
        Check(action == "undo" || ValidId(id));
        if (action == "customize") {
            const auto copy=Unique();
            SaveEditedPackage(Package(id),Package(copy),cmd,slots_,wallpaper_);
            if (!cmd.at("apply").get<bool>())return State("已另存为新模板",false,copy);
            id=copy;
            action="apply";
        }
        if (action == "unpublish") {
            Check(!root_.empty() && cmd.size()==4);
            const auto file=root_ / "published" / (id+".json");
            auto item=Parse(Read(file,16384));
            Check(item.at("id")==id);
            item["hidden"]=true;
            Write(file,item.dump());
            return State("作品已下架，已获取的副本仍可使用");
        }
        if (action == "widget-save" || action == "widget-apply") {
            Check(!root_.empty());
            const auto file = root_ / "widgets" / (id + ".json");
            const bool saving = action == "widget-save";
            Check(cmd.size() == (saving ? 5u : 4u));
            auto options = saving ? cmd.at("options") : Parse(Read(file, 4096));
            const auto product = WidgetProduct(id, options, root_);
            Check(slots_.count(product.at("kind").get<std::string>()) != 0, "此组件在当前版本不可用");
            WidgetConfig(product, options);
            if (saving) {
                Write(file, options.dump());
                return State("组件设置已保存");
            }
            pending = "widget:" + id;
            return std::wstring{};
        }
        if (action == "acquire") {
            Check(cmd.size() == 4);
            auto target = Package(id);
            if (fs::exists(target))
                return State("该模板已在本地模板库中");
            const auto listing=root_ / "published" / (id+".json");
            if (fs::exists(listing)) {
                const auto item=Parse(Read(listing,16384));
                Check(!item.contains("kind") && !item.value("hidden",false));
                auto source=Package(item.at("source"));
                PackageReader package(source);
                Validate(package.doc,slots_);
                Check(package.doc.at("todos")==false);
                package.Assets();
                Copy(source,target);
            } else Acquire(id, target, slots_);
            return State("已添加到「我的桌面」中的本地桌面模板");
        }
        if (action == "export") {
            auto target = Dialog(owner, true);
            if (target.empty())
                return State();
            Export(id, target);
            return State("已导出 ZIP 模板");
        }
        if (action == "apply" || action == "undo" || action == "import-apply") {
            PackageReader package(Package(id));
            Validate(package.doc, slots_);
            if (package.doc.at("todos") == true) {
                const auto question = L"模板包含 " + std::to_wstring(package.doc.at("taskCount").get<size_t>()) +
                                      L" 条待办，将替换当前所有本地待办。继续应用吗？";
                if (MessageBoxW(owner, question.c_str(), L"桌面模板", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) !=
                    IDYES)
                    return State(importing ? "已仅导入模板，桌面未更改" : "已取消，桌面未更改");
            }
            pending = id;
            return std::wstring{};
        }
        return {};
    } catch (const std::exception &error) {
        return State(error.what());
    }
}
} // namespace kongdesktop::shell
