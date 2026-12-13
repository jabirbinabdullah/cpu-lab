# SPDX-License-Identifier: GPL-2.0-only
# Runs the cpulab-debug command-line tool like a student would and checks what it prints.
# Called by CTest with -DTOOL=<path to cpulab-debug> -DWORK=<scratch folder>.
function(expect_contains output text)
  string(FIND "${output}" "${text}" at)
  if(at EQUAL -1)
    message(FATAL_ERROR "Expected to see \"${text}\" in:\n${output}")
  endif()
endfunction()

# 1. A short DEBUG session: show registers, assemble, run one step, hex arithmetic, quit.
file(WRITE "${WORK}/session.txt" "r\na 100\nmov ax,1234\n\nt\nh 1 2\nq\n")
execute_process(COMMAND "${TOOL}" INPUT_FILE "${WORK}/session.txt"
                OUTPUT_VARIABLE out ERROR_VARIABLE err RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
  message(FATAL_ERROR "cpulab-debug exited with ${rc}: ${err}")
endif()
expect_contains("${out}" "AX=0000")
expect_contains("${out}" "AX=1234")
expect_contains("${out}" "0003  FFFF")

# 2. Loading a .COM file given on the command line. "@@" is the bytes 40 40: two INC AX.
file(WRITE "${WORK}/prog.com" "@@")
file(WRITE "${WORK}/step.txt" "t\nt\nq\n")
execute_process(COMMAND "${TOOL}" x86-16 "${WORK}/prog.com" INPUT_FILE "${WORK}/step.txt"
                OUTPUT_VARIABLE out RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
  message(FATAL_ERROR "cpulab-debug could not run prog.com (exit ${rc})")
endif()
expect_contains("${out}" "AX=0002")

# 3. Every architecture starts and quits cleanly.
file(WRITE "${WORK}/quit.txt" "q\n")
foreach(mode x86-16 x86-32 x86-64 arm32 thumb arm64)
  execute_process(COMMAND "${TOOL}" ${mode} INPUT_FILE "${WORK}/quit.txt" RESULT_VARIABLE rc)
  if(NOT rc EQUAL 0)
    message(FATAL_ERROR "cpulab-debug ${mode} exited with ${rc}")
  endif()
endforeach()

# 4. Mistakes give an error and a non-zero exit code instead of a silent empty session.
execute_process(COMMAND "${TOOL}" z80 INPUT_FILE "${WORK}/quit.txt"
                ERROR_VARIABLE err RESULT_VARIABLE rc)
if(NOT rc EQUAL 2)
  message(FATAL_ERROR "Unknown mode should exit with 2, got ${rc}")
endif()
expect_contains("${err}" "Unknown mode")
execute_process(COMMAND "${TOOL}" x86-16 "${WORK}/no-such-file.com" INPUT_FILE "${WORK}/quit.txt"
                ERROR_VARIABLE err RESULT_VARIABLE rc)
if(NOT rc EQUAL 1)
  message(FATAL_ERROR "A missing file should exit with 1, got ${rc}")
endif()
expect_contains("${err}" "Cannot open")
