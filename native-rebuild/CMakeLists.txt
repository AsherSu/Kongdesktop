cmake_minimum_required(VERSION 3.25)
project(Kongdesktop VERSION 1.1.7 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
endif()

include(CTest)
include(cmake/NativeWarnings.cmake)
include(cmake/WebView2Sdk.cmake)

set(KONGDESKTOP_SIGNED_TASKBAR_SOURCE "" CACHE PATH "Verified and signed taskbar payload prepared by the package script")
set(kongdesktop_taskbar_source "${CMAKE_CURRENT_SOURCE_DIR}/vendor/taskbar-runtime/2026.1")
if(KONGDESKTOP_SIGNED_TASKBAR_SOURCE)
  set(kongdesktop_taskbar_source "${KONGDESKTOP_SIGNED_TASKBAR_SOURCE}")
endif()

include(cmake/LayerCore.cmake)
include(cmake/LayerPlatform.cmake)
include(cmake/LayerSessions.cmake)
include(cmake/LayerApps.cmake)

add_subdirectory(tests/unit)

# Packaging consumes exact paths for a focused release probe set. Broader
# developer tests remain available through CTest and are not a release gate.
set(kongdesktop_acceptance_probe_targets
  kongdesktop-webview-page-window-test kongdesktop-organizer-icon-fixture kongdesktop-ui-integrity-test
  kongdesktop-application-settings-protocol-test
  kongdesktop-application-settings-file-test kongdesktop-application-settings-session-test
  kongdesktop-local-settings-file-store-test kongdesktop-desktop-settings-account-test
  kongdesktop-control-center-native-test kongdesktop-application-tray-menu-test
  kongdesktop-desktop-dock-settings-test kongdesktop-dock-context-menu-test
  kongdesktop-dock-interaction-test kongdesktop-dock-application-layer-test
  kongdesktop-organizer-drop-target-test kongdesktop-organizer-icons-test kongdesktop-organizer-session-test
  kongdesktop-desktop-icons-session-test kongdesktop-taskbar-runtime-test kongdesktop-taskbar-session-test
  kongdesktop-taskbar-payload-test kongdesktop-taskbar-frameworks-test
  kongdesktop-installer-shutdown-test kongdesktop-application-settings-installer-test
  kongdesktop-shell-activation-test)
set(kongdesktop_acceptance_probe_json "{\n")
set(kongdesktop_acceptance_probe_separator "")
foreach(probe IN LISTS kongdesktop_acceptance_probe_targets)
  string(APPEND kongdesktop_acceptance_probe_json
    "${kongdesktop_acceptance_probe_separator}  \"${probe}\": \"$<TARGET_FILE:${probe}>\"")
  set(kongdesktop_acceptance_probe_separator ",\n")
endforeach()
string(APPEND kongdesktop_acceptance_probe_json "\n}\n")
file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/acceptance-probes-$<CONFIG>.json"
  CONTENT "${kongdesktop_acceptance_probe_json}")
