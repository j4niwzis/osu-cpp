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
import client.video;
import client.videoexport;
import client.hitsoundmix;
import client.util;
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

  // The play just finished (or watched), rendered to a video of this size
  // in the background: under the user's data folder, videos/, its name the
  // replay's or the difficulty's. Empty: it started; else why not.
  [[nodiscard]] std::string exportVideo(int width, int height) {
    if (fExporter.active()) return "a video is already being rendered";
    Play &play = *fPlay;
    const osu::Beatmap *map = play.map();
    if (map == nullptr || !play.set() || play.recorded().empty()) return "nothing to export: no play recorded";
    client::ReplayVideoExporter::Request request;
    request.fOptions.fWidth = width;
    request.fOptions.fHeight = height;
    request.fOptions.fFps = 60;
    const std::string stem = !play.replayPath().empty() ? play.replayPath().stem().string()
                                                        : std::filesystem::path(play.file()).stem().string();
    std::string safe;
    for (const char c : stem) safe.push_back(static_cast<unsigned char>(c) < 0x20 || c == '/' || c == '\\' || c == ':' || c == '\'' ? '_' : c);
    std::error_code ec;
    const auto folder = platform::system::applicationDataPath() / "videos";
    std::filesystem::create_directories(folder, ec);
    request.fOptions.fOutput = folder / std::format("{}-{}x{}.mp4", safe, width, height);
    // The song, with the hits mixed in as they were played.
    if (!map->fMeta.fAudioFilename.empty()) {
      const auto bytes = play.set()->findFile(map->fMeta.fAudioFilename);
      if (!bytes.empty()) {
        const auto temporary = std::filesystem::temp_directory_path(ec);
        const auto audioPath = temporary / std::filesystem::path(map->fMeta.fAudioFilename).filename();
        {
          std::ofstream out(audioPath, std::ios::binary);
          out.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        }
        request.fOptions.fAudio = audioPath;
        const float master = fSettings.value("master");
        if (const auto mixed = client::mixReplayAudio(bytes, client::detail::fileExtension(map->fMeta.fAudioFilename), *map,
                                                      play.recorded(), play.mods(), play.rules(), *play.set(), *fSkin,
                                                      master * fSettings.value("music"), master * fSettings.value("effect"),
                                                      temporary / (safe + "-mixed.wav")))
          request.fOptions.fAudio = *mixed;
      }
    }
    // Slider bodies at the video's scale, on the CPU, where its frames are drawn.
    const float scale = 0.8f * std::min(static_cast<float>(width) / static_cast<float>(osu::kPlayfieldWidth),
                                        static_cast<float>(height) / static_cast<float>(osu::kPlayfieldHeight));
    fSkin->precomputeSliderBodies(*map, play.combo(), scale, {});
    request.fMap = *map;
    request.fCombo = play.combo();
    request.fEvents = play.recorded();
    request.fMods = play.mods();
    request.fRules = play.rules();
    request.fSkin = fSkin.get();
    request.fFont = fUiFont;
    request.fDisplayFont = fDisplayFont;
    request.fCursorSize = fSettings.value("cursorsize");
    request.fDim = fSettings.value("dim");
    request.fHitLighting = fSettings.flag("hitlighting");
    request.fShowCursor = fSettings.flag("cursor");
    request.fCursorTrail = fSettings.flag("cursortrail");
    request.fAttributes = play.attributes();
    for (const auto &info : play.set()->fBeatmaps) {
      if (info.fMeta.fBackground.empty()) continue;
      if (const auto bytes = play.set()->findFile(info.fMeta.fBackground); !bytes.empty()) {
        request.fBackground = client::loadImage(bytes);
        break;
      }
    }
    std::println(std::cerr, "[export] writing {}", request.fOptions.fOutput.string());
    return fExporter.start(std::move(request));
  }
  // How the render is going: none when nothing is being rendered. A
  // finished one is said once, and let go.
  [[nodiscard]] std::optional<client::ReplayVideoExporter::Status> exportStatus() {
    if (!fExporter.active()) return std::nullopt;
    auto status = fExporter.status();
    if (status.fFinished) fExporter.clearFinished();
    return status;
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
  client::ReplayVideoExporter fExporter;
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
