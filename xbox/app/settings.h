// launcher.ini, the launcher's own settings in LocalState: the mode and the renderer the player chose, and the game
// folders the scan found (so the rows show them on relaunch). Portable (no WinRT), so a PC test reads back what the
// launcher saves (xbox/app/test/test_app.cpp).
#pragma once
#include <string>

#include "modules.h"
#include "profiles.h"

namespace longshot_xbox {

struct AppSettings {
    Mode mode = Mode::automatic;
    modules::Renderer renderer = modules::Renderer::vulkan_dozen;
    std::string romfs;        // (the ROMFS folder as saved; empty until one is chosen)
    std::string exefs;
    std::string legacy_game;  // (launcher.ini's old game= line: one folder whose romfs/ and exefs/ were used)
};

// What launcher.ini's lines say. A mode or renderer line it does not know is the default; a legacy game= line fills the
// folders it named when they are not there themselves (as launcher.ini's older versions wrote it).
AppSettings parse_settings(const std::string& ini);

// launcher.ini's text: mode=, renderer=, romfs= and exefs=, in that order, each line ending in "\n".
std::string format_settings(const AppSettings& s);

}  // namespace longshot_xbox
