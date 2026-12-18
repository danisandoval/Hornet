# Issue #5. Shorten Beginner to one lap. Steer further left than pit_stop.inp
# before the line so the goal selects pit-road mode 1 on this very lap.
set(root "${CMAKE_CURRENT_LIST_DIR}/..")
set(disc "$ENV{SPE_DISC}")
if(NOT EXISTS "${disc}")
  file(GLOB discs "${root}/local/*.chd")
  if(NOT discs)
    message("No disc")
    return()
  endif()
  list(GET discs 0 disc)
endif()

# The recording follows the oracle's scenes (--input-align), so the race inputs land on the race however long the
# port's course load lasts (it waits for the announcer, code_06008.cpp). The race starts at field 7386.
set(align "${root}/local/oracle/pit_stop/scenes.tsv")
if(NOT EXISTS "${align}")
  message("No oracle scenes for pit_stop")
  return()
endif()
foreach(rate original 60)
  set(extra "")
  if(rate STREQUAL "60")
    set(extra --tick-now 8395)
  endif()
  set(out "${CMAKE_CURRENT_BINARY_DIR}/pit_finish_${rate}")
  execute_process(COMMAND "${HORNET}" --disc "${disc}" run --fields 8895 --out "${out}"
    --input "${root}/tools/oracle/inputs/pit_stop.inp" --input-align "${align}"
    --press 3065-3068=800,3253-3256=400,8475-8515=4200 --hold 06063f28=1
    --watch 06083260 --watch-from 8545 ${extra} COMMAND_ERROR_IS_FATAL ANY)
  file(STRINGS "${out}/watch.tsv" first LIMIT_COUNT 1)
  file(READ "${out}/scenes.tsv" scenes)
  if(NOT first MATCHES "^8545\t..01....$" OR NOT scenes MATCHES "00000018\t00000019")
    message(FATAL_ERROR "${rate}: expected a pit-road finish followed by results. Got ${first} and\n${scenes}")
  endif()
endforeach()
