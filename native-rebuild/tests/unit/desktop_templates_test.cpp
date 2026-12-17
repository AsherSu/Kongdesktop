#include "apps/shell/desktop_application.h"
#include "apps/shell/desktop_templates.h"
#include "apps/shell/template_zip.h"
#include "core/calendar/calendar_preferences_codec.h"
#include "core/settings/json_settings_codec.h"
#include "core/organizer/organizer_store.h"
#include "core/wallpaper/library.h"
#include "core/wallpaper/playback_preferences.h"
#include "platform/windows/mpv_process_controller.h"
#include "platform/windows/text_util.h"
#include "vendor/nlohmann/json.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>

namespace {
namespace fs = std::filesystem;
using namespace kongdesktop;
using Json = nlohmann::json;
void Require(bool ok, const char *why) {
    if (!ok)
        throw std::runtime_error(why);
}
void Write(const fs::path &path, const std::string &value) {
    fs::create_directories(path.parent_path());
    std::ofstream stream(path, std::ios::binary);
    Require(bool(stream << value), "fixture write");
}
std::string Read(const fs::path &path) {
    std::ifstream stream(path, std::ios::binary);
    Require(bool(stream), "fixture read");
    return {std::istreambuf_iterator<char>(stream), {}};
}
shell::DesktopApplicationOptions Options(const fs::path &path) {
    shell::DesktopApplicationOptions options;
    options.verification = true;
    options.applicationSettings.dataDirectory = path.u8string();
    options.clockPreferencesPath = (path / "clock.json").u8string();
    options.calendarPreferencesPath = (path / "calendar.json").u8string();
    options.todayTodoPreferencesPath = (path / "today.json").u8string();
    options.dynamicIslandPreferencesPath = (path / "island.json").u8string();
    options.spectrumPreferencesPath = (path / "spectrum.json").u8string();
    options.momentsPreferencesPath = (path / "moments.json").u8string();
    options.wallpaperOptions.root = (path / "wallpapers").u8string();
    return options;
}
void RoundTrip(const fs::path &root) {
    auto a = root / "source", b = root / "target";
    auto source = Options(a), target = Options(b);
    shell::DesktopTemplates from(source), to(target);
    const fs::path tasks = "todo-data/local/todo-data.json";
    const auto extra = "today.json.instance-1.json";
    const auto widget =
        R"({"version":1,"enabled":true,"locked":true,"material":"acrylic","placed":true,"x":213,"y":195,"width":400,"height":190})";
    const auto todo =
        R"({"version":1,"tasks":[{"id":"a","title":"work","createdAt":0,"updatedAt":0,"revision":9,"reminderAt":0,"recurrence":{"frequency":"monthly","interval":1},"subtasks":[{"id":"s","title":"sub","completed":true}]}],"outbox":[]})";
    const auto previous =
        R"({"version":1,"tasks":[{"id":"b","title":"rest","createdAt":0,"updatedAt":0}],"outbox":[]})";
    const auto empty = from.Save("空桌面", true);
    settings::SettingsSnapshot clock;
    clock.clock.enabled = true;
    clock.clock.Active().x = 310;
    calendar::Preferences calendarSettings;
    calendarSettings.enabled = true;
    calendarSettings.Active()->hasPosition = true;
    calendarSettings.Active()->x = 90;
    std::string encoded;
    Require(settings::JsonSettingsCodec{}.Encode(clock, encoded), "clock fixture");
    Write(a / "clock.json", encoded);
    Require(calendar::CalendarPreferencesCodec{}.Encode(calendarSettings, encoded), "calendar fixture");
    Write(a / "calendar.json", encoded);
    Write(a / extra, widget);
    Write(a / "island.json.tools-settings",
          R"({"version":1,"preferences":{"clipboardEnabled":false,"stashEnabled":true,"clipboardLimit":12}})");
    Write(a / "island.json.tools", "private clipboard history");
    Write(a / "island-display.json", R"({"version":1,"hoverDelayMs":500,"expandedLayout":42})");
    Write(a / tasks, todo);
    Write(a / "photo.jpg", "test-media");
    Write(a / "moments.json.media",
          Json{{"version", 1}, {"items", Json::array({(a / "photo.jpg").u8string()})}}.dump());
    wallpaper::Library library(source.wallpaperOptions.root);
    Require(library.Load().ok, "load source library");
    auto imported = library.ImportLocal((a / "photo.jpg").u8string());
    Require(imported.ok, "import wallpaper");
    Write(a / "wallpapers/preferences.json", Json{{"version", 1},
                                                  {"pauseFullscreen", true},
                                                  {"displays", Json::array({{{"display", "1"},
                                                                             {"wallpaperId", imported.id},
                                                                             {"volume", 42},
                                                                             {"paused", false},
                                                                             {"fit", "cover"}}})}}
                                                 .dump());
    auto package = root / "test.zip";
    from.Export(from.Save("Test A", true), package);
    {
        shell::template_zip::Reader zip(package);
        std::string manifest;
        zip.Extract("template.json", 1024 * 1024, [&](const char *bytes, size_t n) { manifest.append(bytes, n); });
        auto doc = Json::parse(manifest);
        Require(zip.Count() == 2 && doc.at("components").at("clock").is_object(),
                "JSON settings and deduplicated media");
        Require(doc.at("wallpapers").at(imported.id).at("path") ==
                    doc.at("components").at("moments.media").at("items")[0],
                "wallpaper and moments share one ZIP asset");
    }
    auto layout = root / "layout.zip";
    from.Export(from.Save("layout", false), layout);
    Require(Read(layout).find("work") == std::string::npos, "layout must exclude tasks");
    Require(Read(package).find("private clipboard history") == std::string::npos, "exclude clipboard history");
    fs::remove(a / "photo.jpg");
    const auto id = to.Import(package);
    Write(b / tasks, previous);
    Write(b / "today.json.instance-2.json", widget);
    Write(b / "island-display.json", R"({"version":1,"hoverDelayMs":200})");
    const auto item = Json::parse(text::Utf8(to.State())).at("items").at(0);
    Require(item.at("count") == 1, "task count");
    const auto &details = item.at("details");
    Require(details.at("wallpapers").at(0).at("volume") == 42 && details.dump().find("work") == std::string::npos &&
            details.dump().find("assets/") == std::string::npos, "display metadata without tasks or asset paths");
    const auto &components = details.at("components");
    Require(std::any_of(components.begin(), components.end(), [](const Json &row) {
        return row.at("kind") == "today" && row.at("index") == 1 && row.at("x") == 213 && row.at("locked") == true;
    }), "instance geometry and parameters");
    {
        Json command{{"scope","desktop-templates"},{"version",1},{"action","customize"},{"id",id},
                     {"name","Edited layout"},{"apply",false},{"papers",Json::array()},
                     {"changes",Json::array({
                         {{"kind","today"},{"index",1},{"values",{{"locked",false},{"x",319},{"material","none"}}}},
                         {{"kind","clock"},{"index",0},{"values",{{"color",0x85a688},{"alpha",180},{"x",610}}}},
                         {{"kind","calendar"},{"index",0},{"values",{{"textColor","#ff7755"},{"x",201}}}}
                     })}};
        auto edit = [&] {
            auto response=to.Handle(text::Wide(command.dump()),nullptr);
            Require(response.has_value(),"customize reply");
            return Json::parse(text::Utf8(*response));
        };
        auto saved=edit();
        Require(saved.at("items").size()==2 && !saved.at("createdId").empty() && to.pending.empty(),
                "customization saves a copy without applying it");
        Require(!fs::exists(b / extra) && Json::parse(Read(b / tasks))==Json::parse(previous),"preview keeps live files");
        auto edited=saved.at("createdId").get<std::string>();
        const auto savedPackage=root / "saved-edit.zip";
        to.Export(edited,savedPackage);
        shell::DesktopTemplates isolated(Options(root / "saved"));
        isolated.Apply(isolated.Import(savedPackage));
        const auto updated=Json::parse(Read(root / "saved" / extra));
        Require(updated.at("x")==319 && updated.at("locked")==false && updated.at("material")=="none",
                "edited second instance restored");
        const auto time=Json::parse(Read(root / "saved/clock.json")).at("clock");
        const auto face=time.at("profiles").at(time.at("style").get<std::string>());
        Require(face.at("color")==0x85a688 && face.at("alpha")==180 && face.at("x")==610 &&
                face.at("customColor")==true,"clock profile edit");
        const auto cal=Json::parse(Read(root / "saved/calendar.json"));
        Require(cal.at("profiles").at(cal.at("theme").get<std::string>()).at("textColor")=="#ff7755",
                "calendar profile edit");
        Require(Json::parse(Read(root / "saved" / tasks))==Json::parse(todo),"preserve template tasks");
        command["changes"][0]["values"]["path"]="invalid";
        Require(edit().at("items").size()==2,"reject unknown properties");
        command["changes"][0]["values"]={{"x",32768}};
        Require(edit().at("items").size()==2,"reject out-of-bounds coordinates");
        command["changes"][0]["values"]={{"enabled",true}};
        command["changes"][0]["kind"]="todo";
        Require(edit().at("items").size()==2,"reject edits to private todo data");
    }
    to.Apply(id);
    Require(Json::parse(Read(b / "clock.json")) == Json::parse(Read(a / "clock.json")), "clock profiles");
    Require(Json::parse(Read(b / "calendar.json")) == Json::parse(Read(a / "calendar.json")), "calendar profiles");
    Require(Json::parse(Read(b / "island.json.tools-settings")) == Json::parse(Read(a / "island.json.tools-settings")),
            "tool preferences");
    Require(Json::parse(Read(b / tasks)) == Json::parse(todo), "tasks, subtasks, recurrence and reminder");
    Require(Json::parse(Read(b / extra)) == Json::parse(widget) && !fs::exists(b / "today.json.instance-2.json"),
            "reconcile widget instances");
    Require(Json::parse(Read(b / "island-display.json")).at("hoverDelayMs") == 500, "island settings");
    auto photo = Json::parse(Read(b / "moments.json.media")).at("items").at(0).get<std::string>();
    Require(Read(fs::u8path(photo)) == "test-media", "asset restored without original");
    to.Apply("undo");
    Require(Json::parse(Read(b / tasks)) == Json::parse(previous) && !fs::exists(b / extra) &&
                fs::exists(b / "today.json.instance-2.json"),
            "undo restores previous state");
    Require(Json::parse(text::Utf8(to.State())).at("undo") == false, "undo is consumed");
    to.Apply(to.Import(layout));
    Require(Json::parse(Read(b / tasks)) == Json::parse(previous), "layout preserves tasks");
    to.Apply(id);
    to.Apply(id);
    wallpaper::Library restored(target.wallpaperOptions.root);
    Require(restored.Load().ok && restored.Items().size() == 1, "repeated apply reuses wallpaper");
    Require(Json::parse(Read(b / tasks)).at("tasks").size() == 1, "no duplicate tasks");
    from.Export(empty, package);
    const auto emptyId = to.Import(package);
    const auto undo = b / "DesktopTemplates/undo.zip";
    const auto priorBackup = Read(undo);
    auto locked = CreateFileW((b / tasks).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    Require(locked != INVALID_HANDLE_VALUE, "lock target to simulate failed write");
    bool rolledBack = false;
    try {
        to.Apply(emptyId);
    } catch (const std::exception &) {
        rolledBack = true;
    }
    CloseHandle(locked);
    Require(rolledBack && Read(undo) == priorBackup &&
                Json::parse(Read(b / "clock.json")) == Json::parse(Read(a / "clock.json")),
            "partial switch rolls back and retains the previous undo");
    to.Apply(emptyId);
    Require(Json::parse(Read(b / tasks)).at("tasks").empty(), "explicit empty task list");
    to.Apply("undo");
    Require(Json::parse(Read(b / tasks)) == Json::parse(todo), "undo empty task list");
    auto corrupt = Read(layout);
    const auto assetOffset = corrupt.find("test-media");
    Require(assetOffset != std::string::npos, "stored ZIP media");
    corrupt[assetOffset] ^= 1;
    Write(package, corrupt);
    bool failed = false;
    try {
        to.Import(package);
    } catch (const std::exception &) {
        failed = true;
    }
    Require(failed && Json::parse(Read(b / tasks)) == Json::parse(todo), "corrupt media rejected");
    std::cout << "Desktop template round trip passed\n";
}

std::string PublishDesktop(const shell::DesktopApplicationOptions &options, const fs::path &ui) {
    const auto home = fs::u8path(options.applicationSettings.dataDirectory);
    wallpaper::Library library(options.wallpaperOptions.root);
    Require(library.Load().ok, "load store test library");
    auto image = library.ImportLocal((ui / "assets/store/dusk.jpg").u8string());
    Require(image.ok, "import test wallpaper");
    std::string primary = "1";
    for (const auto &display : platform::windows::EnumerateMpvDisplays())
        if (display.primary)
            primary = std::to_string(display.id);
    Write(home / "wallpapers/preferences.json",
          Json{{"version", 1}, {"pauseFullscreen", true}, {"displays", Json::array({
              {{"display", primary}, {"wallpaperId", image.id}, {"volume", 0}, {"paused", false}, {"fit", "cover"}}})}}.dump());
    Write(home / "today.json",
          R"({"version":1,"enabled":true,"locked":false,"placed":true,"x":84,"y":124,"width":400,"height":190,"material":"acrylic"})");
    shell::DesktopTemplates shop(options);
    auto source = shop.Save("Local desktop", false);
    const Json cmd = {{"scope", "desktop-templates"}, {"version", 1}, {"action", "publish"}, {"source", source},
                      {"name", "Desktop A"}, {"author", "Test"}, {"intro", "Local test"}, {"price", 12}};
    const auto reply = shop.Handle(text::Wide(cmd.dump()), nullptr);
    Require(reply.has_value(), "publish reply");
    return Json::parse(text::Utf8(*reply)).at("published").at(0).at("id").get<std::string>();
}

void Store(const fs::path &root, const fs::path &ui) {
    auto source = Options(root / "store"), target = Options(root / "customer");
    shell::DesktopTemplates shop(source), customer(target);
    auto acquire = [&](const std::string &id) {
        auto cmd = Json{{"scope", "desktop-templates"}, {"version", 1}, {"action", "acquire"}, {"id", id}};
        auto response = shop.Handle(text::Wide(cmd.dump()), nullptr);
        Require(response.has_value(), "store reply");
        return Json::parse(text::Utf8(*response));
    };
    Require(Json::parse(Read(ui / "assets/store/catalog.json")) == Json::array(), "no desktop samples staged");
    Require(acquire("99c01e3d-e98a-49da-b3ca-1c0065968001").at("items").empty(), "retired sample unavailable");
    const auto id = PublishDesktop(source, ui);
    auto reply = acquire(id);
    Require(reply.at("items").size() == 2 && acquire(id).at("items").size() == 2, "no duplicate acquisition");
    const auto &details = reply.at("items").at(0).at("details");
    Require(details.at("wallpapers").at(0).at("thumbnail").is_string(), "store JPEG thumbnail");
    {
        wallpaper::Library images(source.wallpaperOptions.root);
        Require(images.Load().ok,"load replacement wallpaper library");
        const auto replacement=images.ImportLocal((ui / "assets/store/mist.jpg").u8string());
        Require(replacement.ok,"import new wallpaper");
        const Json edit={{"scope","desktop-templates"},{"version",1},{"action","customize"},{"id",id},
                         {"name","New wallpaper"},{"apply",true},{"changes",Json::array()},
                         {"papers",Json::array({{{"display",details.at("wallpapers").at(0).at("display")},
                             {"fit","contain"},{"id",replacement.id}}})}};
        auto response=shop.Handle(text::Wide(edit.dump()),nullptr);
        Require(response && response->empty() && !shop.pending.empty() && shop.pending!=id,"apply edited copy");
        const auto updated=Json::parse(text::Utf8(shop.State())).at("items");
        bool found=false;
        for(const auto &saved:updated)if(saved.at("id")==shop.pending){
            const auto &paper=saved.at("details").at("wallpapers").at(0);
            found=paper.at("id")==replacement.id && paper.at("fit")=="contain";
        }
        Require(found,"new wallpaper and fit saved in copy");
        shop.pending.clear();
    }
    auto package = root / "published.zip";
    shop.Export(id, package);
    auto home = root / "customer";
    auto tasks = home / "todo-data/local/todo-data.json";
    Write(tasks, "private tasks");
    customer.Apply(customer.Import(package));
    Require(Json::parse(Read(home / "today.json")).at("material") == "acrylic", "apply published desktop");
    Require(Read(tasks) == "private tasks", "preserve personal data");
    customer.Apply("undo");
    Require(!fs::exists(home / "today.json") && Read(tasks) == "private tasks", "undo store template");
    Require(Json::parse(text::Utf8(shell::DesktopTemplates(source).State())).at("items").size() == 3,
            "original, acquired and customized templates persist after restart");
    std::cout << "Store purchase, export, import, apply and undo passed\n";
}

void Widgets(const fs::path &home, const fs::path &ui) {
    const auto options = Options(home);
    const auto catalog = Json::parse(Read(ui / "assets/store/widgets.json"));
    Require(catalog.size() == 6, "widget catalog staged");
    Write(home / "wallpapers/preferences.json", "untouched");
    Write(home / "island.json", "untouched");
    settings::SettingsSnapshot clock;
    clock.clock.Active().x = 125;
    std::string original;
    Require(settings::JsonSettingsCodec{}.Encode(clock, original), "original clock");
    Write(home / "clock.json", original);
    size_t count = 0;
    for (const auto &p : catalog) {
        shell::DesktopTemplates shop(options);
        const auto kind = p.at("kind").get<std::string>();
        auto cmd = Json{{"scope", "desktop-templates"},
                        {"version", 1},
                        {"action", "widget-save"},
                        {"id", p.at("id")},
                        {"options", p.at("options")}};
        auto send = [&] { return Json::parse(text::Utf8(shop.Handle(text::Wide(cmd.dump()), nullptr).value())); };
        cmd["options"]["locked"] = true;
        cmd["options"][kind == "spectrum" ? "barGap" : "size"] = -2;
        Require(send().at("widgets").size() == count, "reject invalid slider value");
        cmd["options"][kind == "spectrum" ? "barGap" : "size"] = kind == "spectrum" ? 8 : 250;
        auto state = send();
        if (state.at("widgets").size() != ++count)
            throw std::runtime_error(state.dump());
        Require(state.at("items").empty() && Read(home / "clock.json") == original,
                "separate ownership, no auto-apply");
        Require(send().at("widgets").size() == count, "save again without duplicates");
        cmd.erase("options");
        cmd["action"] = "widget-apply";
        auto response = shop.Handle(text::Wide(cmd.dump()), nullptr);
        Require(response && response->empty() && !shop.pending.empty(), "widget apply command");
        shop.Apply(shop.pending);
        const auto path = home / (kind + ".json");
        const auto config = Json::parse(Read(path));
        const auto style = p.at("style").get<std::string>();
        if (kind == "spectrum") {
            Require(config.at("style") == style && config.at(style).at("barGap") == 8 &&
                        config.at("window").at("locked") == true,
                    "spectrum controls");
        } else {
            const auto &base = kind == "clock" ? config.at("clock") : config;
            const auto &profile = base.at("profiles").at(style);
            Require(base.at("enabled") == true && profile.at("width") == 250 && profile.at("height") == 250,
                    "widget size");
            if (kind == "clock")
                Require(profile.at("x") == 125 && profile.at("locked") == true, "keep position and apply lock");
            else
                Require(base.at("locked") == true && profile.at("highlightColor") == p.at("options").at("highlight"),
                        "calendar colors");
        }
        auto after = Json::parse(text::Utf8(shell::DesktopTemplates(options).State()));
        Require(after.at("widgetUndo") == true && after.at("widgets").size() == count, "persist acquired widgets");
        shop.Apply("undo");
        Require(Json::parse(Read(home / "clock.json")) == Json::parse(original) &&
                    !fs::exists(home / "calendar.json") && !fs::exists(home / "spectrum.json"),
                "widget undo");
        Require(Read(home / "wallpapers/preferences.json") == "untouched" && Read(home / "island.json") == "untouched",
                "widget isolation");
        Write(home / "clock.json", original);
    }
    std::cout << "Widget options, acquisition, apply and undo passed\n";
}

// Exercise the actual package handler from the browser test without starting
// Windows services, showing file dialogs or accessing the installed profile.
void EditorFixture(const fs::path &root, const fs::path &ui) {
    auto options = Options(root);
    options.organizerPreferencesPath = (root / "organizer.json").u8string();
    options.desktopIconsPreferencesPath = (root / "icons.json").u8string();
    std::string encoded;
    auto collections = organizer::Defaults();
    Require(organizer::Encode(collections, encoded), "write organizer");
    Write(root / "organizer.json", encoded);
    Write(root / "icons.json",
          R"({"version":1,"enabled":true,"enableAutoHide":true,"autoHideDelay":5,"showIconsOnAnyInput":true,"manuallyHidden":false})");
    Write(root / "island.json",
          R"({"version":1,"enabled":true,"locked":false,"placed":false,"x":0,"y":0,"width":260,"height":48,"material":"none"})");
    Write(root / "island-display.json",
          R"({"version":1,"expandedLayout":1,"hoverDelayMs":300,"screen":-1,"shape":"capsule","size":"standard","material":"none","hoverExpand":true,"autoHide":true})");
    settings::SettingsSnapshot time;
    time.clock.enabled = true;
    time.clock.Active().x = 640;
    Require(settings::JsonSettingsCodec{}.Encode(time, encoded), "write clock");
    Write(root / "clock.json", encoded);
    calendar::Preferences calendar;
    calendar.enabled = true;
    calendar.Active()->hasPosition = true;
    calendar.Active()->x = 100;
    calendar.Active()->y = 420;
    Require(calendar::CalendarPreferencesCodec{}.Encode(calendar, encoded), "write calendar");
    Write(root / "calendar.json", encoded);
    PublishDesktop(options, ui);
    shell::DesktopTemplates shop(options);
    const std::set<std::string> actions{"list", "acquire", "customize", "publish", "widget-save", "widget-apply"};
    std::string command;
    while (std::getline(std::cin, command)) {
        const auto cmd = Json::parse(command);
        Require(actions.count(cmd.at("action").get<std::string>()) != 0, "unexpected test command");
        auto reply = shop.Handle(text::Wide(command), nullptr);
        Require(reply.has_value(), "template reply");
        if (!shop.pending.empty()) {
            const auto id = shop.pending;
            shop.pending.clear();
            const auto notice = shop.Apply(id);
            reply = shop.State(notice, true, id.rfind("widget:", 0) == 0 ? "" : id);
        }
        std::cout << text::Utf8(*reply) << std::endl;
    }
}

shell::DesktopApplication *running = nullptr;
bool done = false;
ULONGLONG deadline;
void CALLBACK Tick(HWND, UINT, UINT_PTR, DWORD) {
    if (running && (done || GetTickCount64() > deadline))
        running->Exit();
}
void WebView(const fs::path &root, const fs::path &ui, bool widgets = false) {
    auto options = Options(root);
    if (!widgets)
        PublishDesktop(options, ui);
    options.readyScript = LR"JS((()=>{
        let step=0, purchased=false, product;
        const timer=setInterval(()=>{
            const query=selector=>document.querySelector(selector);
            if(!purchased && !query('[data-template-action="undo"]')) {
                if(query('[data-buy="library"]')) {purchased=true;query('[data-buy="library"]').click();return;}
                if(query('[data-buy="acquire"]')) {query('[data-buy="acquire"]').click();return;}
                if(query('[data-buy="confirm"]')) {query('[data-buy="confirm"]').click();return;}
                if(query('.store-card .paid')) {
                    const card=query('.store-card .paid').closest('button');
                    product=card.dataset.product;card.click();return;
                }
                if(!query('.template-store'))query('[data-view="store"]')?.click();
                return;
            }
            if(!query('[data-template-panel]')){query('[data-view="wallpaperLocal"]')?.click();return;}
            if(query('[data-template-panel][aria-busy]'))return;
            if(query('[data-template-action="undo"]')){
                clearInterval(timer);
                window.chrome.webview.postMessage({version:1,scope:"desktop-templates",action:"list"});
            }else if(query('.template-detail .kd-node') && query('.template-detail [data-stage] img') &&
                     query('.template-detail [data-param="x"]')){
                clearInterval(timer);
                const x=query('.template-detail [data-param="x"]');
                x.value='124';x.dispatchEvent(new Event('input',{bubbles:true}));
                query('.template-detail [data-template-action="apply"]').click();
                query('.kd-save-form [name="name"]').value='Adjusted desktop';
                query('.kd-save-form [type="submit"]').click();
            }else if(document.querySelectorAll('[data-template-action="details"]').length===3){
                query('[data-template-id="'+product+'"]').click();
            }else if(!step++){
                query('[data-template-action="save"]').click();
                query('.template-dialog input[name="title"]').value='Template A';
                query('.template-dialog button[type="submit"]').click();
            }
        },150);
    })();)JS";
    if (widgets)
        options.readyScript = LR"JS((()=>{
        const timer=setInterval(()=>{
            const q=selector=>document.querySelector(selector);
            if(q('.widget-undo') && q('#shop-widgets[aria-selected=true]') && q('.store-card .owned')) {
                clearInterval(timer);
                window.chrome.webview.postMessage({version:1,scope:"desktop-templates",action:"list"});
            } else if(q('[data-buy="apply"]')) {
                clearInterval(timer); q('[data-buy="apply"]').click();
            } else if(q('[data-buy="acquire"]:enabled')) {
                const size=q('[data-option="size"]');size.value='255';size.dispatchEvent(new Event('input',{bubbles:true}));
                q('[data-buy="acquire"]').click();
            } else if(!q('dialog[open]') && q('.store-card .widget-preview')) q('.store-card').click();
            else if(q('#shop-widgets[aria-selected=false]')) q('#shop-widgets').click();
            else if(!q('.template-store'))q('[data-view=store]')?.click();
        },150);
    })();)JS";
    bool applied = false;
    options.onMessage = [&](const std::wstring &message) {
        if (message.find(L"\"desktop-templates\"") == message.npos)
            return;
        const auto m = Json::parse(text::Utf8(message));
        std::cout << "templates: " << m.at("notice") << std::endl;
        if (m.at("reopen") == true)
            applied = widgets ? m.at("widgetUndo") == true && m.at("widgets").size() == 1 &&
                                    m.at("widgets").at(0).at("options").at("size") == 255
                              : m.at("undo") == true && m.at("items").size() == 4 &&
                                    Json::parse(Read(root / "today.json")).at("x") == 124;
        else if (applied && m.at("undo") == true)
            done = true;
    };
    shell::DesktopApplication app(GetModuleHandleW(nullptr), std::move(options));
    running = &app;
    deadline = GetTickCount64() + 30000;
    auto timer = SetTimer(nullptr, 0, 80, Tick);
    Require(timer != 0, "timer");
    int result = app.Run();
    KillTimer(nullptr, timer);
    running = nullptr;
    Require(result == 0 && done, "WebView save, apply and reopen");
}
} // namespace
int main(int argc, char **argv) {
    try {
        wchar_t path[32768]{};
        GetModuleFileNameW(nullptr, path, 32768);
        auto root = fs::path(path).parent_path() / "verification" / "templates" /
                    (std::to_string(GetCurrentProcessId()) + "-" + std::to_string(GetTickCount64()));
        fs::create_directories(root);
        if (argc == 2 && std::string(argv[1]) == "--editor-fixture")
            EditorFixture(root, fs::path(path).parent_path() / "ui");
        else if (argc == 2 && std::string(argv[1]) == "--webview")
            WebView(root, fs::path(path).parent_path() / "ui");
        else if (argc == 2 && std::string(argv[1]) == "--widget-webview")
            WebView(root, fs::path(path).parent_path() / "ui", true);
        else if (argc == 3 && std::string(argv[1]) == "--import") {
            auto options = Options(root);
            shell::DesktopTemplates library(options);
            auto id = library.Import(fs::absolute(fs::u8path(argv[2])));
            std::cout << library.Apply(id) << std::endl;
        } else {
            RoundTrip(root);
            Store(root, fs::path(path).parent_path() / "ui");
            Widgets(root / "widget-test", fs::path(path).parent_path() / "ui");
        }
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
