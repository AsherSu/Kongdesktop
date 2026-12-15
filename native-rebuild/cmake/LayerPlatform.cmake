# Windows platform layer: windows, runtimes, rendering. No apps/ sources.
# Statements keep their original relative order; a library sits in the highest
# layer any of its sources belong to.

add_library(kongdesktop-wallpaper-static-image STATIC platform/windows/wallpaper/static_image.cpp)
target_include_directories(kongdesktop-wallpaper-static-image PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(kongdesktop-wallpaper-static-image PUBLIC cxx_std_17)
target_compile_definitions(kongdesktop-wallpaper-static-image PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(kongdesktop-wallpaper-static-image PRIVATE gdi32 windowscodecs ole32 uuid)
kongdesktop_enable_native_warnings(kongdesktop-wallpaper-static-image)

add_library(kongdesktop-platform-windows STATIC
  platform/windows/win32_window_backend.cpp
  platform/windows/d3d11_glass_backend.cpp
  platform/windows/webview2_runtime.cpp
  platform/windows/display_monitors.cpp
  platform/windows/mpv_process_controller.cpp
  platform/windows/diagnostics/runtime_log.cpp
  platform/windows/wallpaper/media_server.cpp
  platform/windows/wallpaper/system_wallpaper.cpp
  platform/windows/native_home_window.cpp
  platform/windows/local_settings_file_store.cpp
  platform/windows/todo/windows_local_time.cpp
)
target_include_directories(kongdesktop-platform-windows PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(kongdesktop-platform-windows PUBLIC cxx_std_17)
target_compile_definitions(kongdesktop-platform-windows PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-platform-windows PRIVATE kongdesktop-core kongdesktop-widget-ui kongdesktop-wallpaper-static-image user32 gdi32 d3d11 dxgi dcomp uuid ws2_32 bcrypt dwmapi windowscodecs ole32 advapi32 dbghelp)
kongdesktop_enable_native_warnings(kongdesktop-platform-windows)

# mpv C plugin: reads protected wallpapers over a named pipe (kongdesktop:// URLs).
# mpv fills its API function pointers when loading it; nothing links to mpv.
add_library(kongdesktop-mpv-stream SHARED platform/windows/wallpaper/kongdesktop_mpv_stream.cpp)
set_target_properties(kongdesktop-mpv-stream PROPERTIES PREFIX "" OUTPUT_NAME "kongdesktop-mpv-stream"
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}" MSVC_RUNTIME_LIBRARY "MultiThreaded")
target_include_directories(kongdesktop-mpv-stream PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/vendor/mpv-include)
target_compile_definitions(kongdesktop-mpv-stream PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
add_dependencies(kongdesktop-platform-windows kongdesktop-mpv-stream)

add_library(kongdesktop-desktop-icons-windows STATIC
  platform/windows/desktop_icons/desktop_icons_port.cpp
  platform/windows/desktop_icons/desktop_icons_runtime.cpp
)
target_include_directories(kongdesktop-desktop-icons-windows PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-desktop-icons-windows PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-desktop-icons-windows PUBLIC kongdesktop-core PRIVATE user32 shell32 oleacc oleaut32 ole32 uuid)
kongdesktop_enable_native_warnings(kongdesktop-desktop-icons-windows)

add_library(kongdesktop-music-host-audio STATIC platform/windows/music_audio_engine.cpp platform/windows/music_http_stream.cpp platform/windows/music_http_flac_decoder.cpp)
target_include_directories(kongdesktop-music-host-audio PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-music-host-audio PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(kongdesktop-music-host-audio PUBLIC kongdesktop-core PRIVATE winmm mfplat mfreadwrite mfuuid ole32 winhttp)
kongdesktop_enable_native_warnings(kongdesktop-music-host-audio)

add_library(kongdesktop-music-host-client STATIC platform/windows/music_host_client.cpp)
target_include_directories(kongdesktop-music-host-client PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-music-host-client PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(kongdesktop-music-host-client PUBLIC kongdesktop-core PRIVATE advapi32)
kongdesktop_enable_native_warnings(kongdesktop-music-host-client)

add_library(kongdesktop-music-local STATIC platform/windows/music_local_files.cpp platform/windows/music_local_lyrics.cpp)
target_include_directories(kongdesktop-music-local PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-music-local PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(kongdesktop-music-local PUBLIC kongdesktop-core PRIVATE ole32 shell32 uuid)
kongdesktop_enable_native_warnings(kongdesktop-music-local)

add_library(kongdesktop-installer-shutdown STATIC platform/windows/installer_shutdown.cpp)
target_include_directories(kongdesktop-installer-shutdown PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(kongdesktop-installer-shutdown PUBLIC cxx_std_17)
target_compile_definitions(kongdesktop-installer-shutdown PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-installer-shutdown PRIVATE user32)
kongdesktop_enable_native_warnings(kongdesktop-installer-shutdown)

add_library(kongdesktop-weather-runtime STATIC
  platform/windows/weather/weather_backend.cpp
  platform/windows/weather/weather_worker.cpp
  platform/windows/weather/weather_http.cpp
  platform/windows/weather/weather_timezone.cpp
)
target_include_directories(kongdesktop-weather-runtime PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-weather-runtime PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-weather-runtime PUBLIC kongdesktop-core PRIVATE winhttp runtimeobject)
kongdesktop_enable_native_warnings(kongdesktop-weather-runtime)

add_library(kongdesktop-performance-runtime STATIC
  platform/windows/performance/performance_sampler.cpp
  platform/windows/performance/performance_monitor.cpp
)
target_include_directories(kongdesktop-performance-runtime PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-performance-runtime PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-performance-runtime PUBLIC kongdesktop-core PRIVATE pdh iphlpapi)
kongdesktop_enable_native_warnings(kongdesktop-performance-runtime)

add_library(kongdesktop-spectrum-runtime STATIC platform/windows/spectrum/spectrum_capture.cpp)
target_include_directories(kongdesktop-spectrum-runtime PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-spectrum-runtime PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-spectrum-runtime PUBLIC kongdesktop-core PRIVATE ole32)
kongdesktop_enable_native_warnings(kongdesktop-spectrum-runtime)

add_library(kongdesktop-window-surface STATIC platform/windows/rounded_window_surface.cpp)
target_include_directories(kongdesktop-window-surface PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-window-surface PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(kongdesktop-window-surface PRIVATE dwmapi comctl32 user32 gdi32)
kongdesktop_enable_native_warnings(kongdesktop-window-surface)

add_library(kongdesktop-widget-ui STATIC
  platform/windows/material/acrylic_background.cpp
  platform/windows/widget_ui/widget_canvas.cpp
  platform/windows/widget_ui/icon_art.cpp
  platform/windows/widget_ui/direct_write_text.cpp
  platform/windows/widget_ui/direct_write_edit.cpp
  platform/windows/widget_ui/direct_write_tooltip.cpp
  platform/windows/widget_ui/KongdesktopWidgetMenu.cpp
  platform/windows/widget_ui/KongdesktopWidgetColorPicker.cpp
  platform/windows/widget_ui/KongdesktopWidgetPositionEditor.cpp
)
target_include_directories(kongdesktop-widget-ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-widget-ui PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-widget-ui PRIVATE kongdesktop-window-surface kongdesktop-wallpaper-static-image gdiplus dwmapi user32 gdi32 comctl32 uxtheme d2d1 dwrite windowscodecs ole32 uuid imm32 msimg32 shell32)
kongdesktop_enable_native_warnings(kongdesktop-widget-ui)

add_library(kongdesktop-native-clock STATIC
  platform/windows/clock/clock_renderer.cpp
  platform/windows/clock/native_clock_window.cpp
  platform/windows/clock_runtime.cpp
)
target_include_directories(kongdesktop-native-clock PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-native-clock PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-native-clock PUBLIC kongdesktop-widget-material PRIVATE kongdesktop-core kongdesktop-widget-ui d2d1 dwrite windowscodecs ole32 gdiplus user32 gdi32 uuid shell32)
kongdesktop_enable_native_warnings(kongdesktop-native-clock)
find_program(KONGDESKTOP_POWERSHELL NAMES pwsh powershell REQUIRED)
file(GLOB_RECURSE KONGDESKTOP_MATERIAL_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/platform/windows/material/*")
list(FILTER KONGDESKTOP_MATERIAL_SOURCES EXCLUDE REGEX "/acrylic_background\\.(cpp|h)$")
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/KongdesktopGlass.dll" "${CMAKE_BINARY_DIR}/KongdesktopGlass.NOTICE"
  BYPRODUCTS "${CMAKE_BINARY_DIR}/material-shader-bytecode.h"
  COMMAND "${KONGDESKTOP_POWERSHELL}" -NoProfile -ExecutionPolicy Bypass -File
    "${CMAKE_CURRENT_SOURCE_DIR}/platform/windows/material/build-material.ps1" -OutputDirectory "${CMAKE_BINARY_DIR}"
  DEPENDS ${KONGDESKTOP_MATERIAL_SOURCES}
  VERBATIM)
add_custom_target(kongdesktop-material-dll ALL DEPENDS "${CMAKE_BINARY_DIR}/KongdesktopGlass.dll" "${CMAKE_BINARY_DIR}/KongdesktopGlass.NOTICE")

add_library(kongdesktop-widget-material STATIC platform/windows/material/widget_material_runtime.cpp)
target_include_directories(kongdesktop-widget-material PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-widget-material PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
kongdesktop_enable_native_warnings(kongdesktop-widget-material)

add_library(kongdesktop-widget-window STATIC platform/windows/widget_ui/native_widget_window.cpp)
target_include_directories(kongdesktop-widget-window PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-widget-window PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-widget-window PUBLIC kongdesktop-core kongdesktop-widget-ui kongdesktop-widget-material PRIVATE user32 gdi32 shell32 shcore)
kongdesktop_enable_native_warnings(kongdesktop-widget-window)

add_library(kongdesktop-music-desktop-controls STATIC platform/windows/music_desktop_controls.cpp)
target_include_directories(kongdesktop-music-desktop-controls PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-music-desktop-controls PRIVATE
  UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-music-desktop-controls PUBLIC kongdesktop-widget-window
  PRIVATE kongdesktop-music-library kongdesktop-music-accounts runtimeobject shcore crypt32 windowscodecs ole32 uuid comctl32)
kongdesktop_enable_native_warnings(kongdesktop-music-desktop-controls)

add_library(kongdesktop-performance-view STATIC platform/windows/performance/performance_view.cpp)

add_library(kongdesktop-pomodoro-view STATIC platform/windows/pomodoro/pomodoro_view.cpp)
target_include_directories(kongdesktop-pomodoro-view PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-pomodoro-view PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(kongdesktop-pomodoro-view PUBLIC kongdesktop-widget-window kongdesktop-core)
kongdesktop_enable_native_warnings(kongdesktop-pomodoro-view)

add_library(kongdesktop-moments-player STATIC platform/windows/moments/moments_player.cpp)
target_include_directories(kongdesktop-moments-player PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-moments-player PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
# Media Foundation itself is loaded at run time (see the source); only its
# interface identifiers are linked.
target_link_libraries(kongdesktop-moments-player PUBLIC kongdesktop-widget-window PRIVATE mfuuid windowscodecs ole32)
kongdesktop_enable_native_warnings(kongdesktop-moments-player)

add_library(kongdesktop-countdown-view STATIC platform/windows/countdown/countdown_view.cpp)
target_include_directories(kongdesktop-countdown-view PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-countdown-view PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(kongdesktop-countdown-view PUBLIC kongdesktop-widget-window kongdesktop-core)
kongdesktop_enable_native_warnings(kongdesktop-countdown-view)

add_library(kongdesktop-spectrum-view STATIC platform/windows/spectrum/spectrum_view.cpp)
target_include_directories(kongdesktop-spectrum-view PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-spectrum-view PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(kongdesktop-spectrum-view PUBLIC kongdesktop-widget-ui kongdesktop-core)
kongdesktop_enable_native_warnings(kongdesktop-spectrum-view)

add_library(kongdesktop-weather-view STATIC platform/windows/weather/weather_view.cpp platform/windows/weather/weather_styles.cpp)
target_sources(kongdesktop-weather-view INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/platform/windows/weather/weather_assets.rc")
target_include_directories(kongdesktop-weather-view PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-weather-view PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(kongdesktop-weather-view PUBLIC kongdesktop-widget-ui kongdesktop-core)
kongdesktop_enable_native_warnings(kongdesktop-weather-view)

add_library(kongdesktop-almanac-view STATIC platform/windows/almanac/almanac_view.cpp)
target_include_directories(kongdesktop-almanac-view PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-almanac-view PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(kongdesktop-almanac-view PUBLIC kongdesktop-widget-window)
kongdesktop_enable_native_warnings(kongdesktop-almanac-view)
target_include_directories(kongdesktop-performance-view PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(kongdesktop-performance-view PUBLIC kongdesktop-widget-window kongdesktop-performance-runtime)
kongdesktop_enable_native_warnings(kongdesktop-performance-view)

add_library(kongdesktop-organizer-view STATIC platform/windows/organizer/organizer_view.cpp platform/windows/organizer/organizer_motion.cpp platform/windows/organizer/organizer_text.cpp platform/windows/organizer/organizer_icons.cpp platform/windows/organizer/organizer_icon_client.cpp platform/windows/organizer/organizer_drop_target.cpp platform/windows/organizer/shell_drag.cpp)
target_sources(kongdesktop-organizer-view PRIVATE platform/windows/organizer/desktop_application_open.cpp)
target_include_directories(kongdesktop-organizer-view PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-organizer-view PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-organizer-view PUBLIC kongdesktop-widget-ui kongdesktop-core PRIVATE kongdesktop-platform-windows normaliz shell32 windowscodecs ole32 oleaut32 advapi32 uuid)
kongdesktop_enable_native_warnings(kongdesktop-organizer-view)
add_dependencies(kongdesktop-organizer-view KongdesktopIconHost)

add_library(kongdesktop-native-calendar STATIC
  platform/windows/calendar/calendar_todo_editor.cpp
  platform/windows/calendar/calendar_todo_picker.cpp
  platform/windows/calendar/calendar_todo_draft.cpp
  platform/windows/calendar/calendar_todo_form_layout.cpp
  platform/windows/calendar/calendar_todo_ui.cpp
  platform/windows/calendar/native_calendar_todos.cpp
  platform/windows/calendar/calendar_todo_view.cpp
  platform/windows/calendar/calendar_layout.cpp
  platform/windows/calendar/calendar_snap.cpp
  platform/windows/calendar/calendar_renderer.cpp
  platform/windows/calendar/calendar_month_picker.cpp
  platform/windows/calendar/native_calendar_window.cpp
  platform/windows/calendar/todo_sheet_window.cpp
  platform/windows/calendar_runtime.cpp
)
target_include_directories(kongdesktop-native-calendar PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(kongdesktop-native-calendar SYSTEM PRIVATE "${KONGDESKTOP_WEBVIEW2_PACKAGE}/build/native/include")
target_compile_definitions(kongdesktop-native-calendar PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-native-calendar PUBLIC kongdesktop-core PRIVATE kongdesktop-widget-ui kongdesktop-widget-material kongdesktop-window-surface d2d1 dwrite windowscodecs ole32 gdiplus user32 gdi32 uuid comctl32 imm32 shcore dwmapi shell32)
kongdesktop_enable_native_warnings(kongdesktop-native-calendar)

add_library(kongdesktop-ui-integrity STATIC platform/windows/ui_integrity.cpp)
# Track changes even if Ninja cannot parse localized MSVC /showIncludes output.
set_property(SOURCE platform/windows/ui_integrity.cpp APPEND PROPERTY OBJECT_DEPENDS
  "${CMAKE_BINARY_DIR}/generated/ui_integrity_manifest.h")
target_include_directories(kongdesktop-ui-integrity PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} PRIVATE "${CMAKE_BINARY_DIR}/generated")
target_compile_definitions(kongdesktop-ui-integrity PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(kongdesktop-ui-integrity PRIVATE bcrypt)
kongdesktop_enable_native_warnings(kongdesktop-ui-integrity)

add_library(kongdesktop-page-window STATIC
  platform/windows/webview_page_window.cpp
  platform/windows/webview_process_memory.cpp
)
target_include_directories(kongdesktop-page-window PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(kongdesktop-page-window SYSTEM PRIVATE "${KONGDESKTOP_WEBVIEW2_PACKAGE}/build/native/include")
target_compile_definitions(kongdesktop-page-window PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_compile_definitions(kongdesktop-page-window PUBLIC _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-page-window PRIVATE kongdesktop-core kongdesktop-window-surface kongdesktop-widget-ui kongdesktop-ui-integrity kongdesktop-platform-windows user32 gdi32 ole32 shell32 uuid dwmapi psapi shcore)
kongdesktop_enable_native_warnings(kongdesktop-page-window)

add_library(kongdesktop-native-reminder STATIC
  platform/windows/reminder/reminder_attention.cpp
  platform/windows/reminder/reminder_presenter.cpp
  platform/windows/reminder/local_reminder_runtime.cpp
)
target_include_directories(kongdesktop-native-reminder PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-native-reminder PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-native-reminder PUBLIC kongdesktop-core PRIVATE kongdesktop-widget-ui gdiplus user32 gdi32 shell32)
kongdesktop_enable_native_warnings(kongdesktop-native-reminder)

add_subdirectory(platform/windows/taskbar)

# Whole-song decode for the 音符律动 melody analysis; runs in the shell, apart
# from the playback host.
add_library(kongdesktop-music-score-source STATIC platform/windows/music_score_source.cpp platform/windows/music_http_stream.cpp platform/windows/music_http_flac_decoder.cpp)
target_include_directories(kongdesktop-music-score-source PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-music-score-source PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(kongdesktop-music-score-source PUBLIC kongdesktop-core PRIVATE mfplat mfreadwrite mfuuid ole32 winhttp)
kongdesktop_enable_native_warnings(kongdesktop-music-score-source)
