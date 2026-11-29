// osu.ui.stage: the picture the game draws itself -- the backgrounds, the
// main menu's logo and triangles, gameplay -- under the screens' own nodes:
// as large as the window, drawn through the scene's canvas (Skia's,
// p.canvas()) by client::App, which draws as it always has.
export module osu.ui.stage;

import std;
import skia;
import skiff.scene;
import app;

export namespace osu::ui {

class Stage : public skiff::scene::Node {
 public:
  Stage() { this->apply(skiff::scene::Spec{.fill = true}); }

  // The one on screen, for the window's hooks to ask a frame of it: the
  // scene keeps its nodes where they were made, so the address it was
  // drawn at stays good while the scene does.
  static Stage *&current() {
    static Stage *kept = nullptr;
    return kept;
  }
  void redraw() { this->markDamaged(); }
  [[nodiscard]] bool acceptsInput() const { return false; }  // the game reads input raw (raw_event)

  template <class Hooks, class P> void drawSelf(this auto &self, Hooks &hooks, P &p, float alpha) {
    current() = &self;
    if constexpr (requires { p.canvas(); }) {
      if (skia::SkCanvas *canvas = p.canvas()) {
        const skia::SkRect &box = self.fState.fBounds;
        canvas->save();
        canvas->translate(box.left(), box.top());
        canvas->clipRect(skia::SkRect::MakeWH(box.width(), box.height()));
        client::App::current().drawStage(canvas, box.width(), box.height());
        canvas->restore();
      }
    }
    skiff::scene::detail::paintOver(hooks, self.fState, p, alpha);
  }
};

}  // namespace osu::ui
