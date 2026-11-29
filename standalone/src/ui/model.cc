// osu.ui.model: what the window shows, all of it one part of the model --
// Osu, kept where the page says (state<Osu>) -- so that a handler at its
// scope reaches every piece of it: a play started from song select edits
// the screen, the pause and the result in one answer. The game's own
// machinery (maps, music, a play) is the services' (osu.svc.*); what they
// did since is brought in by the window's frame hook (osu.ui.hooks), and
// what the player changes here is taken out to them by it.
export module osu.ui.model;

import std;
import skiff.model;
import client.library;

export namespace osu::ui {

// ---- where the player is ----
enum class Screen : std::uint8_t { kMainMenu, kSongSelect, kPlaying, kResults, kDownload };
struct OnScreen {
  Screen screen = Screen::kMainMenu;
  friend bool operator==(const OnScreen &, const OnScreen &) = default;
};

// ---- song select ----
// A set in the list, as its row shows it: keyed by the set's own key
// (osu::svc::Maps: its archive), which no sort or deletion moves.
struct SetRow {
  std::string key;  // the same as its key in the list: what a press of it sends
  std::string title;
  std::string artist;
  std::string creator;
  int difficulties = 0;
  double starsLow = 0.0, starsHigh = 0.0;
  bool chosen = false;  // the one chosen, lit
  friend bool operator==(const SetRow &, const SetRow &) = default;
};
// A difficulty of the chosen set, keyed by its .osu in the archive.
struct DiffRow {
  std::string key;
  std::string version;
  double stars = 0.0;
  double lengthMs = 0.0;
  double ar = 0.0, cs = 0.0, od = 0.0, hp = 0.0;
  int objects = 0;
  bool chosen = false;
  friend bool operator==(const DiffRow &, const DiffRow &) = default;
};
// What is chosen: a set and one of its difficulties, by their keys.
struct Chosen {
  std::string set;
  std::string diff;
  friend bool operator==(const Chosen &, const Chosen &) = default;
};
// What the list is cut to (osu!'s query: words, and terms like stars>5)
// and ordered by.
struct Search {
  std::string text;
  client::library::Sort sort = client::library::Sort::kTitle;
  friend bool operator==(const Search &, const Search &) = default;
};
// How many there are, and how many the search lets through.
struct Counted {
  std::size_t total = 0;
  std::size_t listed = 0;
  bool loading = true;  // the library not yet read
  friend bool operator==(const Counted &, const Counted &) = default;
};
// The chosen set and difficulty, as the panel beside the list says them.
struct ChosenInfo {
  std::string title;
  std::string artist;
  std::string creator;
  std::string source;
  std::string version;
  double stars = 0.0;
  double lengthMs = 0.0;
  double ar = 0.0, cs = 0.0, od = 0.0, hp = 0.0;
  int objects = 0;
  friend bool operator==(const ChosenInfo &, const ChosenInfo &) = default;
};

// A replay of the chosen difficulty, kept on disk: keyed by its file.
struct ReplayRow {
  std::string key;  // its path
  std::string label;
  std::string grade;
  std::int64_t score = 0;
  int maxCombo = 0;
  int great = 0, ok = 0, meh = 0, miss = 0;
  bool legacyRules = false;
  friend bool operator==(const ReplayRow &, const ReplayRow &) = default;
};

// ---- the beatmap listing (the mirrors) ----
// What the listing is searched for: words, and the category and order
// osu!'s search takes (client::listing's Category and Sort, as ints).
struct Listing {
  std::string query;
  int category = 1;  // client::listing::Category::kLeaderboard, lazer's default
  int sort = 4;      // client::listing::Sort::kRanked
  friend bool operator==(const Listing &, const Listing &) = default;
};
struct ListingState {
  bool searching = false;
  std::size_t found = 0;
  std::string status;
  friend bool operator==(const ListingState &, const ListingState &) = default;
};
// A set the listing found, as its card shows it: keyed by its online id.
struct Found {
  std::string key;
  long setId = 0;
  std::string title, artist, creator, status, source;
  int difficulties = 0;
  double starsLow = 0.0, starsHigh = 0.0;
  double bpm = 0.0;
  long plays = 0, favourites = 0;
  int state = 0;  // client::listing::Entry::St: idle, fetching, done, error
  float progress = 0.0f;
  bool previewing = false;
  friend bool operator==(const Found &, const Found &) = default;
};

// ---- dialogs and panels ----
// Delete the chosen set? Shown where open.
struct DeleteAsk {
  bool open = false;
  std::string set;
  std::string title;
  int difficulties = 0;
  friend bool operator==(const DeleteAsk &, const DeleteAsk &) = default;
};
// The mods a play is played with, as the mod select toggles them.
struct Mods {
  bool easy = false;
  bool noFail = false;
  bool halfTime = false;
  bool hardRock = false;
  bool doubleTime = false;
  bool hidden = false;
  bool autoplay = false;
  friend bool operator==(const Mods &, const Mods &) = default;
};
struct ModsOpen {
  bool open = false;
  friend bool operator==(const ModsOpen &, const ModsOpen &) = default;
};
// One setting, as its row shows it and changes it: its value as a number,
// a switch and a choice at once, so that whichever control its kind shows
// is bound straight to it (client::Settings keeps all three as a float).
struct Setting {
  int section = 0;
  std::string heading;  // its section's name, on the first of each
  std::string label;
  int kind = 0;  // client::SettingKind: slider, toggle, choice
  float value = 0.0f;
  bool on = false;
  int option = 0;
  float low = 0.0f, high = 1.0f, step = 0.0f;
  std::string suffix;
  std::vector<std::string> options;
  std::string shown;  // the value written out, as the panel says it
  friend bool operator==(const Setting &, const Setting &) = default;
};
struct SettingsOpen {
  bool open = false;
  friend bool operator==(const SettingsOpen &, const SettingsOpen &) = default;
};

// The classic artwork offered (osu::svc::SkinOffer): open while asking or
// fetching; what is happening said under it.
struct SkinAsk {
  bool open = false;
  bool downloading = false;
  std::string status;
  friend bool operator==(const SkinAsk &, const SkinAsk &) = default;
};
// The licence the artwork comes under, shown with the offer.
struct Licence {
  std::string text;
  friend bool operator==(const Licence &, const Licence &) = default;
};

// ---- a play ----
// Over the play while it is stopped: paused, or failed.
struct Paused {
  bool open = false;
  bool failed = false;
  int retries = 0;
  float progress = 0.0f;  // through the map, 0..1
  friend bool operator==(const Paused &, const Paused &) = default;
};
// The play just finished, as the results show it.
struct Result {
  std::string title;
  std::string artist;
  std::string version;
  std::string player;
  std::uint64_t score = 0;
  double accuracy = 0.0;  // 0..1
  int maxCombo = 0;
  int great = 0, ok = 0, meh = 0, miss = 0;
  double pp = 0.0;
  double unstableRate = 0.0;
  std::string grade;
  bool failed = false;
  bool replaySaved = false;
  friend bool operator==(const Result &, const Result &) = default;
};

// The video of the play just finished: which size, and how its render goes.
struct Export {
  int preset = 1;  // client::kVideoPresets: 720p, 1080p, 1440p, 4K
  bool busy = false;
  std::string status;
  friend bool operator==(const Export &, const Export &) = default;
};

// ---- around everything ----
// A word in the corner for a while: an import, a deletion, a failure.
struct Notice {
  std::string text;
  std::uint32_t colour = 0xffffffffu;
  double until = 0.0;  // the wall clock's ms it goes at
  friend bool operator==(const Notice &, const Notice &) = default;
};
// What the main menu's logo and the song under it are.
struct NowPlaying {
  std::string title;
  std::string artist;
  friend bool operator==(const NowPlaying &, const NowPlaying &) = default;
};

// All of it: the one part the page keeps.
struct Osu {
  OnScreen screen;
  Chosen chosen;
  Search search;
  Counted counted;
  ChosenInfo info;
  skiff::model::Keyed<std::string, SetRow> sets;
  skiff::model::Keyed<std::string, DiffRow> diffs;
  skiff::model::Keyed<std::string, ReplayRow> replays;
  Listing listing;
  ListingState listingState;
  skiff::model::Keyed<std::string, Found> found;
  DeleteAsk deleteAsk;
  Mods mods;
  ModsOpen modsOpen;
  skiff::model::Keyed<std::string, Setting> settings;
  SettingsOpen settingsOpen;
  SkinAsk skinAsk;
  Licence licence;
  Paused paused;
  Result result;
  Export exporting;
  Notice notice;
  NowPlaying nowPlaying;
};

}  // namespace osu::ui
