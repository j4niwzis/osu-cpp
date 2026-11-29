// osu.svc.music: what plays under the menus. The chosen set's song, from
// its start; when it ends, the menus are told (ended), and they choose the
// next -- the main menu any set, song select none (it plays the same one
// again). Decoded on the loader's thread: a song is hundreds of
// milliseconds of work, which would be a frame dropped where it was done.
export module osu.svc.music;

import std;
import osu;
import platform.clock;
import platform.capabilities;
import platform.audio_engine;
import client.util;
import osu.svc.maps;

export namespace osu::svc {

class Music {
 public:
  explicit Music(platform::sound::AudioPlayer &player) : fPlayer(player) {}

  // The song of this set, playing -- once it is decoded, and only if it is
  // still the one wanted by then. The same set again changes nothing.
  void follow(Maps &maps, const std::string &key) {
    if (key.empty() || key == fWanted) return;
    auto set = maps.set(key);
    if (!set) return;  // still loading: asked again on a later frame
    fWanted = key;
    fStartedWall = platform::clock::milliseconds();
    if (set->fBeatmaps.empty() || set->fBeatmaps.front().fMeta.fAudioFilename.empty()) {
      fPlayer.stop();
      return;
    }
    const std::string &name = set->fBeatmaps.front().fMeta.fAudioFilename;
    const auto bytes = set->findFile(name);
    if (bytes.empty()) {
      fPlayer.stop();
      return;
    }
    std::vector<std::uint8_t> copy(bytes.begin(), bytes.end());
    auto pcm = std::make_shared<platform::sound::DecodedAudio>();
    const std::string ext = client::detail::fileExtension(name);
    maps.loader().submit(
        std::hash<std::string>{}(key) | (3ull << 60),
        [copy = std::move(copy), ext, pcm] { *pcm = platform::sound::decodeAudio(copy, ext); },
        [this, key, pcm] {
          if (key != fWanted || pcm->fSamples.empty()) return;  // the choice moved on meanwhile
          fPlayer.adopt(std::move(*pcm));
          fPlayer.setLooping(false);
          fPlayer.setVolume(fGain);
          fPlayer.play();
          fStartedWall = platform::clock::milliseconds();
          ++fTrack;
        });
  }

  // Whether the song that was playing has ended -- asked sparingly: the
  // device is asked, and a browser's answers come late at first.
  [[nodiscard]] bool ended() {
    if (fWanted.empty() || fHeld) return false;
    const double now = platform::clock::milliseconds();
    if (now - fPolledWall < 250.0) return false;
    fPolledWall = now;
    constexpr double kGraceMs = platform::capabilities::kBrowser ? 5000.0 : 1000.0;
    return now - fStartedWall > kGraceMs && !fPlayer.playing();
  }
  // The same song from its start again.
  void again() {
    fStartedWall = platform::clock::milliseconds();
    fPlayer.playFrom(0.0);
    ++fTrack;
  }
  // Off: a play takes the device, or the results want quiet.
  void stop() {
    fWanted.clear();
    fPlayer.setLooping(false);
    fPlayer.stop();
  }
  // Paused and taken up again where it was (a preview of a set to download
  // plays over it).
  void hold(bool held) {
    if (held == fHeld) return;
    fHeld = held;
    if (held) fPlayer.pause();
    else fPlayer.resume();
  }
  void setGain(float gain) {
    fGain = gain;
    fPlayer.setVolume(gain);
  }
  [[nodiscard]] const std::string &playing() const noexcept { return fWanted; }
  // Moves each time a song starts: what the logo's beat follows.
  [[nodiscard]] std::uint64_t track() const noexcept { return fTrack; }
  [[nodiscard]] double positionSec() const { return fPlayer.positionSec(); }
  [[nodiscard]] std::span<const std::int16_t> samples() const noexcept { return fPlayer.monoSamples(); }
  [[nodiscard]] int sampleRate() const noexcept { return fPlayer.sampleRate(); }

 private:
  platform::sound::AudioPlayer &fPlayer;
  std::string fWanted;
  double fStartedWall = 0.0, fPolledWall = 0.0;
  float fGain = 0.6f;
  bool fHeld = false;
  std::uint64_t fTrack = 0;
};

}  // namespace osu::svc
