#pragma once

#include <array>

/// \brief the icons the workbench draws, code points of the windows icon font (segoe fluent icons)
///
/// every icon here is baked into the font atlas at start-up, so a plugin can use any of them;
/// a new icon has to be added to `all_icons` as well
namespace Icon
{
// navigation
constexpr char16_t layers = 0xE81E;
constexpr char16_t shading = 0xE7A1;
constexpr char16_t tile_grid = 0xF0E2;
constexpr char16_t lighting = 0xE793;
constexpr char16_t circulation = 0xE895;
constexpr char16_t animation = 0xE786;
constexpr char16_t eye = 0xE890;
constexpr char16_t camera = 0xE714;
constexpr char16_t flag = 0xE7C1;
constexpr char16_t merge = 0xEA3C;
constexpr char16_t translate = 0xF2B7;
constexpr char16_t checklist = 0xE9D5;
constexpr char16_t music = 0xE8D6;
constexpr char16_t volume = 0xE767;

// actions
constexpr char16_t add = 0xE710;
constexpr char16_t remove = 0xE74D;
constexpr char16_t move_up = 0xE74A;
constexpr char16_t move_down = 0xE74B;
constexpr char16_t save = 0xE74E;
constexpr char16_t save_as = 0xE792;
constexpr char16_t open = 0xE838;
constexpr char16_t new_file = 0xE7C3;
constexpr char16_t refresh = 0xE72C;
constexpr char16_t reset = 0xE7A7;
constexpr char16_t apply = 0xE73E;
constexpr char16_t package = 0xE7B8;
constexpr char16_t search = 0xE721;
constexpr char16_t cancel = 0xE711;
constexpr char16_t folder_sync = 0xE8F7;
constexpr char16_t download = 0xE896;

// playback
constexpr char16_t play = 0xE768;
constexpr char16_t pause = 0xE769;
constexpr char16_t stop = 0xE71A;
constexpr char16_t record = 0xE7C8;
constexpr char16_t previous = 0xE892;
constexpr char16_t next = 0xE893;

// platforms the game is built for
constexpr char16_t build = 0xE90F;
constexpr char16_t desktop = 0xE770;
constexpr char16_t terminal = 0xE756;
constexpr char16_t globe = 0xE774;
constexpr char16_t game_controller = 0xE7FC;

// files
constexpr char16_t folder = 0xE8B7;
constexpr char16_t parent_folder = 0xE752;
constexpr char16_t image = 0xE8B9;
constexpr char16_t document = 0xE8A5;

// appearance
constexpr char16_t light_mode = 0xE706;
constexpr char16_t dark_mode = 0xE708;
constexpr char16_t system_mode = 0xE7F4;
constexpr char16_t settings = 0xE713;

// status
constexpr char16_t success = 0xE930;
constexpr char16_t warning = 0xE7BA;
constexpr char16_t error = 0xE783;
constexpr char16_t information = 0xE946;
constexpr char16_t pending = 0xEA3A;
constexpr char16_t history = 0xE81C;

constexpr std::array all_icons{
   layers,      shading,    tile_grid, lighting,        circulation, animation,   eye,      camera,  flag,
   merge,       add,        remove,    move_up,         move_down,   save,        save_as,  open,    new_file,
   refresh,     reset,      apply,     package,         search,      cancel,      play,     pause,   stop,
   previous,    next,       folder,    parent_folder,   image,       document,    success,  warning, error,
   information, light_mode, dark_mode, system_mode,     translate,   folder_sync, pending,  history, build,
   desktop,     terminal,   globe,     game_controller, checklist,   music,       download, record,  settings,
   volume,
};
}  // namespace Icon
