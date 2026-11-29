// osu.ui.events: what the screens send. A press says what the player
// wants -- a screen, a set, a play -- and the page's one scope (state<Osu>,
// osu.ui.page) answers it. What only moves the interface is answered there
// at once with an edit of the model; what needs the game -- a play begun,
// a set deleted -- is asked of the window's hooks (asks()), which hold the
// whole model and the game together, and do it before the next frame, as
// they do the same asked from the keyboard.
export module osu.ui.events;

import std;
import osu.ui.model;

export namespace osu::ui {

// ---- answered in the page, as edits ----
struct GoTo {
  Screen screen = Screen::kMainMenu;
};
struct ChooseSet {
  std::string key;
};
struct ChooseDiff {
  std::string key;
};
struct OpenSettings {};
struct CloseSettings {};
struct OpenMods {};
struct CloseMods {};
struct AskDelete {};
struct CancelDelete {};

// A card of the listing: its set downloaded, its preview played or stopped.
struct DownloadSet {
  long setId = 0;
};
struct PreviewSet {
  long setId = 0;
};
// A kept replay of the chosen difficulty, watched.
struct WatchReplay {
  std::string path;
};

// ---- asked of the hooks: the game does them ----
enum class Ask : std::uint8_t {
  kPlay,           // the chosen difficulty, played
  kRetry,          // the same again, from its start
  kPause,
  kResume,
  kQuitPlay,       // back to song select from a play
  kLeaveResults,   // back to song select from the results
  kWatchReplay,    // the replay just saved, played back
  kConfirmDelete,  // the set the dialog asks about, deleted
  kRandomSet,
  kNextSet,
  kPreviousSet,
  kQuit,           // the window closed
  kSearchListing,  // the listing searched for what it says now
  kMoreListing,    // the next page of it
  kWatchAsked,     // the replay replayAsked() names, watched
  kSkinDownload,   // the classic artwork fetched
  kSkinDecline,    // and not, ever
  kExportVideo,    // the play just finished, rendered to a video
};
// What is asked and not yet done: done by the hooks before the next frame.
[[nodiscard]] inline std::vector<Ask> &asks() {
  static std::vector<Ask> kept;
  return kept;
}
// Sent by a button: the ask, queued.
struct Asked {
  Ask ask = Ask::kPlay;
};
inline void ask(Ask what) { asks().push_back(what); }
// The replay a WatchReplay asked for, until the hooks take it.
[[nodiscard]] inline std::string &replayAsked() {
  static std::string kept;
  return kept;
}

}  // namespace osu::ui
