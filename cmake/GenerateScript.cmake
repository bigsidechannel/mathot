if(RULES)
  set(option --rules)
endif()
execute_process(COMMAND "${TOOL}" "${INPUT}" "${SYMBOL}" ${option}
  OUTPUT_FILE "${OUTPUT}.tmp" COMMAND_ERROR_IS_FATAL ANY)
file(RENAME "${OUTPUT}.tmp" "${OUTPUT}")
