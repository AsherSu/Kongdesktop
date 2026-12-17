add_library(kongdesktop-dynamic-island STATIC
  core/dynamic_island/island_model.cpp
  apps/shell/dynamic_island_session.cpp
  apps/shell/island_notification_preferences.cpp
  apps/shell/island_tools_preferences.cpp
  apps/shell/island_reminder_scheduler.cpp
  platform/windows/dynamic_island/notification_receiver.cpp
  platform/windows/dynamic_island/wechat_preview.cpp
  platform/windows/dynamic_island/remote_message_receiver.cpp
  platform/windows/dynamic_island/notification_icon.cpp
  platform/windows/dynamic_island/notification_audio.cpp
  platform/windows/dynamic_island/island_window.cpp
  platform/windows/dynamic_island/developer_monitor.cpp
  platform/windows/dynamic_island/island_tools_data.cpp
  platform/windows/dynamic_island/compact_widgets.cpp
  platform/windows/dynamic_island/island_preview.cpp
  platform/windows/dynamic_island/system_media_session.cpp
  platform/windows/dynamic_island/player_position.cpp)
set_property(SOURCE platform/windows/dynamic_island/island_assets.rc APPEND PROPERTY
  OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/platform/windows/dynamic_island/assets/kongdesktop-mark-white.png")
target_sources(kongdesktop-dynamic-island INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/platform/windows/dynamic_island/island_assets.rc")
target_include_directories(kongdesktop-dynamic-island PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(kongdesktop-dynamic-island PRIVATE ${CMAKE_BINARY_DIR})
add_dependencies(kongdesktop-dynamic-island kongdesktop-material-dll)
target_compile_definitions(kongdesktop-dynamic-island PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-dynamic-island PUBLIC kongdesktop-core kongdesktop-platform-windows kongdesktop-widget-ui kongdesktop-widget-material kongdesktop-native-calendar kongdesktop-performance-runtime kongdesktop-performance-view kongdesktop-organizer-view PRIVATE iphlpapi ws2_32 user32 gdi32 gdiplus windowscodecs crypt32 runtimeobject shell32 dwmapi ole32 oleaut32 uiautomationcore d3d11 winmm winhttp)
kongdesktop_enable_native_warnings(kongdesktop-dynamic-island)
