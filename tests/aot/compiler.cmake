function(reject path symbol reason)
  execute_process(COMMAND "${TOOL}" "${path}" "${symbol}"
    RESULT_VARIABLE status OUTPUT_VARIABLE code ERROR_VARIABLE message)
  if(status EQUAL 0 OR code OR NOT message MATCHES "${reason}")
    message(FATAL_ERROR "Unexpected compiler rejection result ${status} ${message}")
  endif()
endfunction()

reject(invalid.mt2 invalid "error: line")
reject(host.mtscript undeclared "error: line")
reject(parity.mt2 "bad-name" "invalid symbol")
reject(missing.mt2 absent "cannot open")

foreach(run IN ITEMS first second)
  execute_process(COMMAND "${TOOL}" parity.mt2 parity
    OUTPUT_VARIABLE ${run} COMMAND_ERROR_IS_FATAL ANY)
endforeach()
if(NOT first STREQUAL second OR NOT first MATCHES "goto pc_" OR
    NOT first MATCHES "vm2_arr_get" OR first MATCHES "mt_vm2_resume|mt_vm2_decode|mt_script2_compile")
  message(FATAL_ERROR "Expected deterministic C23 with direct control flow")
endif()
