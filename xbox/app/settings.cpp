#include "settings.h"

#include <sstream>

namespace longshot_xbox {

namespace {

// (the legacy game= line's folder and its romfs/ or exefs/ child. The line is written by older launchers from a Windows
// path, so it is joined as one: the UTF-8 bytes are kept as they are, and no filesystem call is needed)
std::string child(const std::string& folder, const char* name) {
    std::string out = folder;
    if (!out.empty() && out.back() != '\\' && out.back() != '/') out += '\\';
    return out + name;
}

}  // namespace

AppSettings parse_settings(const std::string& ini) {
    AppSettings s;
    std::istringstream in(ini);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.rfind("mode=", 0) == 0) s.mode = mode_from_key(line.substr(5));
        else if (line.rfind("renderer=", 0) == 0) s.renderer = modules::renderer_from_settings_key(line.substr(9));
        else if (line.rfind("romfs=", 0) == 0) s.romfs = line.substr(6);
        else if (line.rfind("exefs=", 0) == 0) s.exefs = line.substr(6);
        else if (line.rfind("game=", 0) == 0) s.legacy_game = line.substr(5);
    }
    if (s.romfs.empty() && !s.legacy_game.empty()) s.romfs = child(s.legacy_game, "romfs");
    if (s.exefs.empty() && !s.legacy_game.empty()) s.exefs = child(s.legacy_game, "exefs");
    return s;
}

std::string format_settings(const AppSettings& s) {
    return std::string("mode=") + mode_key(s.mode) + "\nrenderer=" + modules::renderer_settings_key(s.renderer) +
           "\nromfs=" + s.romfs + "\nexefs=" + s.exefs + "\n";
}

}  // namespace longshot_xbox
