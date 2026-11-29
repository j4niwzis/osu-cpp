// osu.ui.model: what the window's tree shows, kept in its model -- the one
// place the interface's state lives (state<T> where the tree says it). The
// game's own machinery (maps, audio, a play) is the services' (osu.svc.*);
// a handler asks a service and answers with edits of these parts, and the
// window's frame hook brings what the services did since into them.
export module osu.ui.model;

import std;
import skiff.model;
import client.library;

export namespace osu::ui {

// ---- where the player is ----
enum class Screen : std::uint8_t { kMainMenu, kSongSelect, kDownload, kPlaying, kResults };
struct OnScreen {
  Screen screen = Screen::kMainMenu;
  friend bool operator==(const OnScreen &, const OnScreen &) = default;
};

// ---- song select ----
// A set in the list, as its row shows it; keyed by its place in the library.
struct SetRow {
  int set = -1;
  std::string title;
  std::string artist;
  std::string creator;
  int difficulties = 0;
  double starsLow = 0.0, starsHigh = 0.0;
  friend bool operator==(const SetRow &, const SetRow &) = default;
};
// A difficulty of the chosen set.
struct DiffRow {
  int diff = -1;
  std::string version;
  double stars = 0.0;
  double lengthSeconds = 0.0;
  double bpm = 0.0;
  friend bool operator==(const DiffRow &, const DiffRow &) = default;
};
// What is chosen: a set and one of its difficulties (-1: nothing yet).
struct Chosen {
  int set = -1;
  int diff = -1;
  friend bool operator==(const Chosen &, const Chosen &) = default;
};
// What the list is cut to and ordered by.
struct Search {
  std::string text;
  client::library::Sort sort = client::library::Sort::kTitle;
  friend bool operator==(const Search &, const Search &) = default;
};
// The sets the search lets through, in order, and the chosen set's
// difficulties: what song select lists.
struct Lists {
  skiff::model::Keyed<int, SetRow> sets;
  skiff::model::Keyed<int, DiffRow> diffs;
};
// The chosen set's own words, for the panel beside the list.
struct ChosenInfo {
  std::string title;
  std::string artist;
  std::string creator;
  std::string source;
  friend bool operator==(const ChosenInfo &, const ChosenInfo &) = default;
};

// ---- dialogs ----
// Delete the chosen set? Shown where open.
struct DeleteAsk {
  bool open = false;
  int set = -1;
  std::string title;
  std::size_t difficulties = 0;
  friend bool operator==(const DeleteAsk &, const DeleteAsk &) = default;
};

// ---- a play ----
struct Paused {
  bool open = false;
  int retries = 0;
  float progress = 0.0f;  // 0..1 through the playable part
  friend bool operator==(const Paused &, const Paused &) = default;
};
// The play just finished, as results show it.
struct Result {
  std::string title;
  std::string version;
  std::int64_t score = 0;
  double accuracy = 0.0;  // 0..1
  int maxCombo = 0;
  int great = 0, ok = 0, meh = 0, miss = 0;
  std::string grade;      // SS, S, A, B, C, D
  bool failed = false;
  friend bool operator==(const Result &, const Result &) = default;
};

// ---- settings ----
// What the settings panel changes; the frame hook keeps it on disk and
// applies it where it changed.
struct Prefs {
  bool vsync = true;
  bool showFps = false;
  bool partialRedraw = true;
  int fpsLimit = 0;             // 0: none
  double musicVolume = 0.8;     // 0..1
  double effectsVolume = 0.8;   // 0..1
  double backgroundDim = 0.7;   // 0..1
  double audioOffsetMs = 0.0;
  bool autoplay = false;
  friend bool operator==(const Prefs &, const Prefs &) = default;
};
struct SettingsOpen {
  bool open = false;
  friend bool operator==(const SettingsOpen &, const SettingsOpen &) = default;
};

// ---- the stage under it all ----
// The picture the game draws itself (backgrounds, gameplay) moved: counted,
// so that what draws it is drawn again.
struct StageMoved {
  std::uint64_t count = 0;
  friend bool operator==(const StageMoved &, const StageMoved &) = default;
};

}  // namespace osu::ui
