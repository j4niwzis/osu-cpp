// osu.ui.input: SDL's events, as the window hands them over (raw_event), in
// the client's own terms (client::Event) -- the key codes and actions the
// client was written against (platform.input, GLFW's numbering), the
// pointer in window coordinates, each stamped when it arrived.
export module osu.ui.input;

import std;
import sdl;
import client.input;
import platform.input;
import platform.clock;

export namespace osu::ui {

namespace detail {
// SDL3: printable keys are their character; the rest the scancode with
// SDLK_SCANCODE_MASK (1 << 30) set.
inline constexpr std::uint32_t kMask = 1u << 30;
[[nodiscard]] constexpr std::uint32_t scan(std::uint32_t scancode) { return kMask | scancode; }
}  // namespace detail

// The client's key for an SDL key, 0 where the client has none.
[[nodiscard]] inline int clientKey(std::uint32_t key) {
  using detail::scan;
  if (key >= 'a' && key <= 'z') return static_cast<int>(key - 'a' + 'A');  // GLFW: upper-case ASCII
  if (key >= '0' && key <= '9') return static_cast<int>(key);
  switch (key) {
    case ' ': case '\'': case ',': case '-': case '.': case '/': case ';': case '=':
    case '[': case '\\': case ']': case '`':
      return static_cast<int>(key);  // GLFW keeps ASCII for punctuation
    case 0x1B: return 256;            // escape
    case 0x0D: return 257;            // enter
    case 0x09: return 258;            // tab
    case 0x08: return 259;            // backspace
    case 0x7F: return 261;            // delete
    default: break;
  }
  if (key >= scan(58) && key <= scan(69)) return 290 + static_cast<int>(key - scan(58));  // F1..F12
  if (key >= scan(89) && key <= scan(97)) return 321 + static_cast<int>(key - scan(89));  // keypad 1..9
  switch (key) {
    case scan(73): return 260;  // insert
    case scan(74): return 268;  // home
    case scan(75): return 266;  // page up
    case scan(77): return 269;  // end
    case scan(78): return 267;  // page down
    case scan(79): return 262;  // right
    case scan(80): return 263;  // left
    case scan(81): return 264;  // down
    case scan(82): return 265;  // up
    case scan(57): return 280;  // caps lock
    case scan(84): return 331;  // keypad /
    case scan(85): return 332;  // keypad *
    case scan(86): return 333;  // keypad -
    case scan(87): return 334;  // keypad +
    case scan(88): return 335;  // keypad enter
    case scan(98): return 320;  // keypad 0
    case scan(99): return 330;  // keypad .
    case scan(224): return 341;  // left control
    case scan(225): return 340;  // left shift
    case scan(226): return 342;  // left alt
    case scan(227): return 343;  // left super
    case scan(228): return 345;  // right control
    case scan(229): return 344;  // right shift
    case scan(230): return 346;  // right alt
    case scan(231): return 347;  // right super
    default: return 0;
  }
}

// The client's modifier bits for SDL's (SDL_KMOD_SHIFT 0x0003, SDL_KMOD_CTRL 0x00C0).
[[nodiscard]] constexpr int clientMods(std::uint32_t mod) {
  return ((mod & 0x0003u) ? platform::input::kModShift : 0) | ((mod & 0x00C0u) ? platform::input::kModControl : 0);
}

// The client's events for one of SDL's: none for what the client does not
// read, several for text typed (a codepoint each).
[[nodiscard]] inline std::vector<client::Event> clientEvents(const sdl::SDL_Event &e) {
  std::vector<client::Event> out;
  // When it happened, on the clock the game times input by: SDL stamps it
  // (ns since SDL began); its age now, taken from the game's clock now.
  const double ageMs = static_cast<double>(sdl::SDL_GetTicksNS() - e.common.timestamp) / 1.0e6;
  const double wall = platform::clock::milliseconds() - std::max(0.0, ageMs);
  const auto add = [&](client::EventType type, std::int32_t a, std::int32_t b, float x, float y) {
    out.push_back(client::Event{.fWallMs = wall, .fType = type, .fA = a, .fB = b, .fX = x, .fY = y});
  };
  switch (e.type) {
    case sdl::SDL_EVENT_KEY_DOWN:
    case sdl::SDL_EVENT_KEY_UP: {
      const int key = clientKey(static_cast<std::uint32_t>(e.key.key));
      if (key == 0) break;
      const int action = !e.key.down ? platform::input::kRelease : e.key.repeat ? platform::input::kRepeat : platform::input::kPress;
      add(client::EventType::kKey, key, action, static_cast<float>(clientMods(e.key.mod)), 0.0f);
      break;
    }
    case sdl::SDL_EVENT_MOUSE_BUTTON_DOWN:
    case sdl::SDL_EVENT_MOUSE_BUTTON_UP: {
      // SDL: 1 left, 2 middle, 3 right; GLFW: 0 left, 1 right, 2 middle.
      const int button = e.button.button == 1 ? 0 : e.button.button == 3 ? 1 : e.button.button == 2 ? 2 : -1;
      if (button < 0) break;
      add(client::EventType::kMouseButton, button, e.button.down ? platform::input::kPress : platform::input::kRelease,
          e.button.x, e.button.y);
      break;
    }
    case sdl::SDL_EVENT_MOUSE_MOTION:
      add(client::EventType::kCursorMove, 0, 0, e.motion.x, e.motion.y);
      break;
    case sdl::SDL_EVENT_MOUSE_WHEEL:
      add(client::EventType::kScroll, 0, 0, e.wheel.x, e.wheel.y);
      break;
    case sdl::SDL_EVENT_TEXT_INPUT: {
      // UTF-8 into codepoints, one event each.
      const auto *s = reinterpret_cast<const unsigned char *>(e.text.text);
      while (s && *s) {
        std::uint32_t cp = *s;
        int extra = cp >= 0xF0 ? 3 : cp >= 0xE0 ? 2 : cp >= 0xC0 ? 1 : 0;
        cp &= extra == 3 ? 0x07u : extra == 2 ? 0x0Fu : extra == 1 ? 0x1Fu : 0x7Fu;
        ++s;
        for (; extra > 0 && *s; --extra, ++s) cp = (cp << 6) | (*s & 0x3Fu);
        add(client::EventType::kChar, static_cast<std::int32_t>(cp), 0, 0.0f, 0.0f);
      }
      break;
    }
    default:
      break;
  }
  return out;
}

}  // namespace osu::ui
