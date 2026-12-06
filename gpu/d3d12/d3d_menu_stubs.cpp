// (longshot) The Direct3D 12 back end's menu and settings, stubbed: main moved the Insert menu into the Rust game side
// (game/mods) and removed gpu/vk/menu + Dear ImGui, which the D3D12 fork's d3d_menu.cpp / d3d_options.cpp / d3d_ui.cpp
// depended on. The back end still builds and renders without them; the player's rows answer as unset/default. No Direct3D
// and no menu types are needed beyond the seams these headers declare.
#include "d3d_options.h"
#include "d3d_ui.h"

namespace d3d {

int options_answer(int) { return -1; }
void options_gpu(bool) {}
void options_set(int, int) {}
int options_setting(int, MkwVkSetting*) { return 0; }
int options_setting_set(const char*, int, MkwVkSetting*) { return 0; }
std::string options_summary() { return std::string(); }
bool options_xess() { return false; }
bool options_xess_native() { return false; }
bool options_upscaler_off() { return true; }
int options_framegen() { return 0; }
void options_vsync_present(int, const char*, bool, unsigned* sync, bool* tear) {
    if (sync) *sync = 1;
    if (tear) *tear = false;
}
void options_vsync_now(bool, unsigned* sync, bool* tear) {
    if (sync) *sync = 1;
    if (tear) *tear = false;
}
bool options_xell() { return false; }
bool options_framegen_env() { return false; }
bool options_menu_open() { return false; }
void options_note_made_frames(int) {}

void ui_target(ID3D12Resource*, D3D12_CPU_DESCRIPTOR_HANDLE, DXGI_FORMAT) {}
void ui_sent(uint64_t) {}
void menu_start() {}
void menu_window_known() {}
void menu_frame(ID3D12Resource*, D3D12_CPU_DESCRIPTOR_HANDLE, DXGI_FORMAT, uint32_t, uint32_t, uint32_t, uint32_t) {}
void menu_swapchain_made() {}
void menu_prepare_progress(int64_t, int64_t, bool) {}

}  // namespace d3d
