// osu.ui.song_select: choosing what to play. Along the top, the search
// (typed anywhere: the hooks put every key into it, as lazer keeps its box
// focused), the order and the count; on the left the chosen set and its
// difficulties; on the right the sets the search lets through, the chosen
// one lit (the hooks keep a window of them around it); along the bottom,
// back, mods, random, delete and play.
export module osu.ui.song_select;

import std;
import skiff.app;
import client.library;
import osu.ui.model;
import osu.ui.events;
import osu.ui.kit;

export namespace osu::ui {

namespace detail {
namespace sc = skiff::scene;

[[nodiscard]] inline std::string starsText(double stars) { return std::format("★ {:.2f}", stars); }

// A set in the list: its title, its artist and mapper, its range of stars.
inline auto setRow(const SetRow &it) {
  using namespace skiff::ui;
  return pressed(ChooseSet{it.key},
      spec_for<SetRow>([](const SetRow &r) {
        return sc::Spec{.background = r.chosen ? colour::kCardChosen : colour::kCard,
                        .border = r.chosen ? std::optional<sc::Border>(sc::Border{.colour = colour::kAccent, .width = 2.0f})
                                           : std::optional<sc::Border>(sc::Border{.colour = colour::kClear, .width = 2.0f})};
      },
      column(vbox(3.0f, {.fillX = true, .autoSize = sc::axes::kY, .padding = sc::Margin::all(12.0f), .cornerRadius = 10.0f,
                         .hoverBackground = colour::kCardHover}),
             text_for<SetRow>([](const SetRow &r) { return r.title; }, line("", 18.0f, colour::kText, true)),
             text_for<SetRow>([](const SetRow &r) { return std::format("{}  //  {}", r.artist, r.creator); },
                              line("", 14.0f, colour::kTextDim)),
             text_for<SetRow>([](const SetRow &r) {
               return r.difficulties <= 1 ? starsText(r.starsHigh)
                                          : std::format("{} difficulties  {:.2f}–{:.2f}★", r.difficulties, r.starsLow, r.starsHigh);
             }, line("", 13.0f, colour::kTextFaint)))));
}

// A difficulty of the chosen set: its name and stars, coloured by them.
inline auto diffRow(const DiffRow &it) {
  using namespace skiff::ui;
  return pressed(ChooseDiff{it.key},
      spec_for<DiffRow>([](const DiffRow &d) {
        return sc::Spec{.background = d.chosen ? colour::kCardChosen : colour::kCard};
      },
      row(hbox(10.0f, {.fillX = true, .autoSize = sc::axes::kY, .padding = sc::Margin::all(10.0f), .cornerRadius = 8.0f,
                       .hoverBackground = colour::kCardHover}),
          spec_for<DiffRow>([](const DiffRow &d) {
            return sc::Spec{.width = 6.0f, .height = 22.0f, .cornerRadius = 3.0f, .background = starColour(d.stars)};
          }, column(vbox())),
          text_for<DiffRow>([](const DiffRow &d) { return d.version; }, line("", 15.0f, colour::kText, true)),
          spacer(sc::axes::kX),
          text_for<DiffRow>([](const DiffRow &d) { return starsText(d.stars); }, words("", 14.0f, colour::kTextDim)))));
}

// A kept replay of the chosen difficulty: its grade, score and hits;
// pressed, watched.
inline auto replayRow(const ReplayRow &it) {
  using namespace skiff::ui;
  return pressed(WatchReplay{it.key},
      row(hbox(10.0f, {.fillX = true, .autoSize = sc::axes::kY, .padding = sc::Margin::all(8.0f), .cornerRadius = 8.0f,
                       .background = colour::kCard, .hoverBackground = colour::kCardHover}),
          text_for<ReplayRow>([](const ReplayRow &r) { return r.grade.empty() ? std::string("?") : r.grade; },
                              words("", 18.0f, colour::kAccent, true)),
          column(vbox(2.0f, {.grow = sc::axes::kX, .autoSize = sc::axes::kY}),
                 text_for<ReplayRow>([](const ReplayRow &r) { return r.label; }, line("", 13.0f, colour::kText)),
                 text_for<ReplayRow>([](const ReplayRow &r) {
                   return std::format("{:L}   {}x   {} / {} / {} / {}{}", r.score, r.maxCombo, r.great, r.ok, r.meh, r.miss,
                                      r.legacyRules ? "   (old rules)" : "");
                 }, line("", 12.0f, colour::kTextDim)))));
}

// The chosen set, as the panel on the left says it.
inline auto chosenPanel() {
  using namespace skiff::ui;
  return column(vbox(6.0f, {.fillX = true, .autoSize = sc::axes::kY, .padding = sc::Margin::all(18.0f), .cornerRadius = 12.0f,
                            .background = colour::kPanel}),
      text_for<ChosenInfo>([](const ChosenInfo &i) { return i.title.empty() ? std::string("No beatmap chosen") : i.title; },
                           line("", 26.0f, colour::kText, true)),
      text_for<ChosenInfo>([](const ChosenInfo &i) { return i.artist; }, line("", 17.0f, colour::kTextDim)),
      text_for<ChosenInfo>([](const ChosenInfo &i) {
        return i.creator.empty() ? std::string{} : std::format("mapped by {}", i.creator);
      }, line("", 14.0f, colour::kTextFaint)),
      text_for<ChosenInfo>([](const ChosenInfo &i) { return i.source.empty() ? std::string{} : std::format("from {}", i.source); },
                           line("", 13.0f, colour::kTextFaint)),
      text_for<ChosenInfo>([](const ChosenInfo &i) {
        return i.version.empty() ? std::string{}
                                 : std::format("{}   ★ {:.2f}   ⏱ {}   {} objects", i.version, i.stars, minutes(i.lengthMs), i.objects);
      }, line("", 14.0f, colour::kAccent2, true)),
      text_for<ChosenInfo>([](const ChosenInfo &i) {
        return i.version.empty() ? std::string{} : std::format("AR {:.1f}   CS {:.1f}   OD {:.1f}   HP {:.1f}", i.ar, i.cs, i.od, i.hp);
      }, line("", 14.0f, colour::kTextDim)));
}

inline auto footerButton(std::string label, auto event, sc::Colour surface, float width = 140.0f) {
  using namespace skiff::ui;
  return SendButton<decltype(event)>(std::move(label), event, sc::Spec{.width = width, .height = 46.0f}, buttonTheme(surface));
}
}  // namespace detail

inline auto songSelect() {
  using namespace skiff::ui;
  namespace sc = skiff::scene;
  using client::library::Sort;
  return column(vbox(0.0f, {.fill = true}),
      // Search, order, count.
      row(hbox(18.0f, {.fillX = true, .autoSize = sc::axes::kY, .padding = sc::Margin::all(16.0f), .background = colour::kPanel}),
          text_for<Search>([](const Search &s) { return s.text.empty() ? std::string("type to search") : s.text; },
                           line("", 18.0f, colour::kText, true)),
          spacer(sc::axes::kX),
          bound<skiff::model::Field<&Search::sort>>(ChoiceTabs<Sort>({{"Title", Sort::kTitle},
                                                                      {"Artist", Sort::kArtist},
                                                                      {"Mapper", Sort::kAuthor},
                                                                      {"Stars", Sort::kDifficulty},
                                                                      {"Length", Sort::kLength}})),
          text_for<Counted>([](const Counted &c) {
            return c.loading ? std::string("reading…") : std::format("{} of {}", c.listed, c.total);
          }, words("", 15.0f, colour::kTextDim))),
      // The chosen set on the left, the list on the right.
      row(hbox(18.0f, {.fillX = true, .grow = sc::axes::kY, .padding = sc::Margin::all(16.0f)}),
          column(vbox(12.0f, {.width = 520.0f, .fillY = true}),
                 detail::chosenPanel(),
                 scrolled({.fillX = true, .grow = sc::axes::kY},
                          column(vbox(6.0f, {.fillX = true, .autoSize = sc::axes::kY}),
                                 each<std::string, DiffRow>([](const DiffRow &d) { return detail::diffRow(d); },
                                                            vbox(6.0f, {.fillX = true, .autoSize = sc::axes::kY})),
                                 styled({.margin = sc::Margin{12.0f, 0.0f, 0.0f, 0.0f}}, words("replays", 15.0f, colour::kAccent, true)),
                                 each<std::string, ReplayRow>([](const ReplayRow &r) { return detail::replayRow(r); },
                                                              vbox(6.0f, {.fillX = true, .autoSize = sc::axes::kY}))))),
          scrolled({.grow = sc::axes::kX, .fillY = true},
                   each<std::string, SetRow>([](const SetRow &s) { return detail::setRow(s); },
                                             vbox(8.0f, {.fillX = true, .autoSize = sc::axes::kY})))),
      // What can be done.
      row(hbox(12.0f, {.fillX = true, .autoSize = sc::axes::kY, .padding = sc::Margin::all(14.0f), .background = colour::kPanel}),
          detail::footerButton("Back", GoTo{Screen::kMainMenu}, colour::kBackground3),
          detail::footerButton("Mods", OpenMods{}, colour::kBackground3),
          detail::footerButton("Random", Asked{Ask::kRandomSet}, colour::kBackground3),
          detail::footerButton("Delete", AskDelete{}, colour::kBackground3),
          detail::footerButton("Download", GoTo{Screen::kDownload}, colour::kBackground3),
          spacer(sc::axes::kX),
          detail::footerButton("Play", Asked{Ask::kPlay}, colour::kAccent, 200.0f)));
}

}  // namespace osu::ui
