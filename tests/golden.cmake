# golden.cmake - runs bminor on one golden case and compares with the expected output.
#
#   cmake -DBMINOR=<bminor executable> -DDIR=<tests/golden> -DCASE=<name> [-DUPDATE=1] -P golden.cmake
#
# For a case NAME the input is NAME.bminor; each expected file that exists is checked:
#   NAME.tokens     stdout of  bminor --tokens -q NAME.bminor
#   NAME.ast        stdout of  bminor --ast -q NAME.bminor
#   NAME.diag       stderr of  bminor --no-color --ast NAME.bminor   (empty = no errors)
#   NAME.highlight  stdout of  bminor --highlight -q NAME.bminor     (ANSI escapes)
# The exit code must be 0 when NAME.diag is empty or missing, and 1 otherwise.
# With -DUPDATE=1 the expected files are (re)written instead; review them before committing!

foreach(var BMINOR DIR CASE)
  if(NOT DEFINED ${var})
    message(FATAL_ERROR "golden.cmake: -D${var}=... is required")
  endif()
endforeach()

set(modes tokens ast diag highlight)
set(args_tokens --tokens -q)
set(args_ast --ast -q)
set(args_diag --no-color --ast)
set(args_highlight --highlight -q)

set(failures 0)
set(checked 0)
foreach(mode IN LISTS modes)
  set(expected_file "${DIR}/${CASE}.${mode}")
  if(NOT EXISTS "${expected_file}")
    if(NOT UPDATE OR mode STREQUAL "highlight")
      continue()
    endif()
  endif()

  execute_process(
    COMMAND "${BMINOR}" ${args_${mode}} "${CASE}.bminor"
    WORKING_DIRECTORY "${DIR}"
    OUTPUT_VARIABLE out
    ERROR_VARIABLE err
    RESULT_VARIABLE rc)
  if(mode STREQUAL "diag")
    set(actual "${err}")
  else()
    set(actual "${out}")
  endif()

  if(UPDATE)
    file(WRITE "${expected_file}" "${actual}")
    message(STATUS "updated ${CASE}.${mode}")
    continue()
  endif()

  math(EXPR checked "${checked} + 1")
  file(READ "${expected_file}" expected)
  if(NOT actual STREQUAL expected)
    math(EXPR failures "${failures} + 1")
    file(WRITE "${CASE}.${mode}.actual" "${actual}")
    message(SEND_ERROR "${CASE}.${mode}: output differs from the expected file.\n"
                       "  expected: ${expected_file}\n"
                       "  actual:   ${CMAKE_CURRENT_BINARY_DIR}/${CASE}.${mode}.actual")
  endif()

  if(mode STREQUAL "diag")
    if(expected STREQUAL "")
      set(want_rc 0)
    else()
      set(want_rc 1)
    endif()
    if(NOT rc EQUAL want_rc)
      math(EXPR failures "${failures} + 1")
      message(SEND_ERROR "${CASE}: exit code ${rc}, expected ${want_rc}")
    endif()
  endif()
endforeach()

if(NOT UPDATE)
  if(failures GREATER 0)
    message(FATAL_ERROR "${CASE}: ${failures} mismatch(es)")
  endif()
  message(STATUS "${CASE}: ${checked} output(s) match")
endif()
