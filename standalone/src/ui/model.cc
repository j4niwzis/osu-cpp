// osu.ui.model: the parts of the model the window's tree keeps (state<T>),
// each beside what reads it. The game itself -- maps, audio, the play -- is
// not here: it is client::App's, and the model says only what the tree shows.
// client::App imports this too: it keeps these parts as it sees them, and the
// window's hooks copy each into the model where it changed (Hooks::sync).
export module osu.ui.model;

import std;

export namespace osu::ui {

// Which screen is up: the one the client is on (client::App's State, in
// the tree's terms). The game moves it; the tree shows the screen it says.
enum class Screen : std::uint8_t { kMainMenu, kSongSelect, kDownload, kPlaying, kPaused, kResults };
struct OnScreen {
  Screen screen = Screen::kMainMenu;
  friend bool operator==(const OnScreen &, const OnScreen &) = default;
};

// The picture the game draws itself has moved: counted, so that what draws
// it (the stage) is drawn again.
struct StageMoved {
  std::uint64_t count = 0;
  friend bool operator==(const StageMoved &, const StageMoved &) = default;
};

// The delete dialog: what it asks about, shown where open. The game opens
// it (client::App, which owns the deletion) and closes it.
struct DeleteAsk {
  bool open = false;
  std::string title;
  std::size_t difficulties = 0;
  friend bool operator==(const DeleteAsk &, const DeleteAsk &) = default;
};

}  // namespace osu::ui
