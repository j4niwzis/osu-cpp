// osu.ui.page: the window's tree. Under everything, the chosen set's
// background (not during a play); over it the screen that is up, then the
// panels and dialogs, each shown where its part says it is open, and the
// notice in the corner. The one scope, state<Osu>, answers every event the
// screens send: what only moves the interface, here, as an edit; what
// needs the game, asked of the hooks (osu.ui.events: ask).
export module osu.ui.page;

import std;
import skiff.app;
import osu.ui.model;
import osu.ui.events;
import osu.ui.kit;
import osu.ui.nodes;
import osu.ui.main_menu;
import osu.ui.song_select;
import osu.ui.play_screen;
import osu.ui.results;
import osu.ui.download_screen;
import osu.svc.game;
import osu.ui.settings_panel;
import osu.ui.mods_panel;
import osu.ui.delete_dialog;
import osu.ui.notice;
import osu.ui.skin_offer_dialog;

export namespace osu::ui {

namespace detail {
// A screen shown while it is the one up.
template <class D> auto screen(Screen which, D view) {
  return skiff::ui::spec_for<OnScreen>([which](const OnScreen &on) { return skiff::scene::Spec{.visible = on.screen == which}; },
                                       std::move(view));
}
template <class T> auto setTo(T value) { return skiff::model::over<T>(skiff::model::setTo(std::move(value))); }
}  // namespace detail

inline auto page() {
  using namespace skiff::ui;
  namespace model = skiff::model;
  return state<Osu>(
      handlers(
          handle<GoTo>([](const GoTo &go) { return detail::setTo(OnScreen{go.screen}); }),
          handle<ChooseSet>([](const ChooseSet &c) {
            return model::over<Chosen>([key = c.key](Chosen now) {
              if (now.set != key) now = Chosen{key, {}};
              return now;
            });
          }),
          // The chosen difficulty pressed again: played.
          handle<ChooseDiff>([](const ChooseDiff &c) {
            return model::over<Chosen>([key = c.key](Chosen now) {
              if (now.diff == key) ask(Ask::kPlay);
              now.diff = key;
              return now;
            });
          }),
          handle<OpenSettings>([] { return detail::setTo(SettingsOpen{true}); }),
          handle<CloseSettings>([] { return detail::setTo(SettingsOpen{false}); }),
          handle<OpenMods>([] { return detail::setTo(ModsOpen{true}); }),
          handle<CloseMods>([] { return detail::setTo(ModsOpen{false}); }),
          handle<AskDelete>([] { return model::over<DeleteAsk>([](DeleteAsk a) { a.open = !a.set.empty(); return a; }); }),
          handle<CancelDelete>([] { return model::over<DeleteAsk>([](DeleteAsk a) { a.open = false; return a; }); }),
          handle<DownloadSet>([](const DownloadSet &d) {
            osu::svc::game().mirrors().startDownloadForSet(d.setId);
            osu::svc::game().touchFound();
            return model::Nothing{};
          }),
          handle<PreviewSet>([](const PreviewSet &p) {
            osu::svc::game().mirrors().togglePreviewForSet(p.setId);
            osu::svc::game().touchFound();
            return model::Nothing{};
          }),
          handle<WatchReplay>([](const WatchReplay &w) {
            replayAsked() = w.path;
            ask(Ask::kWatchAsked);
            return model::Nothing{};
          }),
          handle<Asked>([](const Asked &a) {
            ask(a.ask);
            return model::Nothing{};
          })),
      layers({.fill = true},
             spec_for<OnScreen>([](const OnScreen &on) { return skiff::scene::Spec{.visible = on.screen != Screen::kPlaying}; },
                                projected<Chosen>([](const Chosen &c) { return c.set; }, own(Backdrop{}))),
             detail::screen(Screen::kMainMenu, mainMenu()),
             detail::screen(Screen::kSongSelect, songSelect()),
             detail::screen(Screen::kPlaying, playScreen()),
             detail::screen(Screen::kResults, results()),
             detail::screen(Screen::kDownload, downloadScreen()),
             modsPanel(),
             settingsPanel(),
             deleteDialog(),
             skinOfferDialog(),
             notice()));
}

}  // namespace osu::ui
