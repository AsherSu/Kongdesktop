# Executables, their link order and staged assets.
# Statements keep their original relative order; a library sits in the highest
# layer any of its sources belong to.

set_property(SOURCE platform/windows/kongdesktop_app.rc APPEND PROPERTY
  OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/packaging/kongdesktop.ico")
add_executable(KongdesktopLauncher WIN32 apps/launcher/main.cpp platform/windows/kongdesktop_app.rc)

add_executable(KongdesktopShell WIN32 apps/shell/main.cpp platform/windows/kongdesktop_app.rc)

add_executable(KongdesktopCodexBridge apps/codex_bridge/main.cpp)
target_include_directories(KongdesktopCodexBridge PRIVATE "${CMAKE_SOURCE_DIR}")
target_compile_definitions(KongdesktopCodexBridge PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(KongdesktopCodexBridge PRIVATE user32)
kongdesktop_enable_native_warnings(KongdesktopCodexBridge)
add_dependencies(KongdesktopShell KongdesktopCodexBridge)
configure_file(tools/Set-CodexIslandHooks.ps1 "${CMAKE_BINARY_DIR}/Set-CodexIslandHooks.ps1" COPYONLY)

# Metadata alone does not register identity. A trusted signed identity package
# can be supplied to the installer for normal per-user registration.
option(KONGDESKTOP_NOTIFICATION_IDENTITY "Build optional desktop notification identity metadata" ON)
if(WIN32 AND MSVC AND KONGDESKTOP_NOTIFICATION_IDENTITY)
  set(KONGDESKTOP_NOTIFICATION_IDENTITY_NAME "Kongdesktop.NotificationIdentity")
  set(KONGDESKTOP_NOTIFICATION_IDENTITY_PUBLISHER "CN=Kongdesktop" CACHE STRING "Exact subject of the trusted notification identity signing certificate")
  string(STRIP "${KONGDESKTOP_NOTIFICATION_IDENTITY_PUBLISHER}" kongdesktop_identity_publisher_trimmed)
  if(kongdesktop_identity_publisher_trimmed STREQUAL "")
    message(FATAL_ERROR "KONGDESKTOP_NOTIFICATION_IDENTITY_PUBLISHER must not be empty")
  endif()
  set(KONGDESKTOP_NOTIFICATION_IDENTITY_PUBLISHER_XML "${KONGDESKTOP_NOTIFICATION_IDENTITY_PUBLISHER}")
  string(REPLACE "&" "&amp;" KONGDESKTOP_NOTIFICATION_IDENTITY_PUBLISHER_XML "${KONGDESKTOP_NOTIFICATION_IDENTITY_PUBLISHER_XML}")
  string(REPLACE "<" "&lt;" KONGDESKTOP_NOTIFICATION_IDENTITY_PUBLISHER_XML "${KONGDESKTOP_NOTIFICATION_IDENTITY_PUBLISHER_XML}")
  string(REPLACE ">" "&gt;" KONGDESKTOP_NOTIFICATION_IDENTITY_PUBLISHER_XML "${KONGDESKTOP_NOTIFICATION_IDENTITY_PUBLISHER_XML}")
  string(REPLACE "\"" "&quot;" KONGDESKTOP_NOTIFICATION_IDENTITY_PUBLISHER_XML "${KONGDESKTOP_NOTIFICATION_IDENTITY_PUBLISHER_XML}")
  set(KONGDESKTOP_NOTIFICATION_IDENTITY_PUBLISHER_JSON "${KONGDESKTOP_NOTIFICATION_IDENTITY_PUBLISHER}")
  string(REPLACE "\\" "\\\\" KONGDESKTOP_NOTIFICATION_IDENTITY_PUBLISHER_JSON "${KONGDESKTOP_NOTIFICATION_IDENTITY_PUBLISHER_JSON}")
  string(REPLACE "\"" "\\\"" KONGDESKTOP_NOTIFICATION_IDENTITY_PUBLISHER_JSON "${KONGDESKTOP_NOTIFICATION_IDENTITY_PUBLISHER_JSON}")
  set(KONGDESKTOP_NOTIFICATION_IDENTITY_APP_ID "KongdesktopShell")
  set(KONGDESKTOP_NOTIFICATION_IDENTITY_VERSION "${PROJECT_VERSION}.0")
  # An unchanged, already signed sparse identity can be reused for an unsigned
  # local installer. This is separate from all product/installer version fields.
  set(KONGDESKTOP_NOTIFICATION_IDENTITY_REUSE_VERSION "" CACHE STRING "Validated signed identity version reused by the packaging script")
  if(NOT KONGDESKTOP_NOTIFICATION_IDENTITY_REUSE_VERSION STREQUAL "")
    if(NOT KONGDESKTOP_NOTIFICATION_IDENTITY_REUSE_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+\\.[0-9]+$")
      message(FATAL_ERROR "Invalid notification identity reuse version")
    endif()
    set(KONGDESKTOP_NOTIFICATION_IDENTITY_VERSION "${KONGDESKTOP_NOTIFICATION_IDENTITY_REUSE_VERSION}")
  endif()
  set(kongdesktop_identity_source "${CMAKE_CURRENT_SOURCE_DIR}/packaging/notification-identity")
  set(kongdesktop_identity_output "${CMAKE_BINARY_DIR}/notification-identity")
  file(MAKE_DIRECTORY "${kongdesktop_identity_output}/Assets" "${CMAKE_BINARY_DIR}/Assets" "${CMAKE_BINARY_DIR}/generated")
  configure_file("${kongdesktop_identity_source}/KongdesktopShell.exe.manifest.in"
    "${CMAKE_BINARY_DIR}/generated/KongdesktopShell.notification-identity.manifest" @ONLY)
  target_sources(KongdesktopShell PRIVATE "${CMAKE_BINARY_DIR}/generated/KongdesktopShell.notification-identity.manifest")
  configure_file("${kongdesktop_identity_source}/AppxManifest.xml.in" "${kongdesktop_identity_output}/AppxManifest.xml" @ONLY)
  configure_file("${kongdesktop_identity_source}/identity-config.json.in" "${kongdesktop_identity_output}/identity-config.json" @ONLY)
  foreach(identity_file IN ITEMS README.md Identity-Common.ps1 Register-NotificationIdentity.ps1 Remove-NotificationIdentity.ps1)
    configure_file("${kongdesktop_identity_source}/${identity_file}" "${kongdesktop_identity_output}/${identity_file}" COPYONLY)
  endforeach()
  foreach(identity_asset IN ITEMS Square44x44Logo.png Square150x150Logo.png StoreLogo.png)
    configure_file("${kongdesktop_identity_source}/Assets/${identity_asset}" "${kongdesktop_identity_output}/Assets/${identity_asset}" COPYONLY)
    # Sparse application visual assets also resolve against ExternalLocation.
    # Keep the manifest's Assets paths present beside the application executable.
    configure_file("${kongdesktop_identity_source}/Assets/${identity_asset}" "${CMAKE_BINARY_DIR}/Assets/${identity_asset}" COPYONLY)
  endforeach()
endif()

add_executable(KongdesktopMusicHost WIN32 apps/music-host/main.cpp platform/windows/kongdesktop_app.rc)

add_executable(KongdesktopSetupShutdown WIN32 apps/setup-shutdown/main.cpp platform/windows/kongdesktop_app.rc)
target_link_libraries(KongdesktopSetupShutdown PRIVATE kongdesktop-installer-shutdown kongdesktop-music-accounts shell32)
if(MINGW)
  target_link_options(KongdesktopSetupShutdown PRIVATE -static)
endif()
kongdesktop_enable_native_warnings(KongdesktopSetupShutdown)

foreach(target IN ITEMS KongdesktopLauncher KongdesktopShell KongdesktopMusicHost)
  if(MINGW)
    target_link_options(${target} PRIVATE -static)
  endif()
  target_compile_definitions(${target} PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  kongdesktop_enable_native_warnings(${target})
endforeach()
target_link_libraries(KongdesktopShell PRIVATE kongdesktop-core)
target_link_libraries(KongdesktopShell PRIVATE kongdesktop-platform-windows)
target_link_libraries(KongdesktopMusicHost PRIVATE kongdesktop-music-host-runtime kongdesktop-music-host-audio shell32 ole32)
target_link_libraries(KongdesktopShell PRIVATE kongdesktop-native-clock)
add_dependencies(KongdesktopShell kongdesktop-material-dll)

add_executable(KongdesktopIconHost WIN32 platform/windows/organizer/organizer_icon_host.cpp)
target_include_directories(KongdesktopIconHost PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(KongdesktopIconHost PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(KongdesktopIconHost PRIVATE shell32 windowscodecs ole32 uuid)
if(MINGW)
  target_link_options(KongdesktopIconHost PRIVATE -static -municode)
endif()
kongdesktop_enable_native_warnings(KongdesktopIconHost)
target_link_libraries(KongdesktopShell PRIVATE kongdesktop-page-window)
target_link_libraries(KongdesktopShell PRIVATE kongdesktop-desktop-application)
add_custom_target(kongdesktop-ui-assets ALL
  # Ninja must know who generates this included header, so a UI-only edit
  # rebuilds the compiled manifest in the same invocation after staging.
  BYPRODUCTS "${CMAKE_BINARY_DIR}/generated/ui_integrity_manifest.h"
  COMMAND ${CMAKE_COMMAND} -DUI_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/ui -DUI_DESTINATION=${CMAKE_BINARY_DIR}/ui -DUI_INTEGRITY_HEADER=${CMAKE_BINARY_DIR}/generated/ui_integrity_manifest.h -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/StageUi.cmake
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${KONGDESKTOP_WEBVIEW2_PACKAGE}/build/native/x64/WebView2Loader.dll" "${CMAKE_BINARY_DIR}/WebView2Loader.dll"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${KONGDESKTOP_WEBVIEW2_PACKAGE}/LICENSE.txt" "${CMAKE_BINARY_DIR}/WebView2-LICENSE.txt"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${KONGDESKTOP_WEBVIEW2_PACKAGE}/NOTICE.txt" "${CMAKE_BINARY_DIR}/WebView2-NOTICE.txt")
add_dependencies(KongdesktopShell kongdesktop-ui-assets)
add_dependencies(kongdesktop-ui-integrity kongdesktop-ui-assets)
add_dependencies(KongdesktopShell KongdesktopMinimizeHost)
add_custom_target(kongdesktop-taskbar-assets ALL
  COMMAND ${CMAKE_COMMAND}
    "-DTASKBAR_SOURCE=${kongdesktop_taskbar_source}"
    -DTASKBAR_DESTINATION=${CMAKE_BINARY_DIR}/taskbar-runtime
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/StageTaskbar.cmake)
add_dependencies(KongdesktopShell kongdesktop-taskbar-assets)
