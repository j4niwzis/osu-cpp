// client.listing: what the beatmap listing is made of -- the filters osu!'s
// search takes, in the order lazer lists them, and a set as a mirror
// describes it -- without the screen that showed it (which is now the
// interface's, in skiff's combinators). client.mirrors fills these.
export module client.listing;

import std;
import skia;

export namespace client::listing {

// ---- OverlayColourProvider(OverlayColourScheme.Blue), hue 200 -------------
// Colour4.FromHSL(200/360, saturation, lightness), evaluated once here.
inline constexpr skia::SkColor kColour1 = skia::colorSetARGB(255, 102, 204, 255);
inline constexpr skia::SkColor kContent1 = skia::colorSetARGB(255, 255, 255, 255);
inline constexpr skia::SkColor kContent2 = skia::colorSetARGB(255, 219, 233, 240);
inline constexpr skia::SkColor kLight1 = skia::colorSetARGB(255, 184, 211, 224);
inline constexpr skia::SkColor kLight2 = skia::colorSetARGB(255, 166, 200, 217);
inline constexpr skia::SkColor kLight3 = skia::colorSetARGB(255, 148, 189, 209);
inline constexpr skia::SkColor kColour3 = skia::colorSetARGB(255, 51, 153, 204);
inline constexpr skia::SkColor kDark3 = skia::colorSetARGB(255, 51, 68, 76);
inline constexpr skia::SkColor kDark6 = skia::colorSetARGB(255, 20, 27, 31);
inline constexpr skia::SkColor kForeground1 = skia::colorSetARGB(255, 143, 156, 163);
inline constexpr skia::SkColor kBackground2 = skia::colorSetARGB(255, 69, 79, 84);
inline constexpr skia::SkColor kBackground3 = skia::colorSetARGB(255, 57, 66, 70);
inline constexpr skia::SkColor kBackground4 = skia::colorSetARGB(255, 46, 53, 56);
inline constexpr skia::SkColor kBackground5 = skia::colorSetARGB(255, 34, 40, 42);
inline constexpr skia::SkColor kBackground6 = skia::colorSetARGB(255, 23, 26, 28);

// ---- Filter values, in the order lazer lists them -------------------------
enum class Category : int {
  kAny, kLeaderboard, kRanked, kQualified, kLoved, kFavourites, kPending, kWip,
  kGraveyard, kMine
};
enum class Genre : int {
  kAny, kUnspecified, kVideoGame, kAnime, kRock, kPop, kOther, kNovelty,
  kHipHop, kElectronic, kMetal, kClassical, kFolk, kJazz
};
// In display order, which SearchLanguage sets with [Order] attributes rather
// than by enum value.
enum class Language : int {
  kAny, kEnglish, kChinese, kFrench, kGerman, kItalian, kJapanese, kKorean,
  kSpanish, kSwedish, kRussian, kPolish, kInstrumental, kOther, kUnspecified
};
enum class Played : int { kAny, kPlayed, kUnplayed };
enum class Explicit : int { kHide, kShow };
enum class Sort : int {
  kTitle, kArtist, kDifficulty, kUpdated, kRanked, kRating, kPlays,
  kFavourites, kRelevance, kNominations
};
enum class CardSize : int { kNormal, kExtra };

inline constexpr const char *kCategoryLabels[] = {
    "Any",        "Has Leaderboard", "Ranked",    "Qualified", "Loved",
    "Favourites", "Pending",         "WIP", "Graveyard", "My Maps"};
inline constexpr const char *kGenreLabels[] = {
    "Any",     "Unspecified", "Video Game", "Anime",      "Rock",
    "Pop",     "Other",       "Novelty",    "Hip Hop",    "Electronic",
    "Metal",   "Classical",   "Folk",       "Jazz"};
inline constexpr const char *kLanguageLabels[] = {
    "Any",     "English",  "Chinese",      "French",  "German",
    "Italian", "Japanese", "Korean",       "Spanish", "Swedish",
    "Russian", "Polish",   "Instrumental", "Other",   "Unspecified"};
inline constexpr const char *kGeneralLabels[] = {
    "Recommended difficulty", "Include converted beatmaps",
    "Subscribed mappers", "Spotlights", "Featured Artists"};
inline constexpr const char *kRulesetLabels[] = {"osu!", "osu!taiko",
                                                 "osu!catch", "osu!mania"};
inline constexpr const char *kExtraLabels[] = {"Has Video", "Has Storyboard"};
inline constexpr const char *kRankLabels[] = {"XH", "X", "SH", "S",
                                              "A",  "B", "C",  "D"};
inline constexpr const char *kPlayedLabels[] = {"Any", "Played", "Unplayed"};
inline constexpr const char *kExplicitLabels[] = {"Hide", "Show"};
inline constexpr const char *kSortLabels[] = {
    "Title",  "Artist",     "Difficulty", "Updated",   "Ranked",
    "Rating", "Play Count", "Favourites", "Relevance", "Nominations"};

// General/Extra/Ranks are multiple-selection rows; the rest are single.
struct Filters {
  std::string fQuery;
  std::array<bool, 5> fGeneral{false, false, false, false, true}; // Featured
  int fRuleset = 0;
  Category fCategory = Category::kLeaderboard; // lazer's default
  Genre fGenre = Genre::kAny;
  Language fLanguage = Language::kAny;
  std::array<bool, 2> fExtra{};
  std::array<bool, 8> fRanks{};
  Played fPlayed = Played::kAny;
  Explicit fExplicit = Explicit::kHide;
  Sort fSort = Sort::kRanked;
  bool fDescending = true;
  CardSize fCardSize = CardSize::kNormal;
};

// One beatmap set in the listing, with everything a card draws.
struct Entry {
  long fSetId = -1;
  // Any one beatmap of the set. A mirror that serves artwork and previews is
  // asked for a beatmap: the set id answers 404 for everything but the sets
  // whose id happens to also be one.
  long fMapId = -1;
  std::string fTitle, fTitleUnicode, fArtist, fArtistUnicode, fCreator;
  std::string fStatus;
  std::string fUpdated;   // yyyy-mm-dd, for the date statistic
  std::string fSource;
  struct Difficulty {
    std::string fVersion;
    float fStars = 0.0f;
    int fMode = 0;
    double fLengthMs = 0.0;
    double fCs = 0.0, fAr = 0.0, fOd = 0.0, fHp = 0.0;
    int fMaxCombo = 0;
  };
  std::vector<Difficulty> fDiffs; // sorted by star rating, as lazer lists them
  float fStarsMin = 0.0f, fStarsMax = 0.0f;
  int fDiffCount = 0;
  double fBpm = 0.0;
  long fPlayCount = 0, fFavouriteCount = 0;
  int fGenre = 0, fLanguage = 0; // osu! ids
  std::string fCardCover, fFullCover; // covers.card@2x / covers.cover@2x
  std::string fTags;
  std::vector<int> fRatings; // the 1..10 histogram osu! returns
  skia::Sp<skia::SkImage> fPageCover; // the big cover, fetched on demand
  enum class Cover : std::uint8_t { kNone, kFetching, kReady, kFailed };
  Cover fPageCoverSt = Cover::kNone;
  // Which of the hosts that serve artwork is being tried. They do not all
  // have every set, so a refusal moves on to the next rather than leaving
  // the panel blank.
  std::uint8_t fPageCoverHost = 0;
  bool fVideo = false, fStoryboard = false, fNsfw = false, fSpotlight = false;
  bool fFeatured = false;  // track_id != null
  double fRating = 0.0;
  std::int64_t fRankedDate = 0; // sortable stamp, 0 when unranked
  std::int64_t fUpdatedDate = 0;
  enum class St : std::uint8_t { kIdle, kFetching, kDone, kError };
  St fSt = St::kIdle;
  float fProgress = 0.0f;
  enum class Thumb : std::uint8_t { kNone, kFetching, kReady, kFailed };
  Thumb fThumbSt = Thumb::kNone;
  std::uint8_t fThumbHost = 0;
  // When every host has refused, when to walk them again, and how many times
  // that has been done. A mirror turning requests away is a moment, not a
  // verdict about the set.
  double fThumbAgainAt = 0.0;
  std::uint8_t fThumbRounds = 0;
  skia::Sp<skia::SkImage> fThumb;
};

// ---- BeatmapCard metrics --------------------------------------------------
inline constexpr float kCardWidth = 345.0f;       // BeatmapCard.WIDTH
inline constexpr float kCardNormalHeight = 80.0f; // BeatmapCardNormal.HEIGHT
inline constexpr float kCardExtraHeight = 112.0f; // BeatmapCardExtra height
inline constexpr float kCardCorner = 8.0f;        // BeatmapCard.CORNER_RADIUS
inline constexpr float kCardSpacing = 10.0f;
inline constexpr float kButtonsCollapsed = kCardCorner;
inline constexpr float kButtonsExpanded = 24.0f;
inline constexpr float kTransitionMs = 360.0f;    // BeatmapCard.TRANSITION_DURATION
inline constexpr float kHorizontalPadding = 50.0f; // WaveOverlayContainer
inline constexpr float kPanelPadding = 20.0f;      // panelTarget horizontal
inline constexpr float kRowLabelWidth = 100.0f;    // BeatmapSearchFilterRow grid
inline constexpr float kRowSpacing = 5.0f;
inline constexpr float kTabSpacing = 10.0f;
inline constexpr float kFilterFontSize = 13.0f;
// FillFlowContainer auto-sizes a row to its text; 13px Torus lands here.
inline constexpr float kFilterLineHeight = 16.0f;
inline constexpr float kSortBarHeight = 40.0f;
inline constexpr float kExpandedMaxHeight = 200.0f; // ExpandedContentScrollContainer
inline constexpr float kExpandDelayMs = 100.0f;     // BeatmapCardContent.ExpandAfterDelay
inline constexpr float kBackInset = 12.0f;
inline constexpr float kBackSize = 44.0f;


}  // namespace client::listing
