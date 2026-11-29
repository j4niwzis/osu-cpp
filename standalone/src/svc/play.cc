// osu.svc.play: a play of one difficulty, from its load to its result,
// without a screen around it. The map, the engine judging it, the clock
// the music keeps, the player's input turned into the engine's (or a
// replay's, or the autoplay's), what is recorded of it, and the picture
// of it -- the playfield and the HUD, drawn by client::GameplayView onto
// whatever canvas the window's node hands over. What happens before and
// after (which map, the pause menu, the results) is the interface's.
export module osu.svc.play;

import std;
import osu;
import skia;
import skin;
import archive;
import platform.clock;
import platform.capabilities;
import platform.input;
import platform.audio_engine;
import client.input;
import client.timing;
import client.util;
import client.settings;
import client.gameplayview;
import client.judgements;
import client.playresult;

export namespace osu::svc {

// What a play is asked to be.
struct PlayRequest {
  std::shared_ptr<osu::BeatmapSet> set;
  std::string file;            // the difficulty's .osu in the set
  osu::ModSet mods = osu::mod::kNone;
  bool autoplay = false;       // the map playing itself
  std::filesystem::path replay;  // or a replay driving it
  bool legacyRules = false;    // the rules this client played by before 2026
  int retries = 0;             // plays of this map since it was chosen
};

// What the frame's picture is drawn with: the settings it reads, fresh.
struct PlayLook {
  float cursorSize = 1.0f;
  float dim = 0.7f;
  bool hitLighting = true;
  bool showCursor = true;
  bool cursorTrail = true;
  bool noGlow = false;
  bool profile = false;
};

class Play {
 public:
  Play(platform::sound::AudioPlayer &audio, client::Skin &skin, client::Settings &settings)
      : fAudio(audio), fSkin(skin), fSettings(settings) {}

  // Loaded and ready, waiting for its first frame: the clock starts once
  // that frame is on screen (draw), so nothing of the load is charged to
  // the map. False: the difficulty could not be read.
  bool begin(PlayRequest request) {
    this->end();
    if (!request.set) return false;
    const auto info = std::ranges::find(request.set->fBeatmaps, request.file, &osu::BeatmapInfo::fFilename);
    if (info == request.set->fBeatmaps.end()) return false;
    try {
      fMap.emplace(client::loadBeatmap(*request.set, *info));
    } catch (const std::exception &e) {
      std::println(std::cerr, "[play] {}: {}", request.file, e.what());
      fMap.reset();
      return false;
    }
    fSet = request.set;
    fFile = request.file;
    fMods = request.mods;
    fRetries = request.retries;
    fReplayPath = request.replay;
    fAutoplay = request.autoplay || !fReplayPath.empty();
    // A positive offset brings the map earlier against the music, as osu!'s
    // does; held for the whole attempt so a replay and its input share one clock.
    fOffsetMs = fSettings.value("offset");

    osu::RuleSet rules = request.legacyRules || fSettings.choice("rules") == 1 ? osu::RuleSet::kLegacyClient : osu::RuleSet::kLazer;
    std::optional<osu::ReplayData> replay;
    if (!fReplayPath.empty()) {
      rules = request.legacyRules ? osu::RuleSet::kLegacyClient : osu::RuleSet::kLazer;
      std::ifstream file(fReplayPath, std::ios::binary);
      std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
      try {
        replay = osu::decodeReplay(bytes);
        fMods = replay->fMods;  // the engine, the stars and the clock all play by the replay's mods
        if (replay->fLegacyFormat) rules = osu::RuleSet::kLegacyClient;
      } catch (const std::exception &) {
        replay.reset();
      }
    }
    fEngine.emplace(*fMap, fMods, rules);
    fAttributes = osu::calculateStars(*fMap, fMods, nullptr, std::numeric_limits<double>::infinity(), osu::StarAlgorithm::kRanked);
    fAttributes.fMaxCombo = fEngine->maxAchievableCombo();
    fAttributes.fLargeTicks = fEngine->maximumStatistics().fLargeTick;
    fCombo = osu::buildComboInfo(*fMap);
    fSkin.setComboColors(fMap->fComboColors);
    fBodiesKey.clear();  // built at the first frame, against its canvas

    fAutoplayEvents.clear();
    fRecorded.clear();
    fAutoplayAt = 0;
    if (replay) {
      fAutoplayEvents = std::move(replay->fEvents);
      fRecorded = fAutoplayEvents;  // a watched replay is its own recording; never saved again
    } else if (fAutoplay && fReplayPath.empty()) {
      fAutoplayEvents = osu::buildAutoplay(*fMap, fMods);
    }

    fView.reset();
    fJudgements.reset();
    fHeld = 0;
    fHasRawPrev = false;
    fCursor = fVirtualCursor = osu::kPlayfieldCenter;
    if (!fMap->fMeta.fAudioFilename.empty()) {
      const auto bytes = fSet->findFile(fMap->fMeta.fAudioFilename);
      if (!bytes.empty()) fAudio.load(bytes, client::detail::fileExtension(fMap->fMeta.fAudioFilename));
    }
    fAudio.setLooping(false);
    fView.setBackground(nullptr);
    if (!fMap->fMeta.fBackground.empty()) {
      const auto bytes = fSet->findFile(fMap->fMeta.fBackground);
      if (!bytes.empty()) fView.setBackground(client::loadImage(bytes));
    }
    fBackgroundScaled = false;
    fView.invalidate();
    fAwaitingFirstFrame = true;
    fPaused = false;
    fLive = true;
    fSavedReplay.clear();
    return true;
  }

  // Over: the music stopped, the sounds it played told to the console.
  void end() {
    if (!fLive) return;
    fJudgements.reportSounds();
    fAudio.stop();
    fLive = false;
    fPaused = false;
  }

  [[nodiscard]] bool live() const noexcept { return fLive; }
  [[nodiscard]] bool paused() const noexcept { return fPaused; }
  [[nodiscard]] bool autoplay() const noexcept { return fAutoplay; }
  [[nodiscard]] bool watchingReplay() const noexcept { return !fReplayPath.empty(); }
  [[nodiscard]] int retries() const noexcept { return fRetries; }
  [[nodiscard]] const std::shared_ptr<osu::BeatmapSet> &set() const noexcept { return fSet; }
  [[nodiscard]] const std::string &file() const noexcept { return fFile; }
  [[nodiscard]] osu::ModSet mods() const noexcept { return fMods; }
  [[nodiscard]] const osu::Beatmap *map() const noexcept { return fMap ? &*fMap : nullptr; }

  void pause() {
    if (!fLive || fPaused) return;
    fPausedNow = this->now();
    fAudio.pause();
    fPaused = true;
  }
  void resume() {
    if (!fLive || !fPaused) return;
    fAudio.resume();
    // Without a timeline from the device the game time is wall time since
    // the play began, which does not stop for a pause menu: put it back.
    if constexpr (!platform::capabilities::kAudioProvidesTimeline) {
      fStartMs = platform::clock::milliseconds() + fOffsetMs - fPausedNow;
    }
    // Anchored where the music is, not where the clock had got to: the
    // clock runs ahead of what was heard by up to a sync interval.
    const double at = fAudio.playing() ? fAudio.positionSec() * 1000.0 + fOffsetMs : fPausedNow;
    fClock.reset(platform::clock::milliseconds(), at);
    fLastSyncWall = std::numeric_limits<double>::lowest();
    fView.invalidate();
    fPaused = false;
  }

  // The map's time now: zero until its first frame has been shown, frozen
  // while paused, the music's (extrapolated between asking it) otherwise.
  [[nodiscard]] double now() {
    if (fAwaitingFirstFrame) return 0.0;
    if (fPaused) return fPausedNow;
    const double wall = platform::clock::milliseconds();
    if constexpr (!platform::capabilities::kAudioProvidesTimeline) {
      return wall - fStartMs + fOffsetMs;
    } else {
      if (wall - fLastSyncWall >= kClockSyncMs) {
        fLastSyncWall = wall;
        if (fAudio.playing()) fClock.sync(wall, fAudio.positionSec() * 1000.0 + fOffsetMs);
      }
      return fClock.sample(wall);
    }
  }
  // An instant of the wall clock on the map's timeline: when an event
  // physically happened, judged then, whenever the frame got to it.
  [[nodiscard]] double timeOf(double wallMs) {
    if (fAwaitingFirstFrame) return 0.0;
    if constexpr (platform::capabilities::kAudioProvidesTimeline) {
      return fClock.sample(wallMs);
    } else {
      return wallMs - fStartMs + fOffsetMs;
    }
  }

  // Through the last object and a second past it.
  [[nodiscard]] bool over() {
    return fLive && !fPaused && fEngine->finished() && this->now() > fMap->lastObjectEndTime() + 1000.0;
  }
  [[nodiscard]] bool failed() const { return fLive && fEngine && fEngine->failed(); }
  // How far through the map, 0..1.
  [[nodiscard]] float progress() {
    if (!fMap) return 0.0f;
    const double end = std::max(1.0, fMap->lastObjectEndTime());
    return static_cast<float>(std::clamp(this->now() / end, 0.0, 1.0));
  }

  // A frame's worth of the play: the autoplay's or the replay's input up to
  // now given to the engine, the engine moved to now, its judgements turned
  // into what is shown and heard.
  void step() {
    if (!fLive || fPaused) return;
    const double now = this->now();
    if (fAutoplay) {
      while (fAutoplayAt < fAutoplayEvents.size() && fAutoplayEvents[fAutoplayAt].fTime <= now) {
        const osu::InputEvent &event = fAutoplayEvents[fAutoplayAt++];
        fEngine->submit(event);
        if (fReplayPath.empty()) fRecorded.push_back(event);
        if (event.fAction == osu::InputAction::kMove) {
          fCursor = event.fPos;
          fView.addTrailPoint(fCursor, event.fTime);
        }
      }
    }
    fEngine->advance(now);
    fJudgements.process(now, *fEngine, *fMap, fCombo, fView, *fSet, fSkin);
  }

  // The play drawn into a box of this size at the canvas's origin. The
  // first frame of a play builds what it draws with (slider bodies, at
  // this scale, on this canvas's device) and then starts the clock.
  void draw(skia::SkCanvas *canvas, float width, float height, const PlayLook &look) {
    if (!fLive || canvas == nullptr) return;
    this->layout(width, height);
    this->buildBodies(canvas);
    client::GameplayView::Ctx c = this->context(canvas, look);
    if (!fBackgroundScaled) {
      fView.preScaleBackground(c);
      fBackgroundScaled = true;
    }
    fView.render(c, this->now());
    if (fAwaitingFirstFrame) {
      fAwaitingFirstFrame = false;
      fStartMs = platform::clock::milliseconds();
      fClock.reset(fStartMs, fOffsetMs);
      fLastSyncWall = std::numeric_limits<double>::lowest();
      fAudio.play();
    }
  }
  // The rectangle the pause button answers in, in the box drawn into.
  [[nodiscard]] bool onPauseButton(float x, float y) const {
    return client::GameplayView::pauseButtonHitBounds(static_cast<int>(fWidth), static_cast<int>(fHeight), this->uiScale())
        .contains(x, y);
  }

  // The player's hands, while playing (not watching): the pointer at a
  // place in the box, and the four buttons (Z, X, Space; the mouse's two).
  void pointer(float x, float y, double wallMs) {
    if (!fLive || fPaused || fAutoplay) return;
    fCursor = this->cursorAt(x, y);
    const double at = this->timeOf(wallMs);
    this->submit({at, fCursor, osu::InputAction::kMove});
    fView.addTrailPoint(fCursor, at);
  }
  // A button held or let go. Each press is a hit attempt of its own; a
  // release reaches the engine only when the last held button goes up, so
  // a slider held through overlapping taps is still held.
  void button(int which, bool down, double wallMs) {
    if (!fLive || fPaused || fAutoplay || which < 0 || which > 4) return;
    const std::uint32_t bit = 1u << which;
    const double at = this->timeOf(wallMs);
    if (down) {
      if (fHeld & bit) return;  // a key's repeat
      fHeld |= bit;
      this->submit({at, fCursor, osu::InputAction::kPress});
    } else {
      fHeld &= ~bit;
      if (fHeld == 0) this->submit({at, fCursor, osu::InputAction::kRelease});
    }
  }
  // Which of the four a key is: Z 0, X 1, Space 2 (the mouse's are 3 and 4).
  [[nodiscard]] static int buttonForKey(int key) {
    if (key == platform::input::kKeyZ) return 0;
    if (key == platform::input::kKeyX) return 1;
    if (key == platform::input::kKeySpace) return 2;
    return -1;
  }

  // The play as it stands, priced and graded.
  [[nodiscard]] client::PlayResult result() const {
    return fEngine ? client::captureResult(*fEngine, fAttributes) : client::PlayResult{};
  }
  [[nodiscard]] double pp() const {
    return fEngine ? client::pricePlay(fAttributes, fEngine->score()) : 0.0;
  }
  [[nodiscard]] const osu::ScoreState *score() const { return fEngine ? &fEngine->score() : nullptr; }
  void printResult() const {
    if (fEngine) client::printResult(*fEngine, 0);
  }
  // Kept on disk, where it was played rather than watched; the file, or none.
  std::optional<std::filesystem::path> saveReplay(const std::filesystem::path &dir) {
    if (!fMap || !fEngine || !fReplayPath.empty()) return std::nullopt;
    auto saved = client::saveReplay(fRecorded, *fMap, *fEngine, client::beatmapMd5(*fSet, fFile), fMods, dir);
    if (saved) {
      fSavedReplay = *saved;
      std::println(std::cerr, "[replay] saved {}", saved->string());
    }
    return saved;
  }
  [[nodiscard]] bool legacyRules() const { return fEngine && fEngine->rules() == osu::RuleSet::kLegacyClient; }
  [[nodiscard]] osu::RuleSet rules() const { return fEngine ? fEngine->rules() : osu::RuleSet::kLazer; }
  [[nodiscard]] const osu::ComboInfo &combo() const noexcept { return fCombo; }
  [[nodiscard]] const osu::StarRating &attributes() const noexcept { return fAttributes; }
  [[nodiscard]] const std::filesystem::path &replayPath() const noexcept { return fReplayPath; }
  [[nodiscard]] const std::filesystem::path &savedReplay() const noexcept { return fSavedReplay; }
  [[nodiscard]] const std::vector<osu::InputEvent> &recorded() const noexcept { return fRecorded; }
  [[nodiscard]] client::JudgementPresenter &judgements() noexcept { return fJudgements; }
  [[nodiscard]] client::GameplayView &view() noexcept { return fView; }

  // Fonts the HUD writes in, given once they are loaded.
  void useFonts(skia::SkFont *ui, skia::SkFont *display) {
    fFont = ui;
    fDisplayFont = display;
  }

 private:
  static constexpr double kClockSyncMs = 250.0;

  // webosu-2's playfield: 80% of the limiting side, centred.
  void layout(float width, float height) {
    if (width == fWidth && height == fHeight) return;
    fWidth = width;
    fHeight = height;
    constexpr float kPlayfield = 0.8f;
    fScale = kPlayfield * std::min(width / static_cast<float>(osu::kPlayfieldWidth), height / static_cast<float>(osu::kPlayfieldHeight));
    fOffsetX = (width - static_cast<float>(osu::kPlayfieldWidth) * fScale) * 0.5f;
    fOffsetY = (height - static_cast<float>(osu::kPlayfieldHeight) * fScale) * 0.5f;
    fBackgroundScaled = false;
    fView.invalidate();
  }
  [[nodiscard]] float uiScale() const { return std::clamp(fHeight / 1080.0f, 0.7f, 3.0f); }

  // Slider bodies, rasterised once at the playfield's scale, on the device
  // the canvas draws on (a raster canvas: on the CPU). Built again when the
  // scale has moved, but not while a window is still being dragged.
  void buildBodies(skia::SkCanvas *canvas) {
    const bool gpu = canvas->recordingContext() != nullptr;
    const std::string key = std::format("{}:{}:{:.4f}:{}", client::beatmapMd5(*fSet, fFile), fFile, fScale, gpu ? "gpu" : "cpu");
    if (key == fBodiesKey) return;
    const double wall = platform::clock::milliseconds();
    if (!fBodiesKey.empty() && fScale != fBodiesScale) {
      if (fScaleMovedWall == 0.0 || fBodiesScale != fPendingScale) {
        fPendingScale = fScale;
        fScaleMovedWall = wall;
      }
      if (wall - fScaleMovedWall < 250.0) return;  // still moving: stretched meanwhile
    }
    client::Skin::Surfaces surfaces;
    if (gpu) {
      surfaces = [canvas](int w, int h) {
        return canvas->makeSurface(skia::SkImageInfo::Make(w, h, skia::kRGBA_8888_SkColorType, skia::kPremul_SkAlphaType));
      };
    }
    fSkin.precomputeSliderBodies(*fMap, fCombo, fScale, surfaces, key);
    fBodiesKey = key;
    fBodiesScale = fScale;
    fScaleMovedWall = 0.0;
  }

  [[nodiscard]] client::GameplayView::Ctx context(skia::SkCanvas *canvas, const PlayLook &look) {
    client::GameplayView::Ctx c;
    c.fCanvas = canvas;
    c.fMap = fMap ? &*fMap : nullptr;
    c.fEngine = fEngine ? &*fEngine : nullptr;
    c.fSkin = &fSkin;
    c.fCombo = &fCombo;
    c.fFont = fFont;
    c.fDisplayFont = fDisplayFont;
    c.fScale = fScale;
    c.fOffsetX = fOffsetX;
    c.fOffsetY = fOffsetY;
    c.fScreenW = static_cast<int>(fWidth);
    c.fScreenH = static_cast<int>(fHeight);
    c.fCursor = fCursor;
    c.fCursorSize = look.cursorSize;
    c.fUiScale = this->uiScale();
    c.fDim = look.dim;
    c.fNoGlow = look.noGlow;
    c.fHitLighting = look.hitLighting;
    c.fShowCursor = look.showCursor;
    c.fCursorTrail = look.cursorTrail;
    c.fPp = this->pp();
    c.fShowProfile = look.profile;
    return c;
  }

  [[nodiscard]] osu::Vec2 toPlayfield(float x, float y) const {
    return {(static_cast<double>(x) - fOffsetX) / fScale, (static_cast<double>(y) - fOffsetY) / fScale};
  }
  // Where the cursor is for the pointer at (x, y): the place itself at a
  // sensitivity of one; otherwise its movement scaled and added up, kept
  // inside the window (not the playfield: no walls inside it).
  [[nodiscard]] osu::Vec2 cursorAt(float x, float y) {
    const osu::Vec2 raw = this->toPlayfield(x, y);
    const double sensitivity = fSettings.value("sensitivity");
    if (std::abs(sensitivity - 1.0) <= 1e-3 && !fSettings.flag("rawinput")) {
      fVirtualCursor = raw;
      fHasRawPrev = false;
      return raw;
    }
    if (!fHasRawPrev) {
      fRawPrev = raw;
      fHasRawPrev = true;
    }
    const osu::Vec2 delta{(raw.fX - fRawPrev.fX) * sensitivity, (raw.fY - fRawPrev.fY) * sensitivity};
    fRawPrev = raw;
    const osu::Vec2 lo = this->toPlayfield(0.0f, 0.0f);
    const osu::Vec2 hi = this->toPlayfield(fWidth, fHeight);
    fVirtualCursor = {std::clamp(fVirtualCursor.fX + delta.fX, lo.fX, hi.fX), std::clamp(fVirtualCursor.fY + delta.fY, lo.fY, hi.fY)};
    return fVirtualCursor;
  }
  // Given to the engine, and always recorded: a few bytes each, and the
  // setting decides afterwards whether they are kept.
  void submit(const osu::InputEvent &event) {
    if (!fEngine) return;
    fEngine->submit(event);
    fRecorded.push_back(event);
  }

  platform::sound::AudioPlayer &fAudio;
  client::Skin &fSkin;
  client::Settings &fSettings;
  skia::SkFont *fFont = nullptr, *fDisplayFont = nullptr;

  std::shared_ptr<osu::BeatmapSet> fSet;
  std::string fFile;
  osu::ModSet fMods = osu::mod::kNone;
  std::optional<osu::Beatmap> fMap;
  std::optional<osu::Engine> fEngine;
  osu::StarRating fAttributes;
  osu::ComboInfo fCombo;
  client::GameplayView fView;
  client::JudgementPresenter fJudgements;

  client::AnchoredClock fClock;
  double fStartMs = 0.0, fOffsetMs = 0.0, fPausedNow = 0.0;
  double fLastSyncWall = std::numeric_limits<double>::lowest();
  bool fAwaitingFirstFrame = false, fPaused = false, fLive = false;
  int fRetries = 0;

  bool fAutoplay = false;
  std::filesystem::path fReplayPath, fSavedReplay;
  std::vector<osu::InputEvent> fAutoplayEvents, fRecorded;
  std::size_t fAutoplayAt = 0;

  osu::Vec2 fCursor = osu::kPlayfieldCenter, fVirtualCursor = osu::kPlayfieldCenter, fRawPrev{};
  bool fHasRawPrev = false;
  std::uint32_t fHeld = 0;

  float fWidth = 0.0f, fHeight = 0.0f, fScale = 1.0f, fOffsetX = 0.0f, fOffsetY = 0.0f;
  bool fBackgroundScaled = false;
  std::string fBodiesKey;
  float fBodiesScale = 0.0f, fPendingScale = 0.0f;
  double fScaleMovedWall = 0.0;
};

}  // namespace osu::svc
