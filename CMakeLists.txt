execute_process(
  COMMAND python3 ${CMAKE_CURRENT_LIST_DIR}/diagnostic/instrument_smp.py ${ZEPHYR_BASE}/subsys/bluetooth/host/smp.c
  RESULT_VARIABLE diagnostic_result
  OUTPUT_VARIABLE diagnostic_output
  ERROR_VARIABLE diagnostic_error
)
if(NOT diagnostic_result EQUAL 0)
  message(FATAL_ERROR "Lily58 diagnostic instrumentation failed: ${diagnostic_error}")
endif()
message(STATUS "${diagnostic_output}")

zephyr_library()
zephyr_library_sources(diagnostic/clear_thinkpad_bond.c)
zephyr_library_include_directories(${APPLICATION_SOURCE_DIR}/include)
