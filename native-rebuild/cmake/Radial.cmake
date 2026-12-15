add_library(kongdesktop-screenshot STATIC
  platform/windows/screenshot/screenshot_image.cpp
  platform/windows/screenshot/screenshot_render.cpp
  platform/windows/screenshot/screenshot_editor.cpp)
target_include_directories(kongdesktop-screenshot PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-screenshot PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-screenshot PUBLIC user32 gdi32 gdiplus comdlg32 comctl32 ole32 dwmapi PRIVATE kongdesktop-widget-ui)
kongdesktop_enable_native_warnings(kongdesktop-screenshot)
add_library(kongdesktop-radial-runtime STATIC
  platform/windows/radial/radial_shortcut.cpp
  platform/windows/radial/radial_window.cpp)
target_include_directories(kongdesktop-radial-runtime PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-radial-runtime PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-radial-runtime PUBLIC kongdesktop-core kongdesktop-widget-ui kongdesktop-widget-material PRIVATE user32 gdi32 gdiplus)
kongdesktop_enable_native_warnings(kongdesktop-radial-runtime)
add_library(kongdesktop-radial-session STATIC apps/shell/radial_session.cpp)
target_include_directories(kongdesktop-radial-session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(kongdesktop-radial-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-radial-session PUBLIC kongdesktop-radial-runtime kongdesktop-platform-windows kongdesktop-screenshot)
kongdesktop_enable_native_warnings(kongdesktop-radial-session)
