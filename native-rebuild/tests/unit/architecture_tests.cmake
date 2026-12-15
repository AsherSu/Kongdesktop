find_program(KONGDESKTOP_ARCHITECTURE_NODE NAMES node node.exe)
if(KONGDESKTOP_ARCHITECTURE_NODE)
  add_test(NAME kongdesktop-source-boundaries-test
    COMMAND "${KONGDESKTOP_ARCHITECTURE_NODE}" "${PROJECT_SOURCE_DIR}/tests/scripts/source-boundaries-test.mjs")
  set_tests_properties(kongdesktop-source-boundaries-test PROPERTIES TIMEOUT 15 LABELS "isolated;architecture")
endif()
