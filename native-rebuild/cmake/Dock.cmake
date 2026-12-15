add_library(kongdesktop-dock-runtime STATIC
  platform/windows/dock/dock_sources.cpp
  platform/windows/dock/dock_desktop_layer.cpp
  platform/windows/dock/dock_window.cpp
  platform/windows/dock/launchpad_window.cpp)
target_include_directories(kongdesktop-dock-runtime PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-dock-runtime PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-dock-runtime PUBLIC kongdesktop-core kongdesktop-widget-ui kongdesktop-widget-material kongdesktop-organizer-view
  PRIVATE user32 gdi32 shell32 ole32 oleaut32 uuid dwmapi version comctl32 shcore)
kongdesktop_enable_native_warnings(kongdesktop-dock-runtime)
add_library(kongdesktop-dock-session STATIC apps/shell/dock_session.cpp)
target_include_directories(kongdesktop-dock-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-dock-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-dock-session PUBLIC kongdesktop-dock-runtime kongdesktop-platform-windows PRIVATE kongdesktop-minimize-animation-runtime gdiplus shell32 ole32 uuid iphlpapi imm32 windowscodecs)
kongdesktop_enable_native_warnings(kongdesktop-dock-session)

# Control center opened from the Dock's right end (native panel + system controls).
add_library(kongdesktop-control-center STATIC
  platform/windows/control_center/control_center_window.cpp
  platform/windows/control_center/system_controls.cpp
  platform/windows/control_center/network_controls.cpp)
target_include_directories(kongdesktop-control-center PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-control-center PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-control-center PRIVATE kongdesktop-core kongdesktop-window-surface kongdesktop-widget-ui kongdesktop-widget-material kongdesktop-native-calendar
  kongdesktop-platform-windows user32 ole32 oleaut32 shell32 dwmapi wlanapi dxva2 wbemuuid iphlpapi runtimeobject uuid)
kongdesktop_enable_native_warnings(kongdesktop-control-center)
target_link_libraries(kongdesktop-dock-session PRIVATE kongdesktop-control-center)
