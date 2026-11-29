// The program in skiff's window: its tree (osu::ui::page) and what it adds
// (osu::ui::Hooks), under a name of its own -- main.cc reads the command
// line and makes the game first, then hands over to it here.
import std;
import skiff.app.window;
import osu.ui.page;
import osu.ui.hooks;
#include <skiff/app_window.h>
SKIFF_APP_WINDOW_AS(osu_window_main, osu::ui::page, osu::ui::Hooks)
