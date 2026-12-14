# hornet.exe: the disc tools and the boot check (main.cpp), growing into the game's exe: bring the play/run loop,
# the presenter, the settings menu and the widescreen code from Stratos's src/app (docs/NEW_PORT.md, "The app
# layer"). host_audio, host_window and input_script are here already and build.
add_library(spe_app_host STATIC host_audio.cpp host_window.cpp input_script.cpp)
spe_target(spe_app_host)
# SDL3 (cmake/Sdl3.cmake): the window and gamepads, called from host_window.cpp only.
target_link_libraries(spe_app_host PUBLIC spe_cd spe_sat SDL3::SDL3-static winmm xaudio2 ole32)

# The settings menu (Hornet D0006): its rows, layout and Daytona's font, no window or GPU (tests link it).
add_library(spe_app_menu STATIC settings_font.cpp settings_menu.cpp)
spe_target(spe_app_menu)
target_link_libraries(spe_app_menu PUBLIC spe_cd spe_host)

add_executable(hornet main.cpp snd_tool.cpp
    autodrive.cpp presenter.cpp widescreen.cpp update_launch.cpp
    hornet.rc)  # the icon (hornet.ico, drawn by tools/make_icon.py) and the version block
spe_target(hornet)
# Ninja does not see the resource compiler's includes: a new version in version.h must rebuild the version block (D0008).
set_source_files_properties(hornet.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/version.h;${CMAKE_CURRENT_SOURCE_DIR}/hornet.ico")
target_link_libraries(hornet PRIVATE spe_app_host spe_app_menu spe_cd spe_core spe_game spe_gfx spe_host spe_sat
    spe_snd)
