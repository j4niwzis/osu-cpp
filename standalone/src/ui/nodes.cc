// osu.ui.nodes: the nodes the game draws itself, through the scene's
// canvas: the backdrop behind the menus (the chosen set's background,
// dimmed, crossfading as the choice moves), the logo's disc, and the play
// (the playfield and the HUD, client::GameplayView's, via osu::svc::Play).
// What they show is read from the model (projected<...> hands it to read)
// or asked of the game; each asks for the frames it needs while it moves.
export module osu.ui.nodes;

import std;
import skia;
import skiff.app;
import platform.clock;
import osu.svc.game;
import osu.svc.play;
import client.listing;
import client.mirrors;

export namespace osu::ui {

namespace detail {
// The node's box on the canvas, saved and clipped; drawn by `paint`
// in the box's own coordinates.
template <class F> void inBox(skia::SkCanvas *canvas, const skia::SkRect &box, F &&paint) {
  canvas->save();
  canvas->translate(box.left(), box.top());
  canvas->clipRect(skia::SkRect::MakeWH(box.width(), box.height()));
  paint(box.width(), box.height());
  canvas->restore();
}
[[nodiscard]] inline skia::SkPaint fill(std::uint32_t argb) {
  skia::SkPaint p;
  p.setAntiAlias(true);
  p.setColor(argb);
  return p;
}
// An image over a box, covering it, centred, cut where it is longer.
inline void cover(skia::SkCanvas *canvas, const skia::Sp<skia::SkImage> &image, float w, float h, float alpha) {
  if (!image || alpha <= 0.0f) return;
  const float iw = static_cast<float>(image->width()), ih = static_cast<float>(image->height());
  const float s = std::max(w / iw, h / ih);
  const float dw = iw * s, dh = ih * s;
  skia::SkPaint p;
  p.setAlphaf(alpha);
  canvas->drawImageRect(image, skia::SkRect::MakeXYWH((w - dw) * 0.5f, (h - dh) * 0.5f, dw, dh),
                        skia::SkSamplingOptions(skia::SkFilterMode::kLinear, skia::SkMipmapMode::kNone), &p);
}
}  // namespace detail

// Behind the menus: the chosen set's background, dimmed; the one before it
// fading out under it. Given the set's key (read); the picture is the
// game's to decode, once the set is in memory.
class Backdrop : public skiff::scene::Node {
 public:
  explicit Backdrop(float dim = 0.55f) : fDim(dim) { this->apply(skiff::scene::Spec{.fill = true}); }

  void read(const std::string &setKey) {
    if (setKey == fWanted) return;
    fWanted = setKey;
    fPending = !setKey.empty();
  }
  // Asked each frame while a picture is still coming or still fading in.
  void update(double nowMs) {
    fNow = nowMs;
    if (fPending) {
      auto &maps = osu::svc::game().maps();
      if (maps.set(fWanted)) {  // in memory: its picture can be made now
        fPending = false;
        fBefore = std::move(fNowShown);
        fNowShown = maps.background(fWanted);
        fFadeFrom = nowMs;
        this->markDamaged();
      }
    }
    if (this->fading()) this->markDamaged();
  }
  [[nodiscard]] bool wantsTick() const { return fPending || this->fading(); }
  [[nodiscard]] bool settling() const { return this->fading(); }
  [[nodiscard]] bool acceptsInput() const { return false; }

  template <class Hooks, class P> void drawSelf(this auto &self, Hooks &hooks, P &p, float alpha) {
    if constexpr (requires { p.canvas(); }) {
      if (skia::SkCanvas *canvas = p.canvas()) {
        detail::inBox(canvas, self.fState.fBounds, [&](float w, float h) {
          canvas->drawRect(skia::SkRect::MakeWH(w, h), detail::fill(0xff17131eu));
          const float t = self.fadeAmount();
          detail::cover(canvas, self.fBefore, w, h, alpha * (1.0f - t));
          detail::cover(canvas, self.fNowShown, w, h, alpha * t);
          canvas->drawRect(skia::SkRect::MakeWH(w, h), detail::fill(static_cast<std::uint32_t>(self.fDim * 255.0f) << 24 | 0x08060cu));
        });
      }
    }
    skiff::scene::detail::paintOver(hooks, self.fState, p, alpha);
  }

 private:
  static constexpr double kFadeMs = 400.0;
  [[nodiscard]] float fadeAmount() const {
    return static_cast<float>(std::clamp((fNow - fFadeFrom) / kFadeMs, 0.0, 1.0));
  }
  [[nodiscard]] bool fading() const { return fFadeFrom > 0.0 && fNow - fFadeFrom < kFadeMs; }

  float fDim;
  std::string fWanted;
  bool fPending = false;
  skia::Sp<skia::SkImage> fNowShown, fBefore;
  double fNow = 0.0, fFadeFrom = 0.0;
};

// A card's cover in the beatmap listing: the set's thumbnail as the
// mirrors fetch it (asked for once the card is up), rounded; a plain tile
// until it comes. Given the set's online id (read).
class Cover : public skiff::scene::Node {
 public:
  Cover(float width, float height) { this->apply(skiff::scene::Spec{.width = width, .height = height}); }
  void read(long setId) {
    if (setId == fSetId) return;
    fSetId = setId;
    fImage = nullptr;
    fAskedAt = 0.0;
    this->markDamaged();
  }
  void update(double nowMs) {
    if (fImage || fSetId <= 0) return;
    auto &mirrors = osu::svc::game().mirrors();
    const std::size_t at = mirrors.indexOfSet(fSetId);
    if (at >= mirrors.results().size()) return;
    if (const auto &thumb = mirrors.results()[at].fThumb) {
      fImage = thumb;
      this->markDamaged();
      return;
    }
    // Asked again now and then: the mirrors walk their hosts, and come
    // back to one that refused after a while.
    if (fAskedAt == 0.0 || nowMs - fAskedAt > 2000.0) {
      fAskedAt = nowMs;
      mirrors.requestThumb(at);
    }
  }
  [[nodiscard]] bool wantsTick() const { return !fImage && fSetId > 0; }
  [[nodiscard]] bool acceptsInput() const { return false; }

  template <class Hooks, class P> void drawSelf(this auto &self, Hooks &hooks, P &p, float alpha) {
    if constexpr (requires { p.canvas(); }) {
      if (skia::SkCanvas *canvas = p.canvas()) {
        detail::inBox(canvas, self.fState.fBounds, [&](float w, float h) {
          canvas->clipRRect(skia::SkRRect::MakeRectXY(skia::SkRect::MakeWH(w, h), 8.0f, 8.0f), true);
          canvas->drawRect(skia::SkRect::MakeWH(w, h), detail::fill(0xff332942u));
          detail::cover(canvas, self.fImage, w, h, alpha);
        });
      }
    }
    skiff::scene::detail::paintOver(hooks, self.fState, p, alpha);
  }

 private:
  long fSetId = 0;
  skia::Sp<skia::SkImage> fImage;
  double fAskedAt = 0.0;
};

// The logo's disc: pink, ringed in white, beating softly while a song
// plays under the menus (osu! pulses to its beat; this to a steady one).
class LogoDisc : public skiff::scene::Node {
 public:
  explicit LogoDisc(float size) : fSize(size) { this->apply(skiff::scene::Spec{.width = size, .height = size}); }
  void update(double nowMs) {
    fNow = nowMs;
    this->markDamaged();
  }
  [[nodiscard]] bool settling() const { return !osu::svc::game().music().playing().empty(); }
  [[nodiscard]] bool acceptsInput() const { return false; }

  template <class Hooks, class P> void drawSelf(this auto &self, Hooks &hooks, P &p, float alpha) {
    if constexpr (requires { p.canvas(); }) {
      if (skia::SkCanvas *canvas = p.canvas()) {
        detail::inBox(canvas, self.fState.fBounds, [&](float w, float h) {
          const bool playing = !osu::svc::game().music().playing().empty();
          const float beat = playing ? 0.5f + 0.5f * static_cast<float>(std::sin(self.fNow / 1000.0 * std::numbers::pi * 2.0)) : 0.0f;
          const float r = std::min(w, h) * 0.5f * (0.96f + 0.03f * beat);
          const float cx = w * 0.5f, cy = h * 0.5f;
          canvas->drawCircle(cx, cy, r * 1.04f, detail::fill(0x30ffffffu));
          canvas->drawCircle(cx, cy, r, detail::fill(0xffffffffu));
          canvas->drawCircle(cx, cy, r * 0.9f, detail::fill(0xffff66aau));
          canvas->drawCircle(cx, cy - r * 0.08f, r * 0.82f, detail::fill(0x18ffffffu));
        });
      }
    }
    skiff::scene::detail::paintOver(hooks, self.fState, p, alpha);
  }

 private:
  float fSize;
  double fNow = 0.0;
};

// The play: the playfield, the HUD, the cursor -- osu::svc::Play's
// picture, drawn into the whole box at every frame it runs. Input does
// not come through here: the window's hooks read it raw, with its time.
class Playfield : public skiff::scene::Node {
 public:
  Playfield() { this->apply(skiff::scene::Spec{.fill = true}); }
  void update(double) {
    if (osu::svc::game().play().live()) this->markDamaged();
  }
  [[nodiscard]] bool settling() const {
    const auto &play = osu::svc::game().play();
    return play.live() && !play.paused();
  }
  [[nodiscard]] bool acceptsInput() const { return false; }

  template <class Hooks, class P> void drawSelf(this auto &self, Hooks &hooks, P &p, float alpha) {
    if constexpr (requires { p.canvas(); }) {
      if (skia::SkCanvas *canvas = p.canvas()) {
        detail::inBox(canvas, self.fState.fBounds, [&](float w, float h) {
          canvas->drawRect(skia::SkRect::MakeWH(w, h), detail::fill(0xff000000u));
          auto &game = osu::svc::game();
          auto &settings = game.settings();
          game.play().draw(canvas, w, h,
                           osu::svc::PlayLook{.cursorSize = settings.value("cursorsize"),
                                              .dim = settings.value("dim"),
                                              .hitLighting = settings.flag("hitlighting"),
                                              .showCursor = settings.flag("cursor"),
                                              .cursorTrail = settings.flag("cursortrail"),
                                              .profile = game.launch().profile});
        });
      }
    }
    skiff::scene::detail::paintOver(hooks, self.fState, p, alpha);
  }
};

}  // namespace osu::ui
