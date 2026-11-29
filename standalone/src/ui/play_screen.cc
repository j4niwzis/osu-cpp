// osu.ui.play_screen: a play, and what is over it when it stops. The
// playfield is the game's own drawing (Playfield); over it, while paused
// or failed, the dim and the three ways on -- continue (not after a
// failure), retry, quit -- with how many tries this map has had.
export module osu.ui.play_screen;

import std;
import skiff.app;
import osu.ui.model;
import osu.ui.events;
import osu.ui.kit;
import osu.ui.nodes;

export namespace osu::ui {

inline auto playScreen() {
  using namespace skiff::ui;
  namespace sc = skiff::scene;
  const sc::Spec button{.width = 320.0f, .height = 56.0f, .alignSelf = sc::align::kMiddle};
  return layers({.fill = true},
      own(Playfield{}),
      spec_for<Paused>([](const Paused &p) { return sc::Spec{.visible = p.open}; },
          column(vbox(16.0f, {.fill = true, .background = colour::kDim}),
                 spacer(sc::axes::kY),
                 styled({.alignSelf = sc::align::kMiddle},
                        text_for<Paused>([](const Paused &p) { return p.failed ? std::string("failed") : std::string("paused"); },
                                         words("", 54.0f, colour::kText, true))),
                 styled({.alignSelf = sc::align::kMiddle},
                        text_for<Paused>([](const Paused &p) {
                          return std::format("{}% through{}", static_cast<int>(p.progress * 100.0f),
                                             p.retries > 0 ? std::format("   ·   retry #{}", p.retries) : std::string{});
                        }, words("", 16.0f, colour::kTextDim))),
                 spec_for<Paused>([](const Paused &p) { return sc::Spec{.visible = !p.failed}; },
                                  SendButton<Asked>("Continue", Asked{Ask::kResume}, button, buttonTheme(colour::kOk, 0xff17131eu, 20.0f))),
                 SendButton<Asked>("Retry", Asked{Ask::kRetry}, button, buttonTheme(colour::kMeh, 0xff17131eu, 20.0f)),
                 SendButton<Asked>("Quit to song select", Asked{Ask::kQuitPlay}, button, buttonTheme(colour::kDanger, colour::kText, 20.0f)),
                 spacer(sc::axes::kY))));
}

}  // namespace osu::ui
