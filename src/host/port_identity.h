// The port's names, in one place (docs/NEW_PORT.md, day 0). Messages, the settings file's comments and the disc
// search read them; the exe's own name is set in src/app/CMakeLists.txt.
#pragma once

namespace spe::host {

// The port, as the player sees it (messages, the window title).
inline constexpr const char* kPortName = "Hornet";
// The game and release the port is for, as the owner's disc image names it.
inline constexpr const char* kGameTitle = "Daytona USA (USA)";
// The image's file name in the dev tree (local/<this>) and beside the exe. Empty: any single .chd is taken.
inline constexpr const char* kDiscFileName = "Daytona USA (USA).chd";
// The exe's file name, for messages.
inline constexpr const char* kExeName = "hornet.exe";

}  // namespace spe::host
