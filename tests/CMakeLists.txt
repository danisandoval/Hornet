# Each test is one exe. Labels: a tier (quick | data) plus the areas it covers (cd, ...).
# scripts/select_tests.py maps changed paths to these labels. Data tests read the owner's disc from local/ and
# report SKIP (77) without it.
function(spe_test name labels)
  add_executable(${name} ${name}.cpp)
  spe_target(${name})
  target_link_libraries(${name} PRIVATE spe_cd)
  target_compile_definitions(${name} PRIVATE SPE_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_test(NAME ${name} COMMAND ${name})
  set_tests_properties(${name} PROPERTIES LABELS "${labels}" SKIP_RETURN_CODE 77 TIMEOUT 120)
endfunction()

spe_test(test_sha1 "quick;cd")
spe_test(test_iso9660 "quick;cd")
# Any Saturn disc in local/: an IP.BIN, a root directory, and the boot load (src/sat/bios.h).
spe_test(test_disc_data "data;cd;sat")
target_link_libraries(test_disc_data PRIVATE spe_sat)
spe_test(test_sat "quick;sat")
target_link_libraries(test_sat PRIVATE spe_game)
spe_test(test_gfx "quick;gfx")
target_link_libraries(test_gfx PRIVATE spe_gfx)
spe_test(test_snd "quick;snd")
target_link_libraries(test_snd PRIVATE spe_snd)
spe_test(test_titan_data "data;snd")
target_link_libraries(test_titan_data PRIVATE spe_snd)
spe_test(test_output "quick;gfx")
target_link_libraries(test_output PRIVATE spe_gfx)
spe_test(test_host "quick;host")
target_link_libraries(test_host PRIVATE spe_host)
# The update check's decisions and the updater's swap (D0008); no network.
spe_test(test_update "quick;host")
target_link_libraries(test_update PRIVATE spe_host)
# `play` against `run`: the same pictures for the same script (Hornet D0004); runs hornet.exe twice on WARP.
spe_test(test_play_pixels "data;app")
add_dependencies(test_play_pixels hornet)
target_compile_definitions(test_play_pixels PRIVATE HORNET_EXE="$<TARGET_FILE:hornet>")
set_tests_properties(test_play_pixels PROPERTIES TIMEOUT 300)
# play's save file from nothing and back (Hornet D0004).
spe_test(test_saves "quick;app")
target_link_libraries(test_saves PRIVATE spe_game)
# The settings menu's font from the disc and its picture (Hornet D0006).
spe_test(test_settings_menu "data;app")
target_link_libraries(test_settings_menu PRIVATE spe_app_menu)
# The logic rate's helpers in thirds (Hornet D0005 step 6).
spe_test(test_rate "quick;game")
target_link_libraries(test_rate PRIVATE spe_game)
spe_test(test_input "quick;app")
target_sources(test_input PRIVATE ${CMAKE_SOURCE_DIR}/src/app/input_script.cpp)
add_test(NAME test_pit_finish COMMAND ${CMAKE_COMMAND} -DHORNET=$<TARGET_FILE:hornet>
  -P ${CMAKE_CURRENT_SOURCE_DIR}/pit_finish.cmake)
set_tests_properties(test_pit_finish PROPERTIES LABELS "data;game;app" SKIP_REGULAR_EXPRESSION "No disc" TIMEOUT 120)
