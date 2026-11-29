// osu.ui.page: the window's tree. Under everything, the stage the game draws
// itself; over it, the screen that is up, as its own nodes (each screen's
// module; added as the screens move over from the game's own drawing).
export module osu.ui.page;

import std;
import skiff.app;
import osu.ui.model;
import osu.ui.stage;

export namespace osu::ui {

inline auto page() {
  using namespace skiff::ui;
  return state<OnScreen>(column(vbox(0.0f, {.fill = true}), Stage{}));
}

}  // namespace osu::ui
