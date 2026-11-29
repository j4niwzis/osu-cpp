// osu.svc.game: the game behind the window, all of it in one place: what
// the command line asked for, the settings, the skin, the fonts, the audio
// device, the maps, the music under the menus, the play, the replays kept.
// One of each for the run (game()); the interface's handlers and the
// window's hooks ask it, and nothing here knows they exist.
export module osu.svc.game;

import std;
import osu;
import skia;
import skin;
import archive;
import platform.system;
import platform.clock;
import platform.capabilities;
import platform.web_runtime;
import platform.audio_engine;
import client.settings;
import client.fonts;
import client.replaycache;
import client.playresult;
import client.http;
import client.listing;
import client.mirrors;
import osu.svc.maps;
import osu.svc.music;
import osu.svc.play;
import osu.svc.skin_offer;

export namespace osu::svc {

// What the command line said.
struct Launch {
  std::optional<osu::BeatmapSet> set;  // a beatmap to open straight into song select
  osu::ModSet mods = osu::mod::kNone;
  bool autoplay = false;
  std::filesystem::path replay;        // a replay to watch of the given beatmap
  bool record = false;                 // keep the replay whatever the setting says
  std::filesystem::path skin;
  bool profile = false;
  bool offerSkinDownload = false;
};

// A short word in the corner (lazer's notifications): an import done, a
// set deleted, something that failed.
struct Notice {
  std::string text;
  std::uint32_t colour = 0xffffffffu;
};

class Game {
 public:
  // What the run is, before there is a window.
  void configure(Launch launch) {
    fLaunch = std::move(launch);
    fMods = fLaunch.mods;
    fSkin = std::make_unique<client::Skin>(fLaunch.skin);
    fPlay = std::make_unique<Play>(fAudio, *fSkin, fSettings);
    fSkinOffer.configure(fLaunch.skin, fLaunch.offerSkinDownload);
    fSettings.load(platform::system::mapsDirectory().parent_path() / "settings.json");
  }
  // Everything that needs the window to be up: the fonts (the scene's text
  // is drawn in them too), the maps, the replays.
  void start() {
    if (fStarted) return;
    fStarted = true;
    auto fonts = client::loadClientFonts(20.0f);
    fUiFont = std::move(fonts.fUi);
    fDisplayFont = std::move(fonts.fDisplay);
    fPlay->useFonts(&fUiFont, &fDisplayFont);
    fSettings.load(platform::system::mapsDirectory().parent_path() / "settings.json");  // a browser's storage answers by now
    fMaps.open(std::exchange(fLaunch.set, std::nullopt));
    fReplays.load(fMaps.dir().parent_path() / "replay-index.json");
    fReplays.refresh(fMaps.replayDir());
    // The beatmap listing's mirrors: what they cannot do for themselves is
    // the game's -- saying so, knowing what is here already, listing what
    // they fetched, stepping the menu music aside for a preview.
    fMirrors.setPreferred(static_cast<std::size_t>(std::max(0, fSettings.choice("mirror"))));
    fMirrors.configure(
        client::mirrors::Mirrors::Hooks{
            .fNotify = [this](std::string text, skia::SkColor colour) { this->notify(std::move(text), colour); },
            .fOwned = [this](long id) { return fMaps.owns(id); },
            .fImport = [this](const std::filesystem::path &path) { return fMaps.adopt(path).has_value(); },
            .fEntryChanged = [this](int) { ++fFoundRevision; },
            .fSearchStarted = [this] { ++fFoundRevision; },
            .fGain = [this] { return fSettings.value("master") * fSettings.value("music") * platform::sound::kMusicHeadroom; },
            .fMusicPlaying = [this] { return !fMusic.playing().empty(); },
            .fDuck = [this] { fMusic.hold(true); },
            .fRestore = [this] { fMusic.hold(false); },
            .fSync = [] { platform::web::syncMapStorage(); },
        },
        fMaps.dir());
    this->applyVolumes();
  }
  // The network's answers taken in (searches, covers, downloads, previews):
  // at every frame.
  void tickNetwork() {
    if (client::http::poll() > 0) ++fFoundRevision;
    fMirrors.pollProgress();
    fMirrors.pollPreview();
    fMirrors.pollSearchRetry();
  }
  [[nodiscard]] client::mirrors::Mirrors &mirrors() noexcept { return fMirrors; }
  // Moves when what the listing found, or the state of one of its cards, did.
  [[nodiscard]] std::uint64_t foundRevision() const noexcept { return fFoundRevision; }
  void touchFound() noexcept { ++fFoundRevision; }
  [[nodiscard]] bool started() const noexcept { return fStarted; }
  [[nodiscard]] const Launch &launch() const noexcept { return fLaunch; }

  [[nodiscard]] client::Settings &settings() noexcept { return fSettings; }
  [[nodiscard]] client::Skin &skin() noexcept { return *fSkin; }
  [[nodiscard]] Maps &maps() noexcept { return fMaps; }
  [[nodiscard]] Music &music() noexcept { return fMusic; }
  [[nodiscard]] Play &play() noexcept { return *fPlay; }
  [[nodiscard]] client::ReplayIndex &replays() noexcept { return fReplays; }
  [[nodiscard]] SkinOffer &skinOffer() noexcept { return fSkinOffer; }
  [[nodiscard]] skia::SkFont &uiFont() noexcept { return fUiFont; }
  [[nodiscard]] skia::SkFont &displayFont() noexcept { return fDisplayFont; }
  [[nodiscard]] std::mt19937 &rng() noexcept { return fRng; }

  // Kept on disk, and flushed where a browser keeps it in memory until told.
  void saveSettings() {
    fSettings.save();
    if constexpr (platform::capabilities::kBrowser) platform::web::syncMapStorage();
  }
  // The volumes as the settings have them, wherever something plays.
  void applyVolumes() {
    const float master = fSettings.value("master");
    fMusic.setGain(master * fSettings.value("music") * platform::sound::kMusicHeadroom);
    fPlay->judgements().setGain(master * fSettings.value("effect") * platform::sound::kEffectHeadroom);
    fMirrors.setVolume(master * fSettings.value("music") * platform::sound::kMusicHeadroom);
  }

  // A play of a difficulty of a set: the music under the menus stopped, the
  // set loaded (waited for: a play cannot begin without it). False: it
  // could not be.
  bool startPlay(const std::string &setKey, const std::string &file, int retries, std::filesystem::path replay = {},
                 bool legacyRules = false) {
    auto set = fMaps.setNow(setKey);
    if (!set) return false;
    fMusic.stop();
    fMirrors.forgetPreview();
    PlayRequest request{.set = std::move(set),
                        .file = file,
                        .mods = fMods,
                        .autoplay = fLaunch.autoplay || fAutoplay,
                        .replay = std::move(replay),
                        .legacyRules = legacyRules,
                        .retries = retries};
    if (!fPlay->begin(std::move(request))) {
      this->notify("That difficulty could not be read", 0xffff6e6eu);
      return false;
    }
    return true;
  }
  // The play over: its result, its replay kept (played, not watched, where
  // the setting or --record asks), the console told.
  client::PlayResult finishPlay() {
    client::PlayResult result = fPlay->result();
    fPlay->printResult();
    if (!fPlay->watchingReplay() && (fLaunch.record || fSettings.flag("savereplay"))) {
      if (auto saved = fPlay->saveReplay(fMaps.replayDir())) fReplays.add(*saved, fPlay->legacyRules() ? 1 : 0);
    }
    fPlay->end();
    return result;
  }

  // Mods and autoplay, as the mod select leaves them.
  [[nodiscard]] osu::ModSet mods() const noexcept { return fMods; }
  void setMods(osu::ModSet mods) noexcept { fMods = mods; }
  [[nodiscard]] bool autoplay() const noexcept { return fAutoplay; }
  void setAutoplay(bool on) noexcept { fAutoplay = on; }

  void notify(std::string text, std::uint32_t colour = 0xffffffffu) { fNotices.push_back({std::move(text), colour}); }
  [[nodiscard]] std::vector<Notice> takeNotices() { return std::exchange(fNotices, {}); }

  // The window going away: a play still on still reports, and is kept
  // where it would have been.
  void closing() {
    if (fPlay && fPlay->live()) {
      fPlay->printResult();
      if (fLaunch.record) (void)fPlay->saveReplay(fMaps.replayDir());
      fPlay->end();
    }
    this->saveSettings();
    fReplays.save();
    if (fSkin) fSkin->forgetPrecomputedBodies();
  }

 private:
  Launch fLaunch;
  client::Settings fSettings;
  std::unique_ptr<client::Skin> fSkin;
  platform::sound::AudioPlayer fAudio;
  Maps fMaps;
  Music fMusic{fAudio};
  std::unique_ptr<Play> fPlay;
  client::ReplayIndex fReplays;
  client::mirrors::Mirrors fMirrors;
  std::uint64_t fFoundRevision = 0;
  SkinOffer fSkinOffer;
  skia::SkFont fUiFont, fDisplayFont;
  std::mt19937 fRng{std::random_device{}()};
  osu::ModSet fMods = osu::mod::kNone;
  bool fAutoplay = false;
  std::vector<Notice> fNotices;
  bool fStarted = false;
};

// The one for the run.
[[nodiscard]] inline Game &game() {
  static Game kept;
  return kept;
}

}  // namespace osu::svc
