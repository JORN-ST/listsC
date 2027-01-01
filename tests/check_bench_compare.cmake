# Check output and exit status without imposing machine-specific timing limits.
execute_process(COMMAND "${BENCH_COMPARE}" 1000 1
                RESULT_VARIABLE result OUTPUT_VARIABLE csv)
if(NOT result STREQUAL "0")
  message(FATAL_ERROR "bench_compare exited with ${result}")
endif()
foreach(variant listsC_merge listsC_radix std_list std_forward_list)
  foreach(op build_front sort traverse)
    string(FIND "${csv}" "${variant},${op},1000,0," pos)
    if(pos EQUAL -1)
      message(FATAL_ERROR "Missing timed result for ${variant}/${op}")
    endif()
  endforeach()
endforeach()
