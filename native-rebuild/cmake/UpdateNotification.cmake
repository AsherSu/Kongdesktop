include_guard(GLOBAL)
get_filename_component(_update_notification_root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
add_library(kongdesktop-update-notification-core STATIC
  "${_update_notification_root}/core/update_notification/update_notification.cpp")
target_include_directories(kongdesktop-update-notification-core PUBLIC "${_update_notification_root}")
target_link_libraries(kongdesktop-update-notification-core PUBLIC kongdesktop-application-settings-session)
kongdesktop_enable_native_warnings(kongdesktop-update-notification-core)
add_library(kongdesktop-update-presenter STATIC
  "${_update_notification_root}/platform/windows/update_notification/update_presenter.cpp")
target_include_directories(kongdesktop-update-presenter PUBLIC "${_update_notification_root}")
target_compile_definitions(kongdesktop-update-presenter PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(kongdesktop-update-presenter PRIVATE kongdesktop-widget-material kongdesktop-widget-ui user32 gdi32 gdiplus)
kongdesktop_enable_native_warnings(kongdesktop-update-presenter)
add_library(kongdesktop-update-notification-session STATIC
  "${_update_notification_root}/apps/shell/update_notification_session.cpp")
target_include_directories(kongdesktop-update-notification-session PUBLIC "${_update_notification_root}")
target_compile_definitions(kongdesktop-update-notification-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(kongdesktop-update-notification-session PUBLIC kongdesktop-update-notification-core
  PRIVATE kongdesktop-update-presenter user32 shell32)
kongdesktop_enable_native_warnings(kongdesktop-update-notification-session)
if(BUILD_TESTING)
  add_executable(kongdesktop-desktop-update-notification-test
    "${_update_notification_root}/tests/unit/desktop_update_notification_test.cpp")
  target_link_libraries(kongdesktop-desktop-update-notification-test PRIVATE kongdesktop-desktop-application)
  target_compile_definitions(kongdesktop-desktop-update-notification-test PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  if(MINGW)
    target_link_options(kongdesktop-desktop-update-notification-test PRIVATE -static)
  endif()
  kongdesktop_enable_native_warnings(kongdesktop-desktop-update-notification-test)
  add_test(NAME kongdesktop-desktop-update-notification-test
    COMMAND kongdesktop-desktop-update-notification-test "${CMAKE_BINARY_DIR}/update-composition-test-data")
  set_tests_properties(kongdesktop-desktop-update-notification-test PROPERTIES TIMEOUT 25 RUN_SERIAL TRUE LABELS "update-notification;isolated")
  add_executable(kongdesktop-update-notification-policy-test
    "${_update_notification_root}/tests/unit/update_notification_policy_test.cpp")
  target_link_libraries(kongdesktop-update-notification-policy-test PRIVATE kongdesktop-update-notification-core)
  if(MINGW)
    target_link_options(kongdesktop-update-notification-policy-test PRIVATE -static)
  endif()
  kongdesktop_enable_native_warnings(kongdesktop-update-notification-policy-test)
  add_test(NAME kongdesktop-update-notification-policy-test COMMAND kongdesktop-update-notification-policy-test)
  set_tests_properties(kongdesktop-update-notification-policy-test PROPERTIES
    TIMEOUT 15 LABELS "update-notification;isolated")
  add_executable(kongdesktop-update-notification-session-test
    "${_update_notification_root}/tests/unit/update_notification_session_test.cpp")
  target_link_libraries(kongdesktop-update-notification-session-test PRIVATE kongdesktop-update-notification-session)
  target_compile_definitions(kongdesktop-update-notification-session-test PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  if(MINGW)
    target_link_options(kongdesktop-update-notification-session-test PRIVATE -static)
  endif()
  kongdesktop_enable_native_warnings(kongdesktop-update-notification-session-test)
  add_test(NAME kongdesktop-update-notification-session-test
    COMMAND kongdesktop-update-notification-session-test "${CMAKE_BINARY_DIR}/update-notification-test-data")
  set_tests_properties(kongdesktop-update-notification-session-test PROPERTIES
    TIMEOUT 15 RUN_SERIAL TRUE LABELS "update-notification;isolated")
  add_executable(kongdesktop-application-settings-update-observer-test
    "${_update_notification_root}/tests/unit/application_settings_update_observer_test.cpp")
  target_link_libraries(kongdesktop-application-settings-update-observer-test PRIVATE kongdesktop-application-settings-session)
  target_compile_definitions(kongdesktop-application-settings-update-observer-test PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  add_executable(kongdesktop-update-presenter-test "${_update_notification_root}/tests/unit/update_presenter_test.cpp")
  target_link_libraries(kongdesktop-update-presenter-test PRIVATE kongdesktop-update-presenter user32 gdi32)
  target_compile_definitions(kongdesktop-update-presenter-test PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
  # Keep the ABI fixture separate from production KongdesktopGlass.dll and fallback tests.
  add_library(kongdesktop-update-material-fixture SHARED "${_update_notification_root}/tests/unit/update_presenter_test.cpp")
  target_include_directories(kongdesktop-update-material-fixture PRIVATE "${_update_notification_root}")
  target_compile_definitions(kongdesktop-update-material-fixture PRIVATE KONGDESKTOP_UPDATE_MATERIAL_FIXTURE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(kongdesktop-update-material-fixture PRIVATE user32)
  set_target_properties(kongdesktop-update-material-fixture PROPERTIES PREFIX "" OUTPUT_NAME "KongdesktopGlass"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/update-presenter-fixture")
  foreach(_target IN ITEMS kongdesktop-application-settings-update-observer-test kongdesktop-update-presenter-test kongdesktop-update-material-fixture)
    if(MINGW)
      target_link_options(${_target} PRIVATE -static)
    endif()
    kongdesktop_enable_native_warnings(${_target})
  endforeach()
  set_target_properties(kongdesktop-update-presenter-test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/update-presenter-fallback")
  add_dependencies(kongdesktop-update-presenter-test kongdesktop-update-material-fixture)
  add_custom_command(TARGET kongdesktop-update-presenter-test POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "$<TARGET_FILE:kongdesktop-update-presenter-test>" "$<TARGET_FILE_DIR:kongdesktop-update-material-fixture>/kongdesktop-update-presenter-test.exe")
  add_test(NAME kongdesktop-application-settings-update-observer-test COMMAND kongdesktop-application-settings-update-observer-test)
  set_tests_properties(kongdesktop-application-settings-update-observer-test PROPERTIES TIMEOUT 20 LABELS "update-notification;isolated")
  add_test(NAME kongdesktop-update-presenter-test COMMAND kongdesktop-update-presenter-test)
  add_test(NAME kongdesktop-update-presenter-fixture-test
    COMMAND "$<TARGET_FILE_DIR:kongdesktop-update-material-fixture>/kongdesktop-update-presenter-test.exe" --fixture)
  set_tests_properties(kongdesktop-update-presenter-test kongdesktop-update-presenter-fixture-test PROPERTIES
    TIMEOUT 30 RUN_SERIAL TRUE LABELS "update-notification;isolated")
endif()
