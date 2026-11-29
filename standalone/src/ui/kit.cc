// osu.ui.kit: what the screens are written with beyond skiff.ui's own
// words. The window mounts its tree through skiff.ui (made into the scene
// by on(OnScene)); a few of the scene's own builders and nodes are not
// said there -- a press answered with an event on any part, a scroll, a
// stack of parts over one another, a node of the game's own drawing -- and
// each is given its on(OnScene) here, the scene's builder made of the
// parts mounted first. The colours and the controls' looks are here too.
export module osu.ui.kit;

import std;
import skiff.app;

export namespace osu::ui {

namespace scene = skiff::scene;

// ---- colours: lazer's purple-pink, as the client had them ----
namespace colour {
inline constexpr scene::Colour kAccent = 0xffff66aau;      // pink
inline constexpr scene::Colour kAccent2 = 0xff66ccffu;     // blue
inline constexpr scene::Colour kBackground3 = 0xff332942u;
inline constexpr scene::Colour kBackground4 = 0xff282130u;
inline constexpr scene::Colour kBackground5 = 0xff1f1928u;
inline constexpr scene::Colour kBackground6 = 0xff17131eu;
inline constexpr scene::Colour kCard = 0xff282130u;
inline constexpr scene::Colour kCardHover = 0xff35293fu;
inline constexpr scene::Colour kCardChosen = 0xff403046u;
inline constexpr scene::Colour kPanel = 0xd716121cu;
inline constexpr scene::Colour kDim = 0xb008060cu;
inline constexpr scene::Colour kText = 0xffffffffu;
inline constexpr scene::Colour kTextDim = 0xbfffffffu;
inline constexpr scene::Colour kTextFaint = 0x80ffffffu;
inline constexpr scene::Colour kGreat = 0xff66ccffu;
inline constexpr scene::Colour kOk = 0xffb3d944u;
inline constexpr scene::Colour kMeh = 0xffffcc22u;
inline constexpr scene::Colour kMiss = 0xffed1121u;
inline constexpr scene::Colour kDanger = 0xffff6e6eu;
inline constexpr scene::Colour kClear = 0x00000000u;
}  // namespace colour

// The colour a star rating is written in: osu!'s spectrum, blue through
// green, yellow, red and purple to black.
[[nodiscard]] inline scene::Colour starColour(double stars) {
  struct Stop {
    double at;
    std::uint32_t c;
  };
  static constexpr Stop kStops[] = {{0.1, 0xff4290fbu}, {1.25, 0xff4fc0ffu}, {2.0, 0xff4fffd5u}, {2.5, 0xff7cff4fu},
                                    {3.3, 0xfff6f05cu}, {4.2, 0xffff8068u}, {4.9, 0xffff4e6fu}, {5.8, 0xffc645b8u},
                                    {6.7, 0xff6563deu}, {7.7, 0xff18158eu}, {9.0, 0xff000000u}};
  if (stars <= kStops[0].at) return kStops[0].c;
  for (std::size_t i = 1; i < std::size(kStops); ++i) {
    if (stars > kStops[i].at) continue;
    const double t = (stars - kStops[i - 1].at) / (kStops[i].at - kStops[i - 1].at);
    const auto mix = [t](std::uint32_t a, std::uint32_t b, int shift) {
      const double x = static_cast<double>((a >> shift) & 0xffu), y = static_cast<double>((b >> shift) & 0xffu);
      return static_cast<std::uint32_t>(std::lround(x + (y - x) * t)) << shift;
    };
    return 0xff000000u | mix(kStops[i - 1].c, kStops[i].c, 16) | mix(kStops[i - 1].c, kStops[i].c, 8) |
           mix(kStops[i - 1].c, kStops[i].c, 0);
  }
  return 0xff000000u;
}

// "3:07"
[[nodiscard]] inline std::string minutes(double ms) {
  const int s = static_cast<int>(std::max(0.0, ms) / 1000.0);
  return std::format("{}:{:02}", s / 60, s % 60);
}

// ---- the controls' looks ----
// A button's: a surface of a colour, words of another.
[[nodiscard]] inline skiff::widgets::Theme buttonTheme(scene::Colour surface, scene::Colour text = colour::kText,
                                                       float size = 16.0f) {
  auto t = skiff::widgets::theme();
  t.fSurface = surface;
  t.fSurfaceHover = surface | 0xff000000u;  // opaque where it was see-through
  t.fSurfaceActive = colour::kCardChosen;
  t.fText = text;
  t.fCorner = 8.0f;
  t.fFontSize = size;
  return t;
}
// The whole program's, set once: dark, pink where something is chosen.
inline void dressTheme() {
  auto &t = skiff::widgets::theme();
  t.fSurface = colour::kCard;
  t.fSurfaceHover = colour::kCardHover;
  t.fSurfaceActive = colour::kCardChosen;
  t.fText = colour::kText;
  t.fLabel = colour::kTextDim;
  t.fAccent = colour::kAccent;
  t.fCorner = 6.0f;
  t.fFontSize = 15.0f;
}

// ---- the scene's own, said in skiff.ui ----

// A node of the scene's (one of the game's own drawing), as it is.
template <class N> struct Own {
  N fNode;
  auto on(skiff::ui::OnScene) && { return std::move(fNode); }
};
template <class N> [[nodiscard]] Own<N> own(N node) { return {std::move(node)}; }

// A part that sends an event when it is pressed.
template <class E, class D> struct Pressed {
  E fEvent;
  D fView;
  auto on(skiff::ui::OnScene tag) && {
    return skiff::compose::onClick(std::move(fEvent), skiff::ui::mount(tag, std::move(fView)));
  }
};
template <class E, class D> [[nodiscard]] Pressed<E, D> pressed(E event, D view) { return {std::move(event), std::move(view)}; }

// Parts in a view that scrolls, its spec its own.
template <class D> struct Scrolled {
  scene::Spec fSpec;
  D fView;
  auto on(skiff::ui::OnScene tag) && {
    return skiff::compose::styled(fSpec, skiff::compose::scrolled(skiff::ui::mount(tag, std::move(fView))));
  }
};
template <class D> [[nodiscard]] Scrolled<D> scrolled(scene::Spec spec, D view) { return {std::move(spec), std::move(view)}; }

// Parts over one another in one box (the scene's Group): the first under
// the rest, each placed by its own spec (fill, anchor, x and y).
template <class... P> struct Layers {
  scene::Spec fSpec;
  std::tuple<P...> fParts;
  auto on(skiff::ui::OnScene tag) && {
    return std::apply(
        [&](P &...each) {
          return skiff::compose::lifted(
              [spec = fSpec](auto... made) {
                scene::Group<decltype(skiff::compose::as_part(std::move(made)))...> group(skiff::compose::as_part(std::move(made))...);
                group.apply(spec);
                return group;
              },
              skiff::ui::mount(tag, std::move(each))...);
        },
        fParts);
  }
};
template <class... P> [[nodiscard]] Layers<P...> layers(scene::Spec spec, P... parts) {
  return {std::move(spec), {std::move(parts)...}};
}

// A slider of a number between two, bound where it is put (bound<...>).
template <class T> [[nodiscard]] auto slider(T low, T high, scene::Spec spec = {}) {
  return own(skiff::widgets::SliderField<T>(low, high, spec));
}

// ---- small pieces ----

// Words of a size and colour.
[[nodiscard]] inline skiff::ui::Text words(std::string text, float size = 15.0f, scene::Colour c = colour::kText, bool bold = false) {
  return skiff::ui::Text(std::move(text), size, c, bold);
}
// Words that elide where they have not the room.
[[nodiscard]] inline skiff::ui::Text line(std::string text, float size = 15.0f, scene::Colour c = colour::kText, bool bold = false) {
  skiff::ui::Text t(std::move(text), size, c, bold);
  t.setElided(true);
  return t;
}
// Room that takes what is left along an axis.
[[nodiscard]] inline auto spacer(scene::Axes along = scene::axes::kBoth) {
  return skiff::ui::column(skiff::ui::vbox(0.0f, {.grow = along}));
}

}  // namespace osu::ui
