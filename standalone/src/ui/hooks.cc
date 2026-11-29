// osu.ui.hooks: what the program adds to its tree in skiff's window
// (SKIFF_APP_WINDOW's Hooks; skiff-framework's osu-window-hooks branch).
// The meeting place of the model and the game: at every frame it does
// what was asked (osu.ui.events: asks), brings what the game did into the
// model (the list, the chosen set, the play's end, a notice) and takes
// what the player changed in it out to the game (the search, the choice,
// the settings, the mods). The keyboard and a play's input are read here
// raw, before the scene, with the time SDL gave them.
export module osu.ui.hooks;

import std;
import sdl;
import osu;
import skiff.app;
import skiff.app.window;
import platform.clock;
import platform.input;
import client.input;
import client.settings;
import client.library;
import client.playresult;
import client.listing;
import client.mirrors;
import client.replaycache;
import client.video;
import osu.svc.game;
import osu.svc.maps;
import osu.svc.skin_offer;
import osu.ui.model;
import osu.ui.events;
import osu.ui.input;
import osu.ui.kit;

export namespace osu::ui {

namespace model = skiff::model;

struct Hooks {
  [[nodiscard]] std::string_view title() const { return "osu!"; }
  [[nodiscard]] std::pair<int, int> window_size() const { return {1366, 800}; }
  void dress() { dressTheme(); }

  // ---- every frame ----
  template <class M> void frame(M &m, double) {
    auto &game = osu::svc::game();
    if (!game.started()) this->begin(m);
    m.beginBatch();
    for (const Ask what : std::exchange(asks(), {})) this->perform(m, what);
    game.maps().tick();
    game.tickNetwork();
    this->followSearch(m);
    this->followChoice(m);
    this->followSettings(m);
    this->followMods(m);
    this->followMusic(m);
    this->followPlay(m);
    this->followListing(m);
    this->followFound(m);
    this->followReplays(m);
    this->followSkinOffer(m);
    this->followExport(m);
    this->followNotices(m);
    m.endBatch();
  }
  // A frame as soon as the screen takes one while something is asked or a
  // play runs; else soon enough to see the loader's work and the song end.
  template <class M> [[nodiscard]] double wake_in(const M &) const {
    const auto &play = osu::svc::game().play();
    if (!asks().empty() || (play.live() && !play.paused())) return 0.0;
    return 100.0;
  }
  template <class M> [[nodiscard]] skiff::app::window::Frames frames(const M &) const {
    const auto &settings = osu::svc::game().settings();
    return {.partial_redraw = true, .vsync = settings.flag("vsync"), .show_fps = settings.flag("fps"),
            .flash_redraws = settings.flag("damageoverlay")};
  }

  // ---- input, before the scene ----
  template <class M> bool raw_event(M &m, const sdl::SDL_Event &e) {
    const Osu &now = *m.template look<Osu>();
    auto &play = osu::svc::game().play();
    const std::vector<client::Event> events = clientEvents(e);
    if (events.empty()) return false;
    const float toScene = this->sceneScale(e);
    bool took = false;
    for (const client::Event &ev : events) {
      const bool press = ev.fType == client::EventType::kKey && ev.fB == platform::input::kPress;
      const int key = ev.fType == client::EventType::kKey ? ev.fA : -1;
      // A play, running: all of the hands are the game's.
      if (now.screen.screen == Screen::kPlaying && play.live() && !play.paused()) {
        switch (ev.fType) {
          case client::EventType::kCursorMove:
            play.pointer(ev.fX * toScene, ev.fY * toScene, ev.fWallMs);
            took = true;
            break;
          case client::EventType::kMouseButton: {
            const bool down = ev.fB == platform::input::kPress;
            if (down && ev.fA == platform::input::kMouseButtonLeft && play.onPauseButton(ev.fX * toScene, ev.fY * toScene)) {
              this->perform(m, Ask::kPause);
            } else if (ev.fA == platform::input::kMouseButtonLeft || ev.fA == platform::input::kMouseButtonRight) {
              play.button(ev.fA == platform::input::kMouseButtonLeft ? 3 : 4, down, ev.fWallMs);
            }
            took = true;
            break;
          }
          case client::EventType::kKey:
            if (key == platform::input::kKeyEscape) {
              if (press) this->perform(m, Ask::kPause);
              took = true;
            } else if (const int button = osu::svc::Play::buttonForKey(key); button >= 0) {
              play.button(button, ev.fB != platform::input::kRelease, ev.fWallMs);
              took = true;
            }
            break;
          default:
            break;
        }
        continue;
      }
      if (ev.fType == client::EventType::kChar) {
        took = this->typed(m, now, static_cast<std::uint32_t>(ev.fA)) || took;
        continue;
      }
      if (ev.fType != client::EventType::kKey || ev.fB == platform::input::kRelease) continue;
      took = this->key(m, now, key, press, static_cast<int>(ev.fX)) || took;
    }
    return took;
  }

  template <class M> void files_given(M &m, std::vector<std::string> paths, bool) {
    auto &game = osu::svc::game();
    std::optional<std::string> last;
    int added = 0;
    for (const std::string &path : paths) {
      if (auto key = game.maps().import(path)) {
        last = std::move(key);
        ++added;
      }
    }
    if (!last) {
      game.notify("Nothing there could be imported", colour::kDanger);
      return;
    }
    game.notify(added == 1 ? std::string("Imported a beatmap set") : std::format("Imported {} beatmap sets", added), colour::kOk);
    (void)m.apply(model::over<Chosen>(model::setTo(Chosen{*last, {}})));
    if (m.template look<OnScreen>()->screen == Screen::kMainMenu) (void)m.apply(model::over<OnScreen>(model::setTo(OnScreen{Screen::kSongSelect})));
  }
  // The window let go of: a play stops where it is.
  template <class M> void focus_changed(M &m, bool on) {
    if (!on && osu::svc::game().play().live() && !osu::svc::game().play().paused()) this->perform(m, Ask::kPause);
  }
  template <class M> void closing(M &) { osu::svc::game().closing(); }
  template <class M> void backgrounded(M &m) {
    this->focus_changed(m, false);
    osu::svc::game().saveSettings();
  }

 private:
  using SetList = model::Keyed<std::string, SetRow>;
  using DiffList = model::Keyed<std::string, DiffRow>;
  using SettingList = model::Keyed<std::string, Setting>;

  template <class T, class M> static void put(M &m, T value) { (void)m.apply(model::over<T>(model::setTo(std::move(value)))); }
  template <class T, class M> static void putIfChanged(M &m, T value) {
    if (!(*m.template look<T>() == value)) put(m, std::move(value));
  }
  // A list made what it should be: only the elements that changed put
  // again where the keys and their order are as they were; else made anew.
  template <class T, class M> static void syncList(M &m, std::vector<std::pair<std::string, T>> want) {
    using List = model::Keyed<std::string, T>;
    const List &have = *m.template look<List>();
    bool same = have.size() == want.size();
    for (std::size_t i = 0; same && i < want.size(); ++i) same = have.keyAt(i) == want[i].first;
    if (same) {
      for (std::size_t i = 0; i < want.size(); ++i)
        if (!(have.valueAt(i) == want[i].second)) (void)m.apply(model::put<T>(want[i].first, want[i].second));
      return;
    }
    List made;
    for (auto &[key, value] : want) made.put(key, std::move(value));
    (void)m.apply(model::over<List>(model::setTo(std::move(made))));
  }
  static double wallMs() { return platform::clock::milliseconds(); }

  // How much larger the scene's points are than SDL's (the window's pixel
  // density over its display scale, as the window takes the pointer).
  [[nodiscard]] static float sceneScale(const sdl::SDL_Event &e) {
    sdl::SDL_Window *window = sdl::SDL_GetWindowFromEvent(&e);
    if (window == nullptr) return 1.0f;
    const float display = sdl::SDL_GetWindowDisplayScale(window);
    return display > 0.0f ? sdl::SDL_GetWindowPixelDensity(window) / display : 1.0f;
  }

  // ---- the first frame: the game started, the model filled ----
  template <class M> void begin(M &m) {
    auto &game = osu::svc::game();
    game.start();
    std::vector<std::pair<std::string, Setting>> rows;
    const client::Settings &settings = game.settings();
    int section = -1;
    for (std::size_t i = 0; i < settings.defs().size(); ++i) {
      const client::SettingDef &def = settings.defs()[i];
      const float v = settings.valueAt(i);
      Setting s{.section = def.fSection,
                .label = def.fLabel,
                .kind = static_cast<int>(def.fKind),
                .value = v,
                .on = v > 0.5f,
                .option = static_cast<int>(std::lround(v)),
                .low = def.fMin,
                .high = def.fMax,
                .step = def.fStep,
                .suffix = def.fSuffix,
                .options = def.fOptions,
                .shown = settings.displayValue(i)};
      if (def.fSection != section) {
        section = def.fSection;
        if (section >= 0 && section < static_cast<int>(client::Settings::kSections.size())) s.heading = client::Settings::kSections[static_cast<std::size_t>(section)];
      }
      rows.emplace_back(def.fKey, std::move(s));
    }
    syncList<Setting>(m, std::move(rows));
    const osu::ModSet mods = game.launch().mods;
    put(m, Mods{.easy = osu::hasMod(mods, osu::mod::kEasy),
                .noFail = osu::hasMod(mods, osu::mod::kNoFail),
                .halfTime = osu::hasMod(mods, osu::mod::kHalfTime),
                .hardRock = osu::hasMod(mods, osu::mod::kHardRock),
                .doubleTime = osu::hasMod(mods, osu::mod::kDoubleTime),
                .hidden = osu::hasMod(mods, osu::mod::kHidden),
                .autoplay = game.launch().autoplay});
    // The classic artwork offered, where the player has no skin.
    if (game.skinOffer().shouldOffer()) {
      put(m, Licence{osu::svc::SkinOffer::licence()});
      put(m, SkinAsk{.open = true, .downloading = false, .status = game.skinOffer().status()});
    }
    // Given a beatmap on the command line: straight to it, in song select
    // -- and, given a replay of it too, straight into watching it.
    if (const std::string &given = game.maps().givenKey(); !given.empty()) {
      put(m, Chosen{given, {}});
      put(m, OnScreen{Screen::kSongSelect});
      if (!game.launch().replay.empty()) fReplayAtStart = true;
    }
  }

  // ---- what was asked ----
  template <class M> void perform(M &m, Ask what) {
    auto &game = osu::svc::game();
    const Osu &now = *m.template look<Osu>();
    switch (what) {
      case Ask::kPlay:
        this->startPlay(m, now.chosen, 0);
        break;
      case Ask::kRetry:
        this->startPlay(m, fPlayed, now.paused.retries + 1, fPlayedReplay, fPlayedLegacy);
        break;
      case Ask::kWatchReplay:
        if (!fSavedReplay.empty()) this->startPlay(m, fPlayed, 0, fSavedReplay);
        break;
      case Ask::kPause:
        if (game.play().live() && !game.play().paused()) {
          game.play().pause();
          put(m, Paused{.open = true, .failed = false, .retries = game.play().retries(), .progress = game.play().progress()});
        }
        break;
      case Ask::kResume:
        if (game.play().live() && !now.paused.failed) {
          game.play().resume();
          put(m, Paused{.retries = game.play().retries()});
        }
        break;
      case Ask::kQuitPlay:
        game.play().end();
        put(m, Paused{});
        put(m, OnScreen{Screen::kSongSelect});
        break;
      case Ask::kLeaveResults:
        put(m, OnScreen{Screen::kSongSelect});
        break;
      case Ask::kConfirmDelete: {
        const DeleteAsk ask = now.deleteAsk;
        if (ask.set.empty()) break;
        const std::string next = game.maps().stepFrom(ask.set, 1);
        const std::string name = game.maps().remove(ask.set);
        put(m, DeleteAsk{});
        put(m, Chosen{next == ask.set ? std::string{} : next, {}});
        game.notify(name.empty() ? std::string("Deleted") : std::format("Deleted {}", name));
        break;
      }
      case Ask::kRandomSet:
        put(m, Chosen{game.maps().randomListed(now.chosen.set, game.rng()), {}});
        break;
      case Ask::kNextSet:
      case Ask::kPreviousSet:
        put(m, Chosen{game.maps().stepFrom(now.chosen.set, what == Ask::kNextSet ? 1 : -1), {}});
        break;
      case Ask::kSearchListing:
        this->searchListing(m);
        break;
      case Ask::kMoreListing:
        game.mirrors().fetchPage();
        game.touchFound();
        break;
      case Ask::kWatchAsked: {
        const std::string path = std::exchange(replayAsked(), {});
        const ReplayRow *row = now.replays.find(path);
        if (row != nullptr) this->startPlay(m, now.chosen, 0, path, row->legacyRules);
        break;
      }
      case Ask::kSkinDownload:
        game.skinOffer().start();
        break;
      case Ask::kSkinDecline:
        game.skinOffer().decline();
        put(m, SkinAsk{});
        break;
      case Ask::kExportVideo: {
        const auto &preset = client::kVideoPresets[static_cast<std::size_t>(std::clamp(now.exporting.preset, 0, 3))];
        const std::string error = game.exportVideo(preset.fWidth, preset.fHeight);
        Export state = now.exporting;
        state.busy = error.empty();
        state.status = error.empty() ? std::string("rendering 0%") : error;
        put(m, std::move(state));
        break;
      }
      case Ask::kQuit: {
        sdl::SDL_Event quit{};
        quit.type = sdl::SDL_EVENT_QUIT;
        (void)sdl::SDL_PushEvent(&quit);
        break;
      }
    }
  }

  template <class M> void startPlay(M &m, const Chosen &which, int retries, std::filesystem::path replay = {}, bool legacyRules = false) {
    auto &game = osu::svc::game();
    if (which.set.empty() || which.diff.empty()) return;
    if (!game.startPlay(which.set, which.diff, retries, replay, legacyRules)) return;
    fPlayed = which;
    fPlayedReplay = std::move(replay);
    fPlayedLegacy = legacyRules;
    put(m, Paused{.retries = retries});
    put(m, SettingsOpen{});
    put(m, ModsOpen{});
    put(m, DeleteAsk{});
    put(m, OnScreen{Screen::kPlaying});
  }

  // ---- the game into the model, the model into the game ----

  // The search and the order, given to the maps; the list of what they let
  // through, and the counts.
  template <class M> void followSearch(M &m) {
    auto &maps = osu::svc::game().maps();
    if (!maps.opened()) return;
    const Search &search = *m.template look<Search>();
    const bool ranked = osu::svc::game().settings().choice("stars") == 1;
    maps.search(search.text, search.sort, ranked);
    if (maps.revision() == fListedRevision) return;
    fListedRevision = maps.revision();
    fListed = maps.listed();
    putIfChanged(m, Counted{.total = maps.total(), .listed = fListed.size(), .loading = false});
    fRowsFor.clear();  // the rows follow (followChoice)
  }

  // The chosen set and difficulty: kept to ones that are there, told to
  // the maps, and everything that shows them made to.
  template <class M> void followChoice(M &m) {
    auto &game = osu::svc::game();
    auto &maps = game.maps();
    if (!maps.opened()) return;
    Chosen chosen = *m.template look<Chosen>();
    if (!chosen.set.empty() && chosen == fChosen && fRowsFor == chosen.set) return;
    const auto listed = [&](const std::string &key) {
      return std::ranges::any_of(fListed, [&](const osu::svc::SetSummary &s) { return s.key == key; });
    };
    if (chosen.set.empty() || maps.indexOf(chosen.set) < 0 || (!fListed.empty() && !listed(chosen.set))) {
      const Screen screen = m.template look<OnScreen>()->screen;
      chosen = Chosen{screen == Screen::kMainMenu ? maps.randomListed({}, game.rng()) : maps.firstListed(), {}};
    }
    const std::vector<osu::svc::DiffSummary> diffs = maps.diffs(chosen.set);
    if (!diffs.empty() && std::ranges::none_of(diffs, [&](const auto &d) { return d.file == chosen.diff; })) chosen.diff = diffs.front().file;
    putIfChanged(m, chosen);
    if (chosen == fChosen && fRowsFor == chosen.set) return;
    fChosen = chosen;

    // The list, its chosen row lit: at most kRows of it, around the choice.
    const auto at = std::ranges::find(fListed, chosen.set, &osu::svc::SetSummary::key);
    const std::ptrdiff_t index = at == fListed.end() ? 0 : at - fListed.begin();
    const std::ptrdiff_t from = std::max<std::ptrdiff_t>(0, std::min<std::ptrdiff_t>(index - kRows / 2, static_cast<std::ptrdiff_t>(fListed.size()) - kRows));
    const std::ptrdiff_t to = std::min<std::ptrdiff_t>(static_cast<std::ptrdiff_t>(fListed.size()), from + kRows);
    std::vector<std::pair<std::string, SetRow>> rows;
    for (std::ptrdiff_t i = from; i < to; ++i) {
      const osu::svc::SetSummary &s = fListed[static_cast<std::size_t>(i)];
      rows.emplace_back(s.key, SetRow{.key = s.key, .title = s.title, .artist = s.artist, .creator = s.creator, .difficulties = s.difficulties,
                                      .starsLow = s.starsLow, .starsHigh = s.starsHigh, .chosen = s.key == chosen.set});
    }
    syncList<SetRow>(m, std::move(rows));
    fRowsFor = chosen.set;

    std::vector<std::pair<std::string, DiffRow>> diffRows;
    ChosenInfo info;
    for (const auto &d : diffs) {
      diffRows.emplace_back(d.file, DiffRow{.key = d.file, .version = d.version, .stars = d.stars, .lengthMs = d.lengthMs, .ar = d.ar,
                                            .cs = d.cs, .od = d.od, .hp = d.hp, .objects = d.objects, .chosen = d.file == chosen.diff});
      if (d.file == chosen.diff) {
        info.version = d.version;
        info.stars = d.stars;
        info.lengthMs = d.lengthMs;
        info.ar = d.ar, info.cs = d.cs, info.od = d.od, info.hp = d.hp;
        info.objects = d.objects;
      }
    }
    syncList<DiffRow>(m, std::move(diffRows));
    if (const auto s = maps.summary(chosen.set)) {
      info.title = s->title;
      info.artist = s->artist;
      info.creator = s->creator;
      info.source = s->source;
      putIfChanged(m, NowPlaying{s->title, s->artist});
      if (!m.template look<DeleteAsk>()->open) putIfChanged(m, DeleteAsk{.set = chosen.set, .title = std::format("{} - {}", s->artist, s->title), .difficulties = s->difficulties});
    }
    putIfChanged(m, info);
    maps.choose(chosen.set, static_cast<int>(std::ranges::find(diffs, chosen.diff, &osu::svc::DiffSummary::file) - diffs.begin()));
  }

  // Each setting the player moved, given to the game, applied, and kept on
  // disk a moment later (a slider dragged is many moves).
  template <class M> void followSettings(M &m) {
    auto &game = osu::svc::game();
    client::Settings &settings = game.settings();
    const SettingList &rows = *m.template look<SettingList>();
    bool changed = false;
    for (std::size_t i = 0; i < settings.defs().size(); ++i) {
      const client::SettingDef &def = settings.defs()[i];
      const Setting *row = rows.find(def.fKey);
      if (row == nullptr) continue;
      float wanted = row->value;
      if (def.fKind == client::SettingKind::kToggle) wanted = row->on ? 1.0f : 0.0f;
      if (def.fKind == client::SettingKind::kChoice) wanted = static_cast<float>(row->option);
      if (def.fKind == client::SettingKind::kSlider && def.fStep > 0.0f) wanted = def.fMin + std::round((wanted - def.fMin) / def.fStep) * def.fStep;
      wanted = std::clamp(wanted, def.fMin, def.fMax);
      if (wanted == settings.valueAt(i)) continue;
      settings.set(def.fKey, wanted);
      changed = true;
      Setting now = *row;
      now.value = wanted;
      now.on = wanted > 0.5f;
      now.option = static_cast<int>(std::lround(wanted));
      now.shown = settings.displayValue(i);
      if (!(now == *row)) (void)m.apply(model::put<Setting>(def.fKey, std::move(now)));
    }
    if (changed) {
      game.applyVolumes();
      fSaveAt = wallMs() + 600.0;
    }
    if (fSaveAt > 0.0 && wallMs() >= fSaveAt) {
      fSaveAt = 0.0;
      game.saveSettings();
    }
  }

  template <class M> void followMods(M &m) {
    const Mods &mods = *m.template look<Mods>();
    osu::ModSet set = osu::mod::kNone;
    if (mods.easy) set |= osu::mod::kEasy;
    if (mods.noFail) set |= osu::mod::kNoFail;
    if (mods.halfTime) set |= osu::mod::kHalfTime;
    if (mods.hardRock) set |= osu::mod::kHardRock;
    if (mods.doubleTime) set |= osu::mod::kDoubleTime;
    if (mods.hidden) set |= osu::mod::kHidden;
    auto &game = osu::svc::game();
    game.setMods(set);
    game.setAutoplay(mods.autoplay);
  }

  // The chosen set's song under the menus; when it ends, the main menu
  // moves on to another set, song select plays it again.
  template <class M> void followMusic(M &m) {
    auto &game = osu::svc::game();
    const Screen screen = m.template look<OnScreen>()->screen;
    if (screen == Screen::kPlaying || screen == Screen::kResults || !game.maps().opened()) return;
    game.music().follow(game.maps(), fChosen.set);
    if (!game.music().ended()) return;
    if (screen == Screen::kMainMenu) this->perform(m, Ask::kRandomSet);
    else game.music().again();
  }

  // A play's end, or its failure, into the model.
  template <class M> void followPlay(M &m) {
    auto &game = osu::svc::game();
    auto &play = game.play();
    if (fReplayAtStart && fChosen.diff.size() > 0) {
      fReplayAtStart = false;
      this->startPlay(m, fChosen, 0, game.launch().replay);
    }
    if (m.template look<OnScreen>()->screen != Screen::kPlaying || !play.live()) return;
    if (play.paused()) return;
    if (play.failed() && !osu::hasMod(play.mods(), osu::mod::kNoFail)) {
      play.pause();
      put(m, Paused{.open = true, .failed = true, .retries = play.retries(), .progress = play.progress()});
      return;
    }
    if (!play.over()) return;
    const osu::Beatmap *map = play.map();
    Result result;
    if (map != nullptr) {
      result.title = map->fMeta.fTitle;
      result.artist = map->fMeta.fArtist;
      result.version = map->fMeta.fVersion;
    }
    const client::PlayResult played = game.finishPlay();
    result.score = played.fScore.fScore;
    result.accuracy = played.fScore.accuracy();
    result.maxCombo = played.fScore.fMaxCombo;
    result.great = played.fScore.fGreat;
    result.ok = played.fScore.fGood;
    result.meh = played.fScore.fMeh;
    result.miss = played.fScore.fMiss;
    result.pp = played.fPp;
    result.unstableRate = played.fUr;
    result.grade = played.fGrade;
    result.failed = played.fScore.fFailed;
    fSavedReplay = play.savedReplay();
    result.replaySaved = !fSavedReplay.empty();
    put(m, std::move(result));
    put(m, Paused{});
    put(m, OnScreen{Screen::kResults});
  }

  // The listing's search, given to the mirrors half a second after the
  // player stops changing it -- and at once, the first time the screen is up.
  template <class M> void followListing(M &m) {
    const Listing &listing = *m.template look<Listing>();
    const bool here = m.template look<OnScreen>()->screen == Screen::kDownload;
    if (!(listing == fListing)) {
      fListing = listing;
      fListingMovedAt = wallMs();
    }
    if (here && !fListingSearched) {
      fListingSearched = true;
      this->searchListing(m);
    } else if (fListingMovedAt > 0.0 && wallMs() - fListingMovedAt > 500.0) {
      this->searchListing(m);
    }
    auto &mirrors = osu::svc::game().mirrors();
    putIfChanged(m, ListingState{.searching = mirrors.searching(), .found = mirrors.results().size(), .status = mirrors.status()});
  }
  template <class M> void searchListing(M &m) {
    const Listing &listing = *m.template look<Listing>();
    client::listing::Filters filters;
    filters.fQuery = listing.query;
    filters.fCategory = static_cast<client::listing::Category>(listing.category);
    filters.fSort = static_cast<client::listing::Sort>(listing.sort);
    filters.fDescending = listing.sort != 0 && listing.sort != 1;  // titles and artists A to Z, the rest highest first
    auto &game = osu::svc::game();
    game.mirrors().startSearch(filters);
    game.mirrors().markOwnedResults();
    game.touchFound();
    fListingMovedAt = 0.0;
    fListingSearched = true;
  }

  // The cards: what the mirrors found, each as it stands now.
  template <class M> void followFound(M &m) {
    auto &game = osu::svc::game();
    auto &mirrors = game.mirrors();
    const auto &results = mirrors.results();
    const auto sign = std::tuple{game.foundRevision(), results.size(), mirrors.previewId()};
    if (sign == fFoundSign) return;
    fFoundSign = sign;
    std::vector<std::pair<std::string, Found>> rows;
    rows.reserve(results.size());
    for (const client::listing::Entry &e : results) {
      std::string key = std::to_string(e.fSetId);
      rows.emplace_back(key, Found{.key = key,
                                   .setId = e.fSetId,
                                   .title = e.fTitle,
                                   .artist = e.fArtist,
                                   .creator = e.fCreator,
                                   .status = e.fStatus,
                                   .source = e.fSource,
                                   .difficulties = e.fDiffCount > 0 ? e.fDiffCount : static_cast<int>(e.fDiffs.size()),
                                   .starsLow = e.fStarsMin,
                                   .starsHigh = e.fStarsMax,
                                   .bpm = e.fBpm,
                                   .plays = e.fPlayCount,
                                   .favourites = e.fFavouriteCount,
                                   .state = static_cast<int>(e.fSt),
                                   .progress = e.fProgress,
                                   .previewing = mirrors.previewId() == e.fSetId});
    }
    syncList<Found>(m, std::move(rows));
  }

  // The replays kept of the chosen difficulty, newest first.
  template <class M> void followReplays(M &m) {
    auto &game = osu::svc::game();
    const Chosen &chosen = *m.template look<Chosen>();
    std::string md5;
    for (const auto &d : game.maps().diffs(chosen.set))
      if (d.file == chosen.diff) md5 = d.md5;
    const auto sign = std::pair{md5, game.replays().size()};
    if (sign == fReplaysSign) return;
    fReplaysSign = sign;
    std::vector<std::pair<std::string, ReplayRow>> rows;
    if (!md5.empty()) {
      for (const client::ReplayIndexEntry *e : game.replays().forBeatmap(md5)) {
        std::string key = e->fPath.string();
        rows.emplace_back(key, ReplayRow{.key = key,
                                         .label = e->fLabel,
                                         .grade = e->fGrade,
                                         .score = e->fScore.fTotalScore,
                                         .maxCombo = e->fScore.fMaxCombo,
                                         .great = e->fScore.f300,
                                         .ok = e->fScore.f100,
                                         .meh = e->fScore.f50,
                                         .miss = e->fScore.fMiss,
                                         .legacyRules = e->fRules == 1 || e->fLegacyFormat});
      }
    }
    syncList<ReplayRow>(m, std::move(rows));
  }

  // The artwork offer: what is happening, and the skin read again once
  // it is installed.
  template <class M> void followSkinOffer(M &m) {
    auto &game = osu::svc::game();
    auto &offer = game.skinOffer();
    if (offer.takeInstalled()) {
      game.skin().load(game.skin().root());
      put(m, SkinAsk{});
      game.notify("Classic artwork installed", colour::kOk);
      return;
    }
    const SkinAsk &shown = *m.template look<SkinAsk>();
    if (shown.open) putIfChanged(m, SkinAsk{.open = true, .downloading = offer.downloading(), .status = offer.status()});
  }

  // A video being rendered: how far, and where it went.
  template <class M> void followExport(M &m) {
    auto status = osu::svc::game().exportStatus();
    if (!status) return;
    Export state = *m.template look<Export>();
    if (!status->fFinished) {
      state.busy = true;
      state.status = std::format("rendering {}%   {}x{}", status->fPercent, status->fWidth, status->fHeight);
    } else {
      state.busy = false;
      state.status = status->fOk ? std::format("saved {}", status->fMessage) : std::format("export failed: {}", status->fMessage);
      osu::svc::game().notify(state.status, status->fOk ? colour::kOk : colour::kDanger);
    }
    putIfChanged(m, std::move(state));
  }

  // The newest notice in the corner, for four seconds.
  template <class M> void followNotices(M &m) {
    auto &game = osu::svc::game();
    for (osu::svc::Notice &one : game.takeNotices()) put(m, Notice{std::move(one.text), one.colour, wallMs() + 4000.0});
    const Notice &shown = *m.template look<Notice>();
    if (!shown.text.empty() && wallMs() >= shown.until) put(m, Notice{});
  }

  // ---- the keyboard, on the menus ----
  template <class M> bool key(M &m, const Osu &now, int key, bool press, int mods) {
    namespace in = platform::input;
    const bool enter = key == in::kKeyEnter || key == 335;
    if (key == in::kKeyO && (mods & in::kModControl)) {
      put(m, SettingsOpen{!now.settingsOpen.open});
      return true;
    }
    if (now.skinAsk.open) return false;  // answered by its buttons
    // Esc: the topmost thing open closed first.
    if (key == in::kKeyEscape && press) {
      if (now.deleteAsk.open) {
        DeleteAsk closed = now.deleteAsk;
        closed.open = false;
        return put(m, std::move(closed)), true;
      }
      if (now.settingsOpen.open) return put(m, SettingsOpen{}), true;
      if (now.modsOpen.open) return put(m, ModsOpen{}), true;
    }
    if (now.deleteAsk.open || now.settingsOpen.open || now.modsOpen.open) return false;
    if (now.screen.screen == Screen::kPlaying && now.paused.open) {
      if (key == in::kKeyEscape && press) return this->perform(m, now.paused.failed ? Ask::kQuitPlay : Ask::kResume), true;
      return false;
    }
    switch (now.screen.screen) {
      case Screen::kMainMenu:
        if (enter || key == in::kKeyP) return put(m, OnScreen{Screen::kSongSelect}), true;
        if (key == in::kKeyO) return put(m, SettingsOpen{true}), true;
        if (key == in::kKeyRight) return this->perform(m, Ask::kRandomSet), true;
        return false;
      case Screen::kResults:
        if (enter || key == in::kKeyEscape) return this->perform(m, Ask::kLeaveResults), true;
        return false;
      case Screen::kDownload:
        if (enter) return this->perform(m, Ask::kSearchListing), true;
        if (key == in::kKeyEscape) {
          if (!now.listing.query.empty()) return put(m, Listing{{}, now.listing.category, now.listing.sort}), true;
          return put(m, OnScreen{Screen::kSongSelect}), true;
        }
        if (key == in::kKeyBackspace) {
          Listing listing = now.listing;
          popCharacter(listing.query);
          return put(m, std::move(listing)), true;
        }
        return false;
      case Screen::kSongSelect:
        break;
      case Screen::kPlaying:
        return false;
    }
    // Song select: lazer keeps its search focused, so the keys that are not
    // words are its shortcuts.
    if (enter) return this->perform(m, Ask::kPlay), true;
    if (key == in::kKeyEscape) {
      if (!now.search.text.empty()) return put(m, Search{{}, now.search.sort}), true;
      return put(m, OnScreen{Screen::kMainMenu}), true;
    }
    if (key == in::kKeyBackspace) {
      std::string text = now.search.text;
      popCharacter(text);
      return put(m, Search{std::move(text), now.search.sort}), true;
    }
    if (key == in::kKeyF4) return put(m, OnScreen{Screen::kDownload}), true;
    if (key == in::kKeyLeft || key == in::kKeyRight)
      return this->perform(m, key == in::kKeyRight ? Ask::kNextSet : Ask::kPreviousSet), true;
    if (key == in::kKeyUp || key == in::kKeyDown) {
      const DiffList &diffs = now.diffs;
      if (diffs.empty()) return true;
      std::size_t at = 0;
      for (std::size_t i = 0; i < diffs.size(); ++i)
        if (diffs.keyAt(i) == now.chosen.diff) at = i;
      if (key == in::kKeyDown && at + 1 < diffs.size()) ++at;
      if (key == in::kKeyUp && at > 0) --at;
      return put(m, Chosen{now.chosen.set, diffs.keyAt(at)}), true;
    }
    if (key == in::kKeyF1) return put(m, ModsOpen{true}), true;
    if (key == in::kKeyF2) return this->perform(m, Ask::kRandomSet), true;
    if (key == in::kKeyF3) {
      using client::library::Sort;
      constexpr Sort kOrder[] = {Sort::kTitle, Sort::kArtist, Sort::kAuthor, Sort::kDifficulty, Sort::kLength};
      const auto at = std::ranges::find(kOrder, now.search.sort);
      const Sort next = at == std::end(kOrder) || at + 1 == std::end(kOrder) ? kOrder[0] : *(at + 1);
      return put(m, Search{now.search.text, next}), true;
    }
    if (key == in::kKeyDelete && (mods & in::kModShift))
      return put(m, DeleteAsk{.open = !now.deleteAsk.set.empty(), .set = now.deleteAsk.set, .title = now.deleteAsk.title,
                              .difficulties = now.deleteAsk.difficulties}), true;
    return false;
  }
  // Words typed: the search's, in song select.
  // The last character of a UTF-8 string taken off.
  static void popCharacter(std::string &text) {
    while (!text.empty()) {
      const auto c = static_cast<unsigned char>(text.back());
      text.pop_back();
      if ((c & 0xC0) != 0x80) break;  // its lead byte gone: the character is
    }
  }
  template <class M> bool typed(M &m, const Osu &now, std::uint32_t cp) {
    const Screen screen = now.screen.screen;
    if ((screen != Screen::kSongSelect && screen != Screen::kDownload) || now.settingsOpen.open || now.deleteAsk.open || now.modsOpen.open ||
        now.skinAsk.open)
      return false;
    if (cp < 0x20 || cp == 0x7f) return false;
    std::string text = screen == Screen::kDownload ? now.listing.query : now.search.text;
    if (cp < 0x80) {
      text.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
      text.push_back(static_cast<char>(0xC0 | (cp >> 6)));
      text.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
      text.push_back(static_cast<char>(0xE0 | (cp >> 12)));
      text.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
      text.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
      text.push_back(static_cast<char>(0xF0 | (cp >> 18)));
      text.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
      text.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
      text.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
    if (screen == Screen::kDownload) put(m, Listing{std::move(text), now.listing.category, now.listing.sort});
    else put(m, Search{std::move(text), now.search.sort});
    return true;
  }

  static constexpr std::ptrdiff_t kRows = 120;
  std::uint64_t fListedRevision = ~0ull;
  std::vector<osu::svc::SetSummary> fListed;
  Chosen fChosen;
  std::string fRowsFor;
  Chosen fPlayed;
  std::filesystem::path fPlayedReplay, fSavedReplay;
  double fSaveAt = 0.0;
  bool fReplayAtStart = false;
  bool fPlayedLegacy = false;
  Listing fListing;
  double fListingMovedAt = 0.0;
  bool fListingSearched = false;
  std::tuple<std::uint64_t, std::size_t, long> fFoundSign{~0ull, 0, 0};
  std::pair<std::string, std::size_t> fReplaysSign{"?", 0};
};

}  // namespace osu::ui
