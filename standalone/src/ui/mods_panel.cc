// osu.ui.mods_panel: the mods the next play is played with, a switch each,
// grouped as osu! groups them: easier, harder, and the map playing itself.
// The hooks give them to the game (osu::svc::Game::setMods) as they change.
export module osu.ui.mods_panel;

import std;
import skiff.app;
import osu.ui.model;
import osu.ui.events;
import osu.ui.kit;

export namespace osu::ui {

namespace detail {
template <auto Member> auto modRow(std::string name, std::string says, skiff::scene::Colour c) {
  using namespace skiff::ui;
  namespace sc = skiff::scene;
  return row(hbox(12.0f, {.fillX = true, .autoSize = sc::axes::kY, .padding = sc::Margin::all(10.0f), .cornerRadius = 8.0f,
                          .background = colour::kCard}),
             column(vbox(2.0f, {.grow = sc::axes::kX, .autoSize = sc::axes::kY}),
                    words(std::move(name), 16.0f, c, true),
                    line(std::move(says), 13.0f, colour::kTextDim)),
             bound<skiff::model::Field<Member>>(ToggleField()));
}
}  // namespace detail

inline auto modsPanel() {
  using namespace skiff::ui;
  namespace sc = skiff::scene;
  return spec_for<ModsOpen>([](const ModsOpen &o) { return sc::Spec{.visible = o.open}; },
      column(vbox(0.0f, {.fill = true, .background = 0x9008060cu}),
          spacer(sc::axes::kY),
          column(vbox(8.0f, {.width = 560.0f, .autoSize = sc::axes::kY, .alignSelf = sc::align::kMiddle,
                             .padding = sc::Margin::all(22.0f), .cornerRadius = 14.0f, .background = colour::kBackground5}),
                 row(hbox(8.0f, {.fillX = true, .autoSize = sc::axes::kY}),
                     words("mods", 28.0f, colour::kText, true),
                     spacer(sc::axes::kX),
                     SendButton<CloseMods>("Done", CloseMods{}, sc::Spec{.width = 100.0f, .height = 38.0f}, buttonTheme(colour::kAccent))),
                 words("difficulty reduction", 14.0f, colour::kOk, true),
                 detail::modRow<&Mods::easy>("Easy", "larger circles, more forgiving timing", colour::kOk),
                 detail::modRow<&Mods::noFail>("No Fail", "you can't fail, no matter what", colour::kOk),
                 detail::modRow<&Mods::halfTime>("Half Time", "less zoom", colour::kOk),
                 words("difficulty increase", 14.0f, colour::kMeh, true),
                 detail::modRow<&Mods::hardRock>("Hard Rock", "everything just got a bit harder", colour::kMeh),
                 detail::modRow<&Mods::doubleTime>("Double Time", "zoooooooooom", colour::kMeh),
                 detail::modRow<&Mods::hidden>("Hidden", "play with no approach circles and fading circles", colour::kMeh),
                 words("automation", 14.0f, colour::kAccent2, true),
                 detail::modRow<&Mods::autoplay>("Autoplay", "watch a perfect automated play through the song", colour::kAccent2)),
          spacer(sc::axes::kY)));
}

}  // namespace osu::ui
