// osu.ui.main_menu: where the game opens. The logo -- pressed, song select
// -- and beside it the three ways on: play, settings, leave. Over the
// chosen set's background (the page's backdrop), with the song under it
// named in the corner, and how many maps there are.
export module osu.ui.main_menu;

import std;
import skiff.app;
import osu.ui.model;
import osu.ui.events;
import osu.ui.kit;
import osu.ui.nodes;

export namespace osu::ui {

inline auto mainMenu() {
  using namespace skiff::ui;
  namespace sc = skiff::scene;
  constexpr float kLogo = 320.0f;
  const sc::Spec button{.width = 280.0f, .height = 54.0f};
  return column(vbox(0.0f, {.fill = true}),
      // The song under the menus, top right.
      row(hbox(8.0f, {.fillX = true, .autoSize = sc::axes::kY, .padding = sc::Margin::all(18.0f)}),
          spacer(sc::axes::kX),
          text_for<NowPlaying>([](const NowPlaying &now) {
            return now.title.empty() ? std::string{} : std::format("♪  {} - {}", now.artist, now.title);
          }, line("", 15.0f, colour::kTextDim))),
      spacer(sc::axes::kY),
      row(hbox(56.0f, {.autoSize = sc::axes::kBoth, .alignSelf = sc::align::kMiddle}),
          pressed(GoTo{Screen::kSongSelect},
                  layers({.width = kLogo, .height = kLogo},
                         own(LogoDisc(kLogo)),
                         styled({.place = sc::anchor::kCentre}, words("osu!", 92.0f, colour::kText, true)))),
          column(vbox(14.0f, {.autoSize = sc::axes::kBoth, .alignSelf = sc::align::kMiddle}),
                 SendButton<GoTo>("Play", GoTo{Screen::kSongSelect}, button, buttonTheme(colour::kAccent, colour::kText, 20.0f)),
                 SendButton<GoTo>("Download beatmaps", GoTo{Screen::kDownload}, button, buttonTheme(colour::kBackground3, colour::kText, 20.0f)),
                 SendButton<OpenSettings>("Settings", OpenSettings{}, button, buttonTheme(colour::kBackground3, colour::kText, 20.0f)),
                 SendButton<Asked>("Exit", Asked{Ask::kQuit}, button, buttonTheme(colour::kBackground4, colour::kTextDim, 20.0f)))),
      spacer(sc::axes::kY),
      row(hbox(8.0f, {.fillX = true, .autoSize = sc::axes::kY, .padding = sc::Margin::all(18.0f)}),
          words("osu-cpp", 14.0f, colour::kTextFaint),
          spacer(sc::axes::kX),
          text_for<Counted>([](const Counted &c) {
            return c.loading ? std::string("reading the library…") : std::format("{} beatmap sets", c.total);
          }, line("", 14.0f, colour::kTextFaint))));
}

}  // namespace osu::ui
