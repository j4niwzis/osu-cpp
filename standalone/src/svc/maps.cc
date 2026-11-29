// osu.svc.maps: the beatmaps on this machine, without a screen. The
// library (client::library) holds them -- the archives, their difficulties,
// what is decoded and what is not -- and this is what the interface asks
// of it: the sets a search lets through, in order, each said by a key that
// stays its own while the library is sorted and sets come and go (where
// the archive is), a set's difficulties, its artwork, an import, a
// deletion. Nothing here knows what shows it.
export module osu.svc.maps;

import std;
import osu;
import skia;
import archive;
import platform.system;
import platform.capabilities;
import platform.web_runtime;
import client.filter;
import client.library;
import client.loader;

export namespace osu::svc {

// A set as a list shows it.
struct SetSummary {
  std::string key;  // stays the set's while the library moves (its archive)
  std::string title, artist, creator, source;
  int difficulties = 0;
  double starsLow = 0.0, starsHigh = 0.0;
  int onlineId = 0;
};

// One of a set's difficulties.
struct DiffSummary {
  std::string file;  // the .osu inside the archive, what the play loads
  std::string version;
  std::string md5;  // of the .osu: how a replay names what it was played on
  double stars = 0.0;
  double lengthMs = 0.0;
  double ar = 0.0, cs = 0.0, od = 0.0, hp = 0.0;
  int objects = 0;
};

class Maps {
 public:
  // Opened once, where the maps are kept (made if they are not), with the
  // set given on the command line, if one was, in front.
  void open(std::optional<osu::BeatmapSet> given) {
    fDir = platform::system::mapsDirectory();
    std::error_code ec;
    std::filesystem::create_directories(fDir, ec);
    if (ec) std::println(std::cerr, "[maps] {} cannot be made ({}); nothing will be kept", fDir.string(), ec.message());
    fThumbs = fDir / "thumbnails";
    std::filesystem::create_directories(fThumbs, ec);
    fReplays = fDir.parent_path() / "replays";
    std::filesystem::create_directories(fReplays, ec);
    platform::web::initializeMapStorage();
    fLibrary.configure(fLoader, fDir, fThumbs, [] { platform::web::syncMapStorage(); });
    fLibrary.loadCache();
    if (given) {
      client::library::Entry entry;
      entry.fInfos = given->fBeatmaps;
      entry.fLoaded = std::make_shared<osu::BeatmapSet>(std::move(*given));
      fLibrary.sets().push_back(std::move(entry));
      fLibrary.loadedOrder().push_back(0);
      fGivenKey = std::string(kGivenKey);
    }
    fLibrary.scanArchives();
    platform::web::syncMapStorage();
    fLibrary.setSort(fSort);
    fLibrary.sortLibrary();
    fLibrary.markDirty();
    fLibrary.rebuildVisible(client::parseQuery(fQuery));
    fLibrary.sortLibraryByStars();
    ++fRevision;
    fOpened = true;
    std::println(std::cerr, "[maps] {} sets", fLibrary.sets().size());
  }
  [[nodiscard]] bool opened() const noexcept { return fOpened; }
  [[nodiscard]] const std::filesystem::path &dir() const noexcept { return fDir; }
  [[nodiscard]] const std::filesystem::path &replayDir() const noexcept { return fReplays; }
  // The key of the set given on the command line, where there was one.
  [[nodiscard]] const std::string &givenKey() const noexcept { return fGivenKey; }

  // What finished on the loader's thread, taken in; whether anything did.
  bool tick() {
    const bool any = fLoader.poll() > 0;
    if (any) ++fArtRevision;
    return any;
  }
  // Moves whenever what listed() or diffs() would say changes.
  [[nodiscard]] std::uint64_t revision() const noexcept { return fRevision; }
  // Moves when artwork or a set finished loading in the background.
  [[nodiscard]] std::uint64_t artRevision() const noexcept { return fArtRevision; }

  // The search the list is cut to (osu!'s query: words and key<value terms),
  // the order it is in, and which star rating it is read by.
  void search(std::string_view query, client::library::Sort sort, bool ranked) {
    if (query == fQuery && sort == fSort && ranked == fRanked) return;
    const bool resort = sort != fSort;
    const bool restar = ranked != fRanked;
    fQuery = std::string(query);
    fSort = sort;
    fRanked = ranked;
    if (restar) {
      fLibrary.setRanked(ranked);
      fLibrary.sortLibraryByStars();
    }
    if (resort || restar) {
      fLibrary.setSort(sort);
      fLibrary.sortLibrary();
    }
    fLibrary.markDirty();
    fLibrary.rebuildVisible(client::parseQuery(fQuery));
    ++fRevision;
  }

  // The sets the search lets through, in their order.
  [[nodiscard]] std::vector<SetSummary> listed() const {
    std::vector<SetSummary> out;
    out.reserve(fLibrary.visible().size());
    for (const int index : fLibrary.visible()) out.push_back(this->summaryAt(index));
    return out;
  }
  [[nodiscard]] std::size_t total() const noexcept { return fLibrary.sets().size(); }

  // A set's difficulties, easiest first.
  [[nodiscard]] std::vector<DiffSummary> diffs(std::string_view key) const {
    std::vector<DiffSummary> out;
    const int index = this->indexOf(key);
    if (index < 0) return out;
    for (const osu::BeatmapInfo &info : fLibrary.infosFor(index)) {
      out.push_back({.file = info.fFilename,
                     .version = info.fMeta.fVersion,
                     .md5 = info.fMd5,
                     .stars = fRanked ? info.fStarsRanked : info.fStars,
                     .lengthMs = info.fLengthMs,
                     .ar = info.fDiff.fAr,
                     .cs = info.fDiff.fCs,
                     .od = info.fDiff.fOd,
                     .hp = info.fDiff.fHp,
                     .objects = info.fObjectCount});
    }
    return out;
  }
  [[nodiscard]] std::optional<SetSummary> summary(std::string_view key) const {
    const int index = this->indexOf(key);
    if (index < 0) return std::nullopt;
    return this->summaryAt(index);
  }

  // Where a set is now; -1 where it is gone.
  [[nodiscard]] int indexOf(std::string_view key) const {
    const auto &sets = fLibrary.sets();
    for (std::size_t i = 0; i < sets.size(); ++i)
      if (keyOf(sets[i]) == key) return static_cast<int>(i);
    return -1;
  }
  [[nodiscard]] std::string keyAt(int index) const {
    if (index < 0 || index >= static_cast<int>(fLibrary.sets().size())) return {};
    return keyOf(fLibrary.sets()[static_cast<std::size_t>(index)]);
  }
  // The first set listed, or none.
  [[nodiscard]] std::string firstListed() const {
    return fLibrary.visible().empty() ? std::string{} : this->keyAt(fLibrary.visible().front());
  }
  // The set n places from this one in the list, wrapping.
  [[nodiscard]] std::string stepFrom(std::string_view key, int by) const {
    const auto &visible = fLibrary.visible();
    if (visible.empty()) return {};
    const int index = this->indexOf(key);
    const auto at = std::ranges::find(visible, index);
    const int n = static_cast<int>(visible.size());
    const int from = at == visible.end() ? 0 : static_cast<int>(at - visible.begin());
    return this->keyAt(visible[static_cast<std::size_t>(((from + by) % n + n) % n)]);
  }
  // Any listed set but this one, where there is another.
  [[nodiscard]] std::string randomListed(std::string_view besides, std::mt19937 &rng) const {
    const auto &visible = fLibrary.visible();
    if (visible.empty()) return {};
    std::uniform_int_distribution<std::size_t> pick(0, visible.size() - 1);
    std::string key = this->keyAt(visible[pick(rng)]);
    if (key == besides && visible.size() > 1) key = this->stepFrom(key, 1);
    return key;
  }

  // The set's files, decoded: at once where they are in memory, else asked
  // of the loader and null until it has them (tick, artRevision).
  [[nodiscard]] std::shared_ptr<osu::BeatmapSet> set(std::string_view key) {
    const int index = this->indexOf(key);
    return index < 0 ? nullptr : fLibrary.setFor(index);
  }
  // The same, waited for: what a play cannot begin without.
  [[nodiscard]] std::shared_ptr<osu::BeatmapSet> setNow(std::string_view key) {
    const int index = this->indexOf(key);
    return index < 0 ? nullptr : fLibrary.setForBlocking(index);
  }
  // The set's artwork, small: null until the loader has made it.
  [[nodiscard]] skia::Sp<skia::SkImage> art(std::string_view key) {
    const int index = this->indexOf(key);
    return index < 0 ? nullptr : fLibrary.panelArt(index);
  }
  // Its background, whole, from the decoded set: null until it is decoded.
  [[nodiscard]] skia::Sp<skia::SkImage> background(std::string_view key) {
    auto loaded = this->set(key);
    return loaded ? fLibrary.decodeSetArt(*loaded) : nullptr;
  }

  // An archive from elsewhere copied in and listed; its key, or none.
  std::optional<std::string> import(const std::filesystem::path &from) {
    if (!fLibrary.importArchive(from, client::parseQuery(fQuery))) return std::nullopt;
    platform::web::syncMapStorage();
    ++fRevision;
    return this->keyAt(fLibrary.selSet());  // the library chose what it added
  }
  // An archive already in the maps directory (a download), listed; its
  // key, or none.
  std::optional<std::string> adopt(const std::filesystem::path &archive) {
    if (!fLibrary.addOszToLibrary(archive, true, client::parseQuery(fQuery))) return std::nullopt;
    platform::web::syncMapStorage();
    ++fRevision;
    return this->keyAt(fLibrary.selSet());
  }
  // Whether a set of this online id is here already.
  [[nodiscard]] bool owns(long onlineId) const { return fLibrary.libraryIndexForSet(static_cast<int>(onlineId)) >= 0; }
  // A set taken off the disk: its archive's name, for saying so.
  std::string remove(std::string_view key) {
    const int index = this->indexOf(key);
    if (index < 0) return {};
    std::string name = fLibrary.deleteSet(static_cast<std::size_t>(index));
    fLibrary.rebuildVisible(client::parseQuery(fQuery));
    ++fRevision;
    return name;
  }
  // The library's own idea of what is chosen, kept in step with the
  // interface's: a sort keeps the choice, a search that hides it moves it.
  void choose(std::string_view key, int diff) {
    const int index = this->indexOf(key);
    if (index < 0) return;
    fLibrary.selSet() = index;
    fLibrary.selDiff() = std::max(0, diff);
  }
  [[nodiscard]] client::Loader &loader() noexcept { return fLoader; }
  [[nodiscard]] client::library::Library &library() noexcept { return fLibrary; }

 private:
  static constexpr std::string_view kGivenKey = "<command line>";
  [[nodiscard]] static std::string keyOf(const client::library::Entry &entry) {
    return entry.fPath.empty() ? std::string(kGivenKey) : entry.fPath.string();
  }
  [[nodiscard]] SetSummary summaryAt(int index) const {
    const auto &entry = fLibrary.sets()[static_cast<std::size_t>(index)];
    SetSummary s{.key = keyOf(entry)};
    const auto &infos = fLibrary.infosFor(index);
    s.difficulties = static_cast<int>(infos.size());
    if (!infos.empty()) {
      const osu::Metadata &meta = infos.front().fMeta;
      s.title = meta.fTitle;
      s.artist = meta.fArtist;
      s.creator = meta.fCreator;
      s.source = meta.fSource;
      s.starsLow = std::numeric_limits<double>::max();
      for (const osu::BeatmapInfo &info : infos) {
        const double stars = fRanked ? info.fStarsRanked : info.fStars;
        s.starsLow = std::min(s.starsLow, stars);
        s.starsHigh = std::max(s.starsHigh, stars);
        if (s.onlineId == 0 && info.fMeta.fBeatmapSetId > 0) s.onlineId = info.fMeta.fBeatmapSetId;
      }
    }
    return s;
  }

  client::Loader fLoader;
  client::library::Library fLibrary;
  std::filesystem::path fDir, fThumbs, fReplays;
  std::string fQuery;
  client::library::Sort fSort = client::library::Sort::kTitle;
  bool fRanked = false;
  std::string fGivenKey;
  std::uint64_t fRevision = 0, fArtRevision = 0;
  bool fOpened = false;
};

}  // namespace osu::svc
