// osu.ui.download_screen: the beatmap listing, lazer's, from the mirrors
// (client::mirrors). The search typed anywhere (as in song select), the
// category and the order; a card for each set found -- its cover, title,
// artist and mapper, its stars and its counts -- with a preview and a
// download, and what became of the download. More pages as asked.
export module osu.ui.download_screen;

import std;
import skiff.app;
import osu.ui.model;
import osu.ui.events;
import osu.ui.kit;
import osu.ui.nodes;

export namespace osu::ui {

namespace detail {
namespace sc = skiff::scene;

[[nodiscard]] inline std::string foundState(const Found &f) {
  switch (f.state) {
    case 1: return std::format("downloading {}%", static_cast<int>(f.progress * 100.0f));
    case 2: return "in the library";
    case 3: return "download failed";
    default: return f.previewing ? std::string("♪ previewing") : std::string{};
  }
}
[[nodiscard]] inline std::string count(long n) {
  if (n >= 1'000'000) return std::format("{:.1f}M", static_cast<double>(n) / 1e6);
  if (n >= 1'000) return std::format("{:.1f}k", static_cast<double>(n) / 1e3);
  return std::to_string(n);
}

inline auto foundCard(const Found &found) {
  using namespace skiff::ui;
  const sc::Spec small{.width = 120.0f, .height = 36.0f};
  return row(hbox(16.0f, {.fillX = true, .autoSize = sc::axes::kY, .padding = sc::Margin::all(12.0f), .cornerRadius = 12.0f,
                          .background = colour::kCard, .hoverBackground = colour::kCardHover}),
      projected<Found>([](const Found &f) { return f.setId; }, own(Cover(150.0f, 96.0f))),
      column(vbox(4.0f, {.grow = sc::axes::kX, .autoSize = sc::axes::kY, .alignSelf = sc::align::kMiddle}),
             text_for<Found>([](const Found &f) { return f.title; }, line("", 19.0f, colour::kText, true)),
             text_for<Found>([](const Found &f) { return f.artist; }, line("", 15.0f, colour::kTextDim)),
             text_for<Found>([](const Found &f) {
               return std::format("mapped by {}   ·   {}", f.creator, f.status);
             }, line("", 13.0f, colour::kTextFaint)),
             text_for<Found>([](const Found &f) {
               return std::format("{} difficult{}  {:.2f}–{:.2f}★   ·   {:.0f} BPM   ·   ▶ {}   ♥ {}", f.difficulties,
                                  f.difficulties == 1 ? "y" : "ies", f.starsLow, f.starsHigh, f.bpm, count(f.plays), count(f.favourites));
             }, line("", 13.0f, colour::kAccent2))),
      column(vbox(6.0f, {.autoSize = sc::axes::kBoth, .alignSelf = sc::align::kMiddle}),
             SendButton<PreviewSet>("Preview", PreviewSet{found.setId}, small, buttonTheme(colour::kBackground3)),
             SendButton<DownloadSet>("Download", DownloadSet{found.setId}, small, buttonTheme(colour::kAccent)),
             styled({.alignSelf = sc::align::kMiddle},
                    text_for<Found>([](const Found &f) { return foundState(f); }, words("", 12.0f, colour::kTextDim)))));
}
}  // namespace detail

inline auto downloadScreen() {
  using namespace skiff::ui;
  namespace sc = skiff::scene;
  return column(vbox(0.0f, {.fill = true}),
      column(vbox(10.0f, {.fillX = true, .autoSize = sc::axes::kY, .padding = sc::Margin::all(16.0f), .background = colour::kPanel}),
             row(hbox(16.0f, {.fillX = true, .autoSize = sc::axes::kY}),
                 SendButton<GoTo>("Back", GoTo{Screen::kSongSelect}, sc::Spec{.width = 100.0f, .height = 40.0f}, buttonTheme(colour::kBackground3)),
                 text_for<Listing>([](const Listing &l) { return l.query.empty() ? std::string("type to search the listing") : l.query; },
                                   line("", 20.0f, colour::kText, true)),
                 spacer(sc::axes::kX),
                 text_for<ListingState>([](const ListingState &s) {
                   return s.searching ? std::string("searching…") : std::format("{} found", s.found);
                 }, words("", 15.0f, colour::kTextDim))),
             bound<skiff::model::Field<&Listing::category>>(ChoiceTabs<int>({{"Any", 0},
                                                                             {"Has leaderboard", 1},
                                                                             {"Ranked", 2},
                                                                             {"Qualified", 3},
                                                                             {"Loved", 4},
                                                                             {"Pending", 6},
                                                                             {"WIP", 7},
                                                                             {"Graveyard", 8}})),
             bound<skiff::model::Field<&Listing::sort>>(ChoiceTabs<int>({{"Title", 0},
                                                                         {"Artist", 1},
                                                                         {"Difficulty", 2},
                                                                         {"Ranked", 4},
                                                                         {"Rating", 5},
                                                                         {"Plays", 6},
                                                                         {"Favourites", 7}}))),
      scrolled({.fillX = true, .grow = sc::axes::kY},
               column(vbox(10.0f, {.fillX = true, .autoSize = sc::axes::kY, .padding = sc::Margin::all(16.0f)}),
                      each<std::string, Found>([](const Found &f) { return detail::foundCard(f); },
                                               vbox(10.0f, {.fillX = true, .autoSize = sc::axes::kY})),
                      styled({.alignSelf = sc::align::kMiddle},
                             SendButton<Asked>("More", Asked{Ask::kMoreListing}, sc::Spec{.width = 200.0f, .height = 44.0f},
                                               buttonTheme(colour::kBackground3))))),
      row(hbox(8.0f, {.fillX = true, .autoSize = sc::axes::kY, .padding = sc::Margin::all(10.0f), .background = colour::kPanel}),
          text_for<ListingState>([](const ListingState &s) { return s.status; }, line("", 13.0f, colour::kTextFaint))));
}

}  // namespace osu::ui
