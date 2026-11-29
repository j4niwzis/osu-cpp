// osu.ui.delete_dialog: lazer never deletes a beatmap without asking, and
// neither does this. Over everything, dimmed: what is about to go, and two
// buttons. The deletion is the game's (asked of the hooks).
export module osu.ui.delete_dialog;

import std;
import skiff.app;
import osu.ui.model;
import osu.ui.events;
import osu.ui.kit;

export namespace osu::ui {

inline auto deleteDialog() {
  using namespace skiff::ui;
  namespace sc = skiff::scene;
  const sc::Spec button{.width = 240.0f, .height = 48.0f};
  return spec_for<DeleteAsk>([](const DeleteAsk &ask) { return sc::Spec{.visible = ask.open}; },
      column(vbox(0.0f, {.fill = true, .background = 0xc808060cu}),
             spacer(sc::axes::kY),
             column(vbox(10.0f, {.width = 580.0f, .autoSize = sc::axes::kY, .alignSelf = sc::align::kMiddle,
                                 .padding = sc::Margin::all(24.0f), .cornerRadius = 12.0f, .background = colour::kBackground5}),
                    styled({.alignSelf = sc::align::kMiddle}, words("Confirm deletion of", 16.0f, colour::kTextDim)),
                    styled({.alignSelf = sc::align::kMiddle},
                           text_for<DeleteAsk>([](const DeleteAsk &ask) { return ask.title; }, words("", 21.0f, colour::kText, true))),
                    styled({.alignSelf = sc::align::kMiddle},
                           text_for<DeleteAsk>([](const DeleteAsk &ask) {
                             return std::format("{} difficult{} will be removed from disk", ask.difficulties,
                                                ask.difficulties == 1 ? "y" : "ies");
                           }, words("", 13.0f, colour::kTextFaint))),
                    row(hbox(20.0f, {.autoSize = sc::axes::kBoth, .alignSelf = sc::align::kMiddle, .margin = sc::Margin{14.0f, 0.0f, 0.0f, 0.0f}}),
                        SendButton<Asked>("Yes. Totally. Delete it.", Asked{Ask::kConfirmDelete}, button,
                                          buttonTheme(colour::kCard, colour::kDanger)),
                        SendButton<CancelDelete>("Cancel", CancelDelete{}, button, buttonTheme(colour::kCard, colour::kAccent2)))),
             spacer(sc::axes::kY)));
}

}  // namespace osu::ui
