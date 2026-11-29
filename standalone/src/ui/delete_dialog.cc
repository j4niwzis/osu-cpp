// osu.ui.delete_dialog: lazer never deletes a beatmap without asking, and
// neither does this. Over everything, dimmed: what is about to go, and two
// buttons. The deletion is the game's (client::App::confirmDelete).
export module osu.ui.delete_dialog;

import std;
import skiff.app;
import client.palette;
import app;
import osu.ui.model;

export namespace osu::ui {

struct ConfirmDelete {};
struct CancelDelete {};

namespace detail {
[[nodiscard]] inline skiff::widgets::Theme deleteButtonTheme(skiff::scene::Colour text) {
  auto theme = skiff::widgets::theme();
  theme.fSurface = client::palette::kCardBg;
  theme.fSurfaceHover = client::palette::kBackground4;
  theme.fText = text;
  theme.fCorner = 10.0f;
  theme.fFontSize = 15.0f;
  return theme;
}
// Room that takes what is left along y: centres what it is put around.
inline auto spacer() {
  using namespace skiff::ui;
  return column(vbox(0.0f, {.grow = skiff::scene::axes::kY}));
}
}  // namespace detail

inline auto deleteDialog() {
  using namespace skiff::ui;
  namespace scene = skiff::scene;
  const auto closed = [] { return model::over<DeleteAsk>(model::setTo(DeleteAsk{})); };
  return handlers(
      handle<ConfirmDelete>([closed] {
        client::App::current().confirmDelete();
        return closed();
      }),
      handle<CancelDelete>([closed] {
        client::App::current().cancelDelete();
        return closed();
      }),
      spec_for<DeleteAsk>([](const DeleteAsk &ask) { return scene::Spec{.visible = ask.open}; },
          column(vbox(0.0f, {.fill = true, .background = 0xc808060cu}),
              detail::spacer(),
              column(vbox(8.0f, {.width = 560.0f, .height = 240.0f, .alignSelf = scene::align::kMiddle,
                                 .padding = scene::Margin::all(20.0f), .cornerRadius = 12.0f,
                                 .background = client::palette::kBackground5}),
                  styled({.alignSelf = scene::align::kMiddle}, Text("Confirm deletion of", 16.0f, 0xbfffffffu)),
                  styled({.alignSelf = scene::align::kMiddle},
                         text_for<DeleteAsk>([](const DeleteAsk &ask) { return ask.title; }, Text("", 20.0f, 0xffffffffu, true))),
                  styled({.alignSelf = scene::align::kMiddle},
                         text_for<DeleteAsk>([](const DeleteAsk &ask) {
                           return std::format("{} difficulties will be removed from disk", ask.difficulties);
                         }, Text("", 13.0f, 0x99ffffffu))),
                  detail::spacer(),
                  row(hbox(20.0f, {.autoSize = scene::axes::kBoth, .alignSelf = scene::align::kMiddle}),
                      SendButton<ConfirmDelete>(detail::deleteButtonTheme(0xffff6e6eu), "Yes. Totally. Delete it.", ConfirmDelete{}),
                      SendButton<CancelDelete>(detail::deleteButtonTheme(client::palette::kAccent2), "Cancel", CancelDelete{}))),
              detail::spacer())));
}

}  // namespace osu::ui
