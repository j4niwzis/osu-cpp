// osu.ui.notice: a word in the bottom right for a few seconds (lazer's
// notifications): an import done, a set deleted, something that failed.
// The hooks put it there and take it away.
export module osu.ui.notice;

import std;
import skiff.app;
import osu.ui.model;
import osu.ui.kit;

export namespace osu::ui {

inline auto notice() {
  using namespace skiff::ui;
  namespace sc = skiff::scene;
  return column(vbox(0.0f, {.fill = true, .padding = sc::Margin::all(20.0f)}),
      spacer(sc::axes::kY),
      spec_for<Notice>([](const Notice &n) {
        return sc::Spec{.visible = !n.text.empty(), .border = sc::Border{.colour = n.colour, .width = 2.0f}};
      },
      column(vbox(0.0f, {.autoSize = sc::axes::kBoth, .alignSelf = sc::align::kEnd, .maxWidth = 460.0f,
                         .padding = sc::Margin::all(14.0f), .cornerRadius = 10.0f, .background = colour::kBackground5}),
             text_for<Notice>([](const Notice &n) { return n.text; }, words("", 15.0f, colour::kText)))));
}

}  // namespace osu::ui
