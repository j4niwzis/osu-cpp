// osu.ui.hooks: what the program adds to its tree in the window
// (SKIFF_APP_WINDOW's Hooks, skiff-framework's osu-window-hooks): the game
// ticked at every frame, its input read raw, frames asked for while it
// moves, and the model told what the game is showing.
export module osu.ui.hooks;

import std;
import sdl;
import skiff.app;
import skiff.app.window;
import app;
import osu.ui.model;
import osu.ui.input;
import osu.ui.stage;

export namespace osu::ui {

struct Hooks {
  [[nodiscard]] std::string_view title() const { return "osu!"; }
  [[nodiscard]] std::pair<int, int> window_size() const { return client::App::current().windowSize(); }

  template <class M> void start(M &m) {
    client::App::current().start();
    sync(m);
  }
  // A frame: the game moved on, the model told what it shows, the stage
  // drawn again where the game says its picture moved.
  template <class M> void frame(M &m, double seconds) {
    client::App &game = client::App::current();
    game.tick(seconds);
    sync(m);
    if (game.takeStageMoved())
      if (Stage *stage = Stage::current()) stage->redraw();
  }
  // While something moves (a play, a fade, music's spectrum), a frame as
  // soon as the screen takes one -- or at the game's own limit.
  template <class M> [[nodiscard]] double wake_in(const M &) const { return client::App::current().wakeInMs(); }
  template <class M> [[nodiscard]] skiff::app::window::Frames frames(const M &) const {
    const client::App &game = client::App::current();
    return {.partial_redraw = game.partialRedraw(), .vsync = game.vsync(), .show_fps = game.showFps(), .flash_redraws = false};
  }
  // Input as it came: the game's where it takes it (a play takes all of
  // it; the menus only their own keys), else the scene's.
  template <class M> bool raw_event(M &m, const sdl::SDL_Event &e) {
    client::App &game = client::App::current();
    bool took = false;
    for (const client::Event &one : clientEvents(e)) took = game.input(one) || took;
    if (took) sync(m);
    return took;
  }
  template <class M> void files_given(M &m, std::vector<std::string> paths, bool) {
    client::App::current().importFiles(std::move(paths));
    sync(m);
  }
  template <class M> void focus_changed(M &, bool on) { client::App::current().focusChanged(on); }
  template <class M> void closing(M &) { client::App::current().closing(); }
  template <class M> void backgrounded(M &) { client::App::current().closing(); }

 private:
  // The screen the game is on, into the model where it changed.
  // Each part the game keeps (client::App, which owns what it says), into
  // the model where it changed: the tree follows the game.
  template <class T, class M> static void mirror(M &m, T now) {
    if (*m.template look<T>() != now) (void)m.apply(skiff::model::over<T>(skiff::model::setTo(std::move(now))));
  }
  template <class M> static void sync(M &m) {
    const client::App &game = client::App::current();
    mirror(m, OnScreen{static_cast<Screen>(game.screenIndex())});
    mirror(m, game.deleteAsk());
  }
};

}  // namespace osu::ui
