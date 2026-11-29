// osu.ui.settings_panel: every setting, in one column that scrolls, each
// section headed by its name -- slid over the left of whatever screen is
// up. A row shows the control its kind takes (a slider, a switch, a row of
// choices), bound straight to the setting's part of the model; the hooks
// take what changed to client::Settings, apply it and keep it on disk.
export module osu.ui.settings_panel;

import std;
import skiff.app;
import osu.ui.model;
import osu.ui.events;
import osu.ui.kit;

export namespace osu::ui {

namespace detail {
namespace sc = skiff::scene;
// Shown only where the setting is of this kind (client::SettingKind).
[[nodiscard]] inline auto ofKind(int kind) {
  return [kind](const Setting &s) { return sc::Spec{.visible = s.kind == kind}; };
}

inline auto settingRow(const Setting &setting) {
  using namespace skiff::ui;
  std::vector<std::pair<std::string, int>> choices;
  for (std::size_t i = 0; i < setting.options.size(); ++i) choices.emplace_back(setting.options[i], static_cast<int>(i));
  if (choices.empty()) choices.emplace_back("", 0);  // a row of none is not a row the tabs can be
  return column(vbox(6.0f, {.fillX = true, .autoSize = sc::axes::kY}),
      spec_for<Setting>([](const Setting &s) { return sc::Spec{.visible = !s.heading.empty()}; },
                        styled({.margin = sc::Margin{18.0f, 0.0f, 4.0f, 0.0f}},
                               text_for<Setting>([](const Setting &s) { return s.heading; }, words("", 20.0f, colour::kAccent, true)))),
      row(hbox(12.0f, {.fillX = true, .autoSize = sc::axes::kY}),
          text_for<Setting>([](const Setting &s) { return s.label; }, line("", 15.0f, colour::kText)),
          spacer(sc::axes::kX),
          text_for<Setting>([](const Setting &s) { return s.kind == 0 ? s.shown : std::string{}; }, words("", 14.0f, colour::kTextDim)),
          spec_for<Setting>(ofKind(1), bound<skiff::model::Field<&Setting::on>>(ToggleField()))),
      spec_for<Setting>(ofKind(0), bound<skiff::model::Field<&Setting::value>>(slider(setting.low, setting.high, {.fillX = true}))),
      spec_for<Setting>(ofKind(2), bound<skiff::model::Field<&Setting::option>>(ChoiceTabs<int>(std::move(choices)))));
}
}  // namespace detail

inline auto settingsPanel() {
  using namespace skiff::ui;
  namespace sc = skiff::scene;
  return spec_for<SettingsOpen>([](const SettingsOpen &o) { return sc::Spec{.visible = o.open}; },
      row(hbox(0.0f, {.fill = true}),
          column(vbox(12.0f, {.width = 480.0f, .fillY = true, .padding = sc::Margin::all(22.0f), .background = 0xf0171320u}),
                 row(hbox(8.0f, {.fillX = true, .autoSize = sc::axes::kY}),
                     words("settings", 30.0f, colour::kText, true),
                     spacer(sc::axes::kX),
                     SendButton<CloseSettings>("Close", CloseSettings{}, sc::Spec{.width = 100.0f, .height = 38.0f},
                                               buttonTheme(colour::kBackground3))),
                 words("change the way osu! behaves", 14.0f, colour::kAccent),
                 scrolled({.fillX = true, .grow = sc::axes::kY},
                          each<std::string, Setting>([](const Setting &s) { return detail::settingRow(s); },
                                                     vbox(10.0f, {.fillX = true, .autoSize = sc::axes::kY,
                                                                  .padding = sc::Margin{0.0f, 12.0f, 24.0f, 0.0f}})))),
          // The rest of the window, dimmed; pressed, the panel goes.
          pressed(CloseSettings{}, column(vbox(0.0f, {.grow = sc::axes::kX, .fillY = true, .background = 0x6008060cu})))));
}

}  // namespace osu::ui
