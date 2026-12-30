# Starts the program as a client does: a session on its standard streams, which must hold the answers and nothing else, to the
# byte, and end by itself with its input.
file(WRITE "${WORK}/session.txt"
"{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{\"protocolVersion\":\"2025-11-25\"}}\n"
"{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}\n"
"{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\"}\n")
execute_process(COMMAND "${PROGRAM}" mcp
    INPUT_FILE "${WORK}/session.txt" OUTPUT_FILE "${WORK}/answers.txt" ERROR_VARIABLE said RESULT_VARIABLE ended)

file(READ "${WORK}/answers.txt" bytes HEX)
if(NOT ended EQUAL 0 OR NOT said STREQUAL "" OR bytes MATCHES "^(..)*0d")
    message(FATAL_ERROR "ended with ${ended}, said on stderr: ${said}\n${bytes}")
endif()
file(STRINGS "${WORK}/answers.txt" answers)
list(LENGTH answers count)
if(NOT count EQUAL 2)
    message(FATAL_ERROR "${count} answers, not 2: ${answers}")
endif()
list(GET answers 0 first)
list(GET answers 1 second)
string(JSON name GET "${first}" result serverInfo name)
string(JSON tools TYPE "${second}" result tools)
if(NOT name STREQUAL "glbsketch-viewer" OR NOT tools STREQUAL "ARRAY")
    message(FATAL_ERROR "${answers}")
endif()
