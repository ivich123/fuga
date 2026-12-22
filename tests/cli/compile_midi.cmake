# Compiles a file with `-o` and `--tempo` and checks the MIDI file it writes.
# Usage: cmake -DFUGAC=<fugac> -DINPUT=<file.fuga> -DOUTPUT=<out.mid> -P compile_midi.cmake

file(REMOVE ${OUTPUT})
execute_process(COMMAND ${FUGAC} ${INPUT} --tempo 150 -o ${OUTPUT} RESULT_VARIABLE status)
if(NOT status EQUAL 0)
  message(FATAL_ERROR "fugac exited with ${status}")
endif()

file(READ ${OUTPUT} bytes HEX)
if(NOT bytes MATCHES "^4d546864")
  message(FATAL_ERROR "${OUTPUT} is not a MIDI file")
endif()
# 150 bpm is 400000 microseconds per quarter note: FF 51 03 06 1A 80.
if(NOT bytes MATCHES "ff5103061a80")
  message(FATAL_ERROR "${OUTPUT} does not have the tempo 150")
endif()
