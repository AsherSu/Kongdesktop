# Sessions and feature modules that wire core and platform together (apps/shell).
# Statements keep their original relative order; a library sits in the highest
# layer any of its sources belong to.

add_library(kongdesktop-music-preferences STATIC
  core/music/music_preferences.cpp
  core/music/music_preferences_store.cpp
  core/ui/music_preferences_protocol.cpp
  apps/shell/music_preferences_session.cpp
)
target_include_directories(kongdesktop-music-preferences PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(kongdesktop-music-preferences PUBLIC cxx_std_17)
kongdesktop_enable_native_warnings(kongdesktop-music-preferences)

add_library(kongdesktop-desktop-icons-session STATIC apps/shell/desktop_icons_session.cpp)
target_include_directories(kongdesktop-desktop-icons-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-desktop-icons-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(kongdesktop-desktop-icons-session PUBLIC kongdesktop-desktop-icons-windows kongdesktop-platform-windows)
kongdesktop_enable_native_warnings(kongdesktop-desktop-icons-session)

add_library(kongdesktop-music-host-runtime STATIC apps/music-host/music_host_runtime.cpp)
target_include_directories(kongdesktop-music-host-runtime PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(kongdesktop-music-host-runtime PUBLIC cxx_std_17)
target_link_libraries(kongdesktop-music-host-runtime PUBLIC kongdesktop-core)
kongdesktop_enable_native_warnings(kongdesktop-music-host-runtime)

add_library(kongdesktop-music-library STATIC
  apps/shell/music_library_session.cpp
  apps/shell/music_library_worker.cpp
  platform/windows/music_metadata.cpp
)
target_include_directories(kongdesktop-music-library PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-music-library PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(kongdesktop-music-library PUBLIC kongdesktop-music-local PRIVATE kongdesktop-platform-windows ole32 shell32 windowscodecs uuid)
kongdesktop_enable_native_warnings(kongdesktop-music-library)

add_library(kongdesktop-music-accounts STATIC
  apps/shell/music_provider_account_session.cpp
  platform/windows/folia_music_runtime.cpp
  platform/windows/folia_runtime_download.cpp
  platform/windows/music_provider_http.cpp
  platform/windows/music_login_diagnosis.cpp
  platform/windows/music_provider_crypto.cpp
  platform/windows/music_provider_credentials.cpp
  platform/windows/music_providers/netease_account.cpp
  platform/windows/music_providers/netease_playback.cpp
  platform/windows/music_providers/qq_account.cpp
  platform/windows/music_providers/kugou_account.cpp
)
target_include_directories(kongdesktop-music-accounts PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(kongdesktop-music-accounts PUBLIC cxx_std_17)
target_compile_definitions(kongdesktop-music-accounts PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-music-accounts PRIVATE winhttp bcrypt crypt32 ws2_32 shell32 kongdesktop-music-host-client)
kongdesktop_enable_native_warnings(kongdesktop-music-accounts)

add_library(kongdesktop-music-online STATIC
  platform/windows/music_online_provider.cpp
  apps/shell/music_online_session.cpp
  apps/shell/external_lyrics.cpp
)
target_include_directories(kongdesktop-music-online PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(kongdesktop-music-online PUBLIC cxx_std_17)
target_compile_definitions(kongdesktop-music-online PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(kongdesktop-music-online PUBLIC kongdesktop-music-accounts kongdesktop-core)
kongdesktop_enable_native_warnings(kongdesktop-music-online)

add_library(kongdesktop-music-desktop-session STATIC apps/shell/music_desktop_session.cpp)
target_include_directories(kongdesktop-music-desktop-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-music-desktop-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(kongdesktop-music-desktop-session PUBLIC kongdesktop-music-desktop-controls kongdesktop-platform-windows)
kongdesktop_enable_native_warnings(kongdesktop-music-desktop-session)

add_library(kongdesktop-performance-session STATIC apps/shell/performance_session.cpp)

add_library(kongdesktop-pomodoro-session STATIC apps/shell/pomodoro_session.cpp)
target_include_directories(kongdesktop-pomodoro-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-pomodoro-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-pomodoro-session PUBLIC kongdesktop-pomodoro-view kongdesktop-platform-windows)
kongdesktop_enable_native_warnings(kongdesktop-pomodoro-session)

add_library(kongdesktop-moments-session STATIC apps/shell/moments_session.cpp)
target_include_directories(kongdesktop-moments-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-moments-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-moments-session PUBLIC kongdesktop-moments-player kongdesktop-platform-windows PRIVATE shell32 ole32)
kongdesktop_enable_native_warnings(kongdesktop-moments-session)

add_library(kongdesktop-countdown-session STATIC apps/shell/countdown_session.cpp)
target_include_directories(kongdesktop-countdown-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-countdown-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-countdown-session PUBLIC kongdesktop-countdown-view kongdesktop-platform-windows)
kongdesktop_enable_native_warnings(kongdesktop-countdown-session)

add_library(kongdesktop-weather-session STATIC apps/shell/weather_session.cpp platform/windows/weather/weather_tooltip.cpp)

add_library(kongdesktop-organizer-session STATIC apps/shell/organizer_session.cpp platform/windows/organizer/desktop_organizer_source.cpp)
target_include_directories(kongdesktop-organizer-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-organizer-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-organizer-session PUBLIC kongdesktop-organizer-view kongdesktop-widget-window kongdesktop-platform-windows PRIVATE shell32 ole32 uuid)
kongdesktop_enable_native_warnings(kongdesktop-organizer-session)
target_include_directories(kongdesktop-weather-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-weather-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-weather-session PUBLIC kongdesktop-weather-view kongdesktop-weather-runtime kongdesktop-widget-window kongdesktop-platform-windows PRIVATE comctl32 shell32 advapi32)
kongdesktop_enable_native_warnings(kongdesktop-weather-session)

add_library(kongdesktop-notes-session STATIC apps/shell/notes_session.cpp platform/windows/notes/notes_widget_view.cpp
  platform/windows/notes/notes_page_window.cpp)
target_include_directories(kongdesktop-notes-session SYSTEM PRIVATE "${KONGDESKTOP_WEBVIEW2_PACKAGE}/build/native/include")
target_include_directories(kongdesktop-notes-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-notes-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-notes-session PUBLIC kongdesktop-widget-window kongdesktop-platform-windows PRIVATE kongdesktop-widget-material kongdesktop-window-surface dwmapi shell32 ole32)
kongdesktop_enable_native_warnings(kongdesktop-notes-session)

add_library(kongdesktop-spectrum-session STATIC apps/shell/spectrum_session.cpp)
target_include_directories(kongdesktop-spectrum-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-spectrum-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-spectrum-session PUBLIC kongdesktop-spectrum-view kongdesktop-spectrum-runtime kongdesktop-widget-window kongdesktop-platform-windows PRIVATE gdiplus)
kongdesktop_enable_native_warnings(kongdesktop-spectrum-session)

add_library(kongdesktop-almanac-session STATIC apps/shell/almanac_session.cpp)
target_include_directories(kongdesktop-almanac-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-almanac-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-almanac-session PUBLIC kongdesktop-almanac-view kongdesktop-platform-windows)
kongdesktop_enable_native_warnings(kongdesktop-almanac-session)
target_include_directories(kongdesktop-performance-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-performance-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-performance-session PUBLIC kongdesktop-performance-view kongdesktop-platform-windows)
kongdesktop_enable_native_warnings(kongdesktop-performance-session)

add_library(kongdesktop-calendar-session STATIC apps/shell/calendar_session.cpp apps/shell/todo_session.cpp apps/shell/todo_board.cpp)
target_include_directories(kongdesktop-calendar-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-calendar-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(kongdesktop-calendar-session PUBLIC kongdesktop-native-calendar kongdesktop-platform-windows PRIVATE kongdesktop-widget-ui)
kongdesktop_enable_native_warnings(kongdesktop-calendar-session)

add_library(kongdesktop-taskbar-session STATIC apps/shell/taskbar_session.cpp)
target_include_directories(kongdesktop-taskbar-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-taskbar-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-taskbar-session PUBLIC kongdesktop-taskbar-windows)
kongdesktop_enable_native_warnings(kongdesktop-taskbar-session)

add_subdirectory(platform/windows/minimize_animation)

include(cmake/ApplicationSettings.cmake)

include(cmake/UpdateNotification.cmake)

include(cmake/Account.cmake)

include(cmake/Radial.cmake)

include(cmake/Dock.cmake)

include(cmake/DynamicIsland.cmake)

add_library(kongdesktop-material-permission-session STATIC apps/shell/material_capture_permission_session.cpp)
target_include_directories(kongdesktop-material-permission-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-material-permission-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(kongdesktop-material-permission-session PRIVATE kongdesktop-platform-windows runtimeobject user32)
kongdesktop_enable_native_warnings(kongdesktop-material-permission-session)

add_library(kongdesktop-today-todo-session STATIC apps/shell/today_todo_session.cpp platform/windows/today_todo/today_todo_view.cpp)
target_include_directories(kongdesktop-today-todo-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-today-todo-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-today-todo-session PUBLIC kongdesktop-native-calendar kongdesktop-widget-window kongdesktop-platform-windows)
kongdesktop_enable_native_warnings(kongdesktop-today-todo-session)

add_library(kongdesktop-desktop-application STATIC apps/shell/desktop_application.cpp apps/shell/glass_settings_session.cpp apps/shell/diagnostic_operations.cpp apps/shell/island_adapter.cpp apps/shell/music_session.cpp apps/shell/music_background_session.cpp platform/windows/application_tray.cpp
  platform/windows/shell_activation.cpp platform/windows/music_system_fonts.cpp apps/shell/music_font_asset_session.cpp)

add_library(kongdesktop-desktop-service-lifecycle STATIC apps/shell/desktop_service_lifecycle.cpp)
target_include_directories(kongdesktop-desktop-service-lifecycle PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(kongdesktop-desktop-service-lifecycle PUBLIC cxx_std_17)
kongdesktop_enable_native_warnings(kongdesktop-desktop-service-lifecycle)

add_library(kongdesktop-music-library-coordinator STATIC apps/shell/music_library_coordinator.cpp)
target_include_directories(kongdesktop-music-library-coordinator PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(kongdesktop-music-library-coordinator PUBLIC cxx_std_17)
kongdesktop_enable_native_warnings(kongdesktop-music-library-coordinator)

add_library(kongdesktop-wallpaper-diagnostics STATIC
  apps/shell/wallpaper_resource_monitor.cpp apps/shell/wallpaper_resource_history.cpp
  platform/windows/wallpaper_resource_sampler.cpp)
target_include_directories(kongdesktop-wallpaper-diagnostics PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-wallpaper-diagnostics PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-wallpaper-diagnostics PRIVATE pdh psapi)
kongdesktop_enable_native_warnings(kongdesktop-wallpaper-diagnostics)

add_library(kongdesktop-diagnostic-report STATIC
  apps/shell/diagnostic_report.cpp apps/shell/self_check.cpp apps/shell/resource_snapshot.cpp)
target_include_directories(kongdesktop-diagnostic-report PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-diagnostic-report PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-diagnostic-report PRIVATE kongdesktop-taskbar-windows kongdesktop-platform-windows kongdesktop-wallpaper-diagnostics
  psapi dxgi d3d11 bcrypt shcore wevtapi version shell32 ole32)
kongdesktop_enable_native_warnings(kongdesktop-diagnostic-report)

add_library(kongdesktop-diagnostic-job-session STATIC apps/shell/diagnostic_job_session.cpp)
target_include_directories(kongdesktop-diagnostic-job-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-diagnostic-job-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(kongdesktop-diagnostic-job-session PRIVATE kongdesktop-diagnostic-report user32)
kongdesktop_enable_native_warnings(kongdesktop-diagnostic-job-session)

add_library(kongdesktop-island-media-adapter STATIC apps/shell/island_media_adapter.cpp)
target_include_directories(kongdesktop-island-media-adapter PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-island-media-adapter PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_compile_features(kongdesktop-island-media-adapter PUBLIC cxx_std_17)
kongdesktop_enable_native_warnings(kongdesktop-island-media-adapter)

add_library(kongdesktop-wallpaper-session STATIC apps/shell/wallpaper_session.cpp platform/windows/wallpaper/download.cpp)
target_include_directories(kongdesktop-wallpaper-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-wallpaper-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-wallpaper-session PUBLIC kongdesktop-platform-windows kongdesktop-wallpaper-diagnostics PRIVATE ole32 shell32 wtsapi32 dwmapi winhttp bcrypt crypt32)
kongdesktop_enable_native_warnings(kongdesktop-wallpaper-session)
target_include_directories(kongdesktop-desktop-application PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_sources(kongdesktop-desktop-application PRIVATE apps/shell/desktop_templates.cpp apps/shell/template_zip.cpp)
# DesktopApplication embeds DesktopTemplates by value. Keep both object layouts
# in sync even if Ninja misses localized MSVC /showIncludes output.
set_property(SOURCE apps/shell/desktop_application.cpp apps/shell/desktop_templates.cpp
  APPEND PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/apps/shell/desktop_templates.h")
target_link_libraries(kongdesktop-desktop-application PRIVATE comdlg32 shcore)
target_compile_definitions(kongdesktop-desktop-application PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(kongdesktop-desktop-application PUBLIC kongdesktop-calendar-session kongdesktop-today-todo-session kongdesktop-performance-session kongdesktop-pomodoro-session kongdesktop-countdown-session kongdesktop-moments-session kongdesktop-spectrum-session kongdesktop-almanac-session kongdesktop-weather-session kongdesktop-organizer-session kongdesktop-desktop-icons-session kongdesktop-taskbar-session kongdesktop-minimize-animation-session kongdesktop-wallpaper-session kongdesktop-native-clock kongdesktop-page-window kongdesktop-native-reminder kongdesktop-application-settings-session kongdesktop-account-session kongdesktop-update-notification-session kongdesktop-music-host-client kongdesktop-music-local kongdesktop-music-preferences kongdesktop-music-accounts kongdesktop-music-score-source PRIVATE shell32 ole32 bcrypt)
kongdesktop_enable_native_warnings(kongdesktop-desktop-application)
target_link_libraries(kongdesktop-desktop-application PUBLIC kongdesktop-music-online)
target_link_libraries(kongdesktop-desktop-application PUBLIC kongdesktop-radial-session kongdesktop-dock-session)
target_link_libraries(kongdesktop-desktop-application PUBLIC kongdesktop-dynamic-island)
target_link_libraries(kongdesktop-desktop-application PRIVATE kongdesktop-material-permission-session)
target_link_libraries(kongdesktop-desktop-application PRIVATE kongdesktop-diagnostic-job-session kongdesktop-island-media-adapter)
target_link_libraries(kongdesktop-desktop-application PRIVATE kongdesktop-desktop-service-lifecycle)
target_link_libraries(kongdesktop-desktop-application PRIVATE kongdesktop-music-library-coordinator)
target_link_libraries(kongdesktop-desktop-application PUBLIC kongdesktop-music-library kongdesktop-music-desktop-session kongdesktop-notes-session)
