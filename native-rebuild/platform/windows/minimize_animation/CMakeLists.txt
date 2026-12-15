cmake_minimum_required(VERSION 3.25)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(KongdesktopMinimizeAnimation LANGUAGES CXX)
  set(CMAKE_CXX_STANDARD 17)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
  include(CTest)
  set(KONGDESKTOP_MINIMIZE_STANDALONE ON)
endif()
get_filename_component(KONGDESKTOP_MINIMIZE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)

add_library(kongdesktop-minimize-animation-core STATIC
  "${KONGDESKTOP_MINIMIZE_ROOT}/core/minimize_animation/minimize_animation.cpp"
  "${KONGDESKTOP_MINIMIZE_ROOT}/core/minimize_animation/minimize_animation_store.cpp")
target_include_directories(kongdesktop-minimize-animation-core PUBLIC "${KONGDESKTOP_MINIMIZE_ROOT}")
target_compile_features(kongdesktop-minimize-animation-core PUBLIC cxx_std_17)

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
  set(KONGDESKTOP_MINIMIZE_BITS 64)
else()
  set(KONGDESKTOP_MINIMIZE_BITS 32)
endif()
add_library(KongdesktopMinimizeHook SHARED minimize_animation_hook.cpp minimize_animation_hook.def)
set_target_properties(KongdesktopMinimizeHook PROPERTIES PREFIX "" OUTPUT_NAME "KongdesktopMinimizeHook${KONGDESKTOP_MINIMIZE_BITS}"
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
target_link_libraries(KongdesktopMinimizeHook PRIVATE kongdesktop-minimize-animation-core user32 gdi32 dwmapi d2d1 shell32 advapi32 ole32 oleaut32 uuid)
add_executable(KongdesktopMinimizeHost WIN32 minimize_animation_host.cpp dock_genie_renderer.cpp)
set_target_properties(KongdesktopMinimizeHost PROPERTIES OUTPUT_NAME "KongdesktopMinimizeHost${KONGDESKTOP_MINIMIZE_BITS}"
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
target_link_libraries(KongdesktopMinimizeHost PRIVATE kongdesktop-minimize-animation-core user32 d3d11 dxgi dcomp d3dcompiler dwmapi)
add_dependencies(KongdesktopMinimizeHost KongdesktopMinimizeHook)
add_library(kongdesktop-minimize-animation-runtime STATIC minimize_animation_runtime.cpp)
target_link_libraries(kongdesktop-minimize-animation-runtime PUBLIC kongdesktop-minimize-animation-core PRIVATE user32)
add_library(kongdesktop-minimize-animation-session STATIC
  "${KONGDESKTOP_MINIMIZE_ROOT}/apps/shell/minimize_animation_session.cpp")
target_link_libraries(kongdesktop-minimize-animation-session PUBLIC kongdesktop-minimize-animation-runtime)
target_include_directories(kongdesktop-minimize-animation-session PUBLIC "${KONGDESKTOP_MINIMIZE_ROOT}")
target_compile_definitions(kongdesktop-minimize-animation-session PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
if(KONGDESKTOP_MINIMIZE_STANDALONE)
  target_sources(kongdesktop-minimize-animation-session PRIVATE "${KONGDESKTOP_MINIMIZE_ROOT}/platform/windows/local_settings_file_store.cpp")
  target_link_libraries(kongdesktop-minimize-animation-session PRIVATE shell32 ole32)
else()
  target_link_libraries(kongdesktop-minimize-animation-session PUBLIC kongdesktop-platform-windows)
endif()
foreach(target KongdesktopMinimizeHook KongdesktopMinimizeHost kongdesktop-minimize-animation-runtime)
  target_include_directories(${target} PUBLIC "${KONGDESKTOP_MINIMIZE_ROOT}")
  target_compile_definitions(${target} PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
    WINVER=0x0A00 _WIN32_WINNT=0x0A00)
endforeach()
if(MINGW)
  target_link_options(KongdesktopMinimizeHook PRIVATE -static-libgcc -static-libstdc++ -static)
  target_link_options(KongdesktopMinimizeHost PRIVATE -static -municode)
endif()
if(MSVC)
  foreach(target kongdesktop-minimize-animation-core KongdesktopMinimizeHook KongdesktopMinimizeHost kongdesktop-minimize-animation-runtime kongdesktop-minimize-animation-session)
    set_property(TARGET ${target} PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    target_compile_options(${target} PRIVATE /utf-8)
  endforeach()
endif()

if(NOT KONGDESKTOP_MINIMIZE_STANDALONE)
  # The main project compiles its native architecture normally. Build only the
  # companion architecture here, so no two build systems write the native DLL.
  if(KONGDESKTOP_MINIMIZE_BITS EQUAL 64)
    set(KONGDESKTOP_MINIMIZE_COMPANION 32)
  else()
    set(KONGDESKTOP_MINIMIZE_COMPANION 64)
  endif()
  find_program(KONGDESKTOP_MINIMIZE_POWERSHELL NAMES pwsh powershell REQUIRED)
  set(KONGDESKTOP_MINIMIZE_COMPANION_HOST "${CMAKE_BINARY_DIR}/KongdesktopMinimizeHost${KONGDESKTOP_MINIMIZE_COMPANION}.exe")
  set(KONGDESKTOP_MINIMIZE_COMPANION_HOOK "${CMAKE_BINARY_DIR}/KongdesktopMinimizeHook${KONGDESKTOP_MINIMIZE_COMPANION}.dll")
  set(KONGDESKTOP_MINIMIZE_NOTICE "${CMAKE_BINARY_DIR}/KongdesktopMinimize.NOTICE.md")
  set(KONGDESKTOP_MINIMIZE_SOURCES "${CMAKE_BINARY_DIR}/KongdesktopMinimize.SOURCES.md")
  add_custom_command(
    OUTPUT "${KONGDESKTOP_MINIMIZE_COMPANION_HOST}" "${KONGDESKTOP_MINIMIZE_COMPANION_HOOK}"
           "${KONGDESKTOP_MINIMIZE_NOTICE}" "${KONGDESKTOP_MINIMIZE_SOURCES}"
    COMMAND "${KONGDESKTOP_MINIMIZE_POWERSHELL}" -NoProfile -ExecutionPolicy Bypass -File
      "${CMAKE_CURRENT_SOURCE_DIR}/build-minimize-hosts.ps1"
      -OutputDirectory "${CMAKE_BINARY_DIR}" -Architecture "${KONGDESKTOP_MINIMIZE_COMPANION}"
    DEPENDS build-minimize-hosts.ps1 CMakeLists.txt
      minimize_animation_hook.cpp minimize_animation_hook.def minimize_animation_host.cpp
      minimize_animation_ipc.h dock_genie_renderer.cpp dock_genie_renderer.h dock_genie_packet.h
      "${KONGDESKTOP_MINIMIZE_ROOT}/platform/windows/kongdesktop_window_ids.h"
      "${KONGDESKTOP_MINIMIZE_ROOT}/platform/windows/dock/dock_animation_targets.h"
      "${KONGDESKTOP_MINIMIZE_ROOT}/platform/windows/dock/dock_slots.h" NOTICE.md SOURCES.md
      "${KONGDESKTOP_MINIMIZE_ROOT}/core/minimize_animation/minimize_animation.h"
      "${KONGDESKTOP_MINIMIZE_ROOT}/core/minimize_animation/minimize_animation.cpp"
      "${KONGDESKTOP_MINIMIZE_ROOT}/core/minimize_animation/minimize_animation_store.h"
      "${KONGDESKTOP_MINIMIZE_ROOT}/core/minimize_animation/minimize_animation_store.cpp"
      "${KONGDESKTOP_MINIMIZE_ROOT}/core/settings/fixed_json_reader.h"
      "${KONGDESKTOP_MINIMIZE_ROOT}/core/settings/file_store.h"
    VERBATIM)
  add_custom_target(kongdesktop-minimize-animation-payload ALL
    DEPENDS KongdesktopMinimizeHost "${KONGDESKTOP_MINIMIZE_COMPANION_HOST}" "${KONGDESKTOP_MINIMIZE_COMPANION_HOOK}"
            "${KONGDESKTOP_MINIMIZE_NOTICE}" "${KONGDESKTOP_MINIMIZE_SOURCES}")
  add_dependencies(kongdesktop-minimize-animation-session kongdesktop-minimize-animation-payload)
endif()

if(KONGDESKTOP_MINIMIZE_STANDALONE AND BUILD_TESTING)
  add_executable(kongdesktop-minimize-animation-test "${KONGDESKTOP_MINIMIZE_ROOT}/tests/unit/minimize_animation_test.cpp")
  target_link_libraries(kongdesktop-minimize-animation-test PRIVATE kongdesktop-minimize-animation-core)
  add_executable(kongdesktop-minimize-animation-runtime-test
    "${KONGDESKTOP_MINIMIZE_ROOT}/tests/unit/minimize_animation_runtime_test.cpp")
  target_link_libraries(kongdesktop-minimize-animation-runtime-test PRIVATE kongdesktop-minimize-animation-runtime dwmapi)
  target_compile_definitions(kongdesktop-minimize-animation-runtime-test PRIVATE UNICODE _UNICODE
    WIN32_LEAN_AND_MEAN NOMINMAX WINVER=0x0A00 _WIN32_WINNT=0x0A00)
  add_dependencies(kongdesktop-minimize-animation-runtime-test KongdesktopMinimizeHost)
  add_executable(kongdesktop-minimize-animation-session-test "${KONGDESKTOP_MINIMIZE_ROOT}/tests/unit/minimize_animation_session_test.cpp")
  target_link_libraries(kongdesktop-minimize-animation-session-test PRIVATE kongdesktop-minimize-animation-session)
  target_compile_definitions(kongdesktop-minimize-animation-session-test PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  add_dependencies(kongdesktop-minimize-animation-session-test KongdesktopMinimizeHost)
  if(MINGW)
    target_link_options(kongdesktop-minimize-animation-test PRIVATE -static)
    target_link_options(kongdesktop-minimize-animation-runtime-test PRIVATE -static -municode)
    target_link_options(kongdesktop-minimize-animation-session-test PRIVATE -static)
  endif()
  if(MSVC)
    foreach(target kongdesktop-minimize-animation-test kongdesktop-minimize-animation-runtime-test kongdesktop-minimize-animation-session-test)
      set_property(TARGET ${target} PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
      target_compile_options(${target} PRIVATE /utf-8)
    endforeach()
  endif()
  add_test(NAME kongdesktop-minimize-animation-test COMMAND kongdesktop-minimize-animation-test)
  add_test(NAME kongdesktop-minimize-animation-runtime-test COMMAND kongdesktop-minimize-animation-runtime-test)
  add_test(NAME kongdesktop-minimize-animation-session-test COMMAND kongdesktop-minimize-animation-session-test)
add_test(NAME kongdesktop-dock-genie-test COMMAND kongdesktop-minimize-animation-runtime-test --dock)
set_tests_properties(kongdesktop-dock-genie-test PROPERTIES RUN_SERIAL TRUE TIMEOUT 40)
  set_tests_properties(kongdesktop-minimize-animation-runtime-test PROPERTIES TIMEOUT 70 RUN_SERIAL TRUE)
  set_tests_properties(kongdesktop-minimize-animation-session-test PROPERTIES TIMEOUT 40 RUN_SERIAL TRUE)
endif()
