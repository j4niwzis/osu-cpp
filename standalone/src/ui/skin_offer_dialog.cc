// osu.ui.skin_offer_dialog: the classic artwork offered, once, to a player
// with no skin of their own. What it is, where it comes from, the licence
// it comes under (to be read before saying yes), what is happening, and
// the two answers.
export module osu.ui.skin_offer_dialog;

import std;
import skiff.app;
import osu.ui.model;
import osu.ui.events;
import osu.ui.kit;

export namespace osu::ui {

inline auto skinOfferDialog() {
  using namespace skiff::ui;
  namespace sc = skiff::scene;
  const sc::Spec button{.width = 200.0f, .height = 46.0f};
  const auto wrapped = [](std::string text, float size, sc::Colour c) {
    auto t = words(std::move(text), size, c);
    t.setWrapped(true);
    return styled({.fillX = true}, std::move(t));
  };
  auto licence = words("", 12.0f, colour::kTextDim);
  licence.setWrapped(true);
  auto status = words("", 14.0f, colour::kAccent2);
  status.setWrapped(true);
  return spec_for<SkinAsk>([](const SkinAsk &a) { return sc::Spec{.visible = a.open}; },
      column(vbox(0.0f, {.fill = true, .background = 0xdc08060cu}),
             spacer(sc::axes::kY),
             column(vbox(12.0f, {.width = 700.0f, .height = 520.0f, .alignSelf = sc::align::kMiddle,
                                 .padding = sc::Margin::all(24.0f), .cornerRadius = 14.0f, .background = colour::kBackground5}),
                    words("Install optional classic artwork?", 24.0f, colour::kText, true),
                    wrapped("osu-cpp works without these optional files and uses fallback graphics. The download is pinned to "
                            "a WebOsu-2 revision. It contains osu!/lazer resources from ppy and resources from other authors.",
                            14.0f, colour::kTextDim),
                    wrapped("Sources: WebOsu-2, the original WebOsu, and ppy/osu-resources. The exact licence supplied with "
                            "the resources follows.",
                            14.0f, colour::kTextDim),
                    scrolled({.fillX = true, .grow = sc::axes::kY, .cornerRadius = 8.0f, .background = colour::kBackground6},
                             column(vbox(0.0f, {.fillX = true, .autoSize = sc::axes::kY, .padding = sc::Margin::all(10.0f)}),
                                    styled({.fillX = true}, text_for<Licence>([](const Licence &l) { return l.text; }, std::move(licence))))),
                    styled({.fillX = true}, text_for<SkinAsk>([](const SkinAsk &a) { return a.status; }, std::move(status))),
                    row(hbox(16.0f, {.autoSize = sc::axes::kBoth, .alignSelf = sc::align::kMiddle}),
                        spec_for<SkinAsk>([](const SkinAsk &a) { return sc::Spec{.disabled = a.downloading}; },
                                          SendButton<Asked>("Download", Asked{Ask::kSkinDownload}, button, buttonTheme(colour::kAccent))),
                        spec_for<SkinAsk>([](const SkinAsk &a) { return sc::Spec{.disabled = a.downloading}; },
                                          SendButton<Asked>("No thanks", Asked{Ask::kSkinDecline}, button,
                                                            buttonTheme(colour::kCard, colour::kAccent2))))),
             spacer(sc::axes::kY)));
}

}  // namespace osu::ui
