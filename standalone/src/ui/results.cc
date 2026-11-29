// osu.ui.results: the play just finished. Its grade, score, accuracy and
// combo, the hits counted by kind, what it is worth; and retry, watch the
// replay just kept, or back to song select.
export module osu.ui.results;

import std;
import skiff.app;
import osu.ui.model;
import osu.ui.events;
import osu.ui.kit;

export namespace osu::ui {

namespace detail {
[[nodiscard]] inline skiff::scene::Colour gradeColour(const std::string &grade) {
  if (grade.starts_with("SS") || grade.starts_with("X")) return 0xffffe066u;
  if (grade.starts_with("S")) return 0xffffcc22u;
  if (grade == "A") return 0xff88da20u;
  if (grade == "B") return 0xffe3b130u;
  if (grade == "C") return 0xffff8e5du;
  return 0xffff5a5au;
}
// A count of one kind of hit, its name under it.
inline auto hitCount(std::string name, skiff::scene::Colour c, int Result::*which) {
  using namespace skiff::ui;
  namespace sc = skiff::scene;
  return column(vbox(2.0f, {.width = 110.0f, .autoSize = sc::axes::kY}),
                styled({.alignSelf = sc::align::kMiddle},
                       text_for<Result>([which](const Result &r) { return std::to_string(r.*which); }, words("", 30.0f, c, true))),
                styled({.alignSelf = sc::align::kMiddle}, words(std::move(name), 13.0f, colour::kTextFaint)));
}
}  // namespace detail

inline auto results() {
  using namespace skiff::ui;
  namespace sc = skiff::scene;
  const sc::Spec button{.width = 200.0f, .height = 50.0f};
  return column(vbox(0.0f, {.fill = true}),
      spacer(sc::axes::kY),
      column(vbox(10.0f, {.width = 760.0f, .autoSize = sc::axes::kY, .alignSelf = sc::align::kMiddle,
                          .padding = sc::Margin::all(28.0f), .cornerRadius = 16.0f, .background = colour::kPanel}),
             text_for<Result>([](const Result &r) { return r.title; }, line("", 28.0f, colour::kText, true)),
             text_for<Result>([](const Result &r) { return std::format("{}  [{}]", r.artist, r.version); },
                              line("", 16.0f, colour::kTextDim)),
             row(hbox(28.0f, {.fillX = true, .autoSize = sc::axes::kY, .padding = sc::Margin::all(8.0f)}),
                 spec_for<Result>([](const Result &r) {
                   return sc::Spec{.width = 150.0f, .height = 150.0f, .cornerRadius = 75.0f,
                                   .border = sc::Border{.colour = detail::gradeColour(r.grade), .width = 6.0f}};
                 },
                 layers({},
                        styled({.place = sc::anchor::kCentre},
                               text_for<Result>([](const Result &r) { return r.failed ? std::string("F") : r.grade; },
                                                words("", 72.0f, colour::kText, true))))),
                 column(vbox(6.0f, {.grow = sc::axes::kX, .autoSize = sc::axes::kY, .alignSelf = sc::align::kMiddle}),
                        text_for<Result>([](const Result &r) { return std::format("{:L}", r.score); }, words("", 48.0f, colour::kText, true)),
                        text_for<Result>([](const Result &r) {
                          return std::format("{:.2f}%   ·   {}x max combo", r.accuracy * 100.0, r.maxCombo);
                        }, words("", 18.0f, colour::kTextDim)),
                        text_for<Result>([](const Result &r) {
                          return std::format("{:.0f}pp   ·   {:.2f} UR{}", r.pp, r.unstableRate, r.failed ? "   ·   failed" : "");
                        }, words("", 16.0f, colour::kAccent2)))),
             row(hbox(12.0f, {.autoSize = sc::axes::kBoth, .alignSelf = sc::align::kMiddle}),
                 detail::hitCount("300", colour::kGreat, &Result::great),
                 detail::hitCount("100", colour::kOk, &Result::ok),
                 detail::hitCount("50", colour::kMeh, &Result::meh),
                 detail::hitCount("miss", colour::kMiss, &Result::miss)),
             row(hbox(14.0f, {.autoSize = sc::axes::kBoth, .alignSelf = sc::align::kMiddle, .padding = sc::Margin::all(8.0f)}),
                 SendButton<Asked>("Retry", Asked{Ask::kRetry}, button, buttonTheme(colour::kBackground3)),
                 spec_for<Result>([](const Result &r) { return sc::Spec{.visible = r.replaySaved}; },
                                  SendButton<Asked>("Watch replay", Asked{Ask::kWatchReplay}, button, buttonTheme(colour::kBackground3))),
                 SendButton<Asked>("Back", Asked{Ask::kLeaveResults}, button, buttonTheme(colour::kAccent))),
             // The play as a video: its size, and how the render goes.
             row(hbox(14.0f, {.autoSize = sc::axes::kBoth, .alignSelf = sc::align::kMiddle}),
                 bound<skiff::model::Field<&Export::preset>>(ChoiceTabs<int>({{"720p", 0}, {"1080p", 1}, {"1440p", 2}, {"4K", 3}})),
                 spec_for<Export>([](const Export &e) { return sc::Spec{.disabled = e.busy}; },
                                  SendButton<Asked>("Export video", Asked{Ask::kExportVideo}, button, buttonTheme(colour::kBackground3)))),
             styled({.alignSelf = sc::align::kMiddle},
                    text_for<Export>([](const Export &e) { return e.status; }, words("", 13.0f, colour::kTextDim)))),
      spacer(sc::axes::kY));
}

}  // namespace osu::ui
