// osu.svc.skin_offer: the optional classic artwork, offered once where the
// player has no skin of their own: WebOsu-2's sprites and hitsounds (osu!
// and lazer resources from ppy and others, under the licence that comes
// with them), pinned to a revision and fetched one file at a time into the
// user's skin folder. Nothing is fetched without consent, and a refusal is
// remembered. Without a screen: the interface shows the offer and asks.
export module osu.svc.skin_offer;

import std;
import platform.system;
import client.http;

export namespace osu::svc {

class SkinOffer {
 public:
  // Where the skin goes, and whether it may be offered at all (no skin of
  // the player's own was found, or a download was left half done).
  void configure(std::filesystem::path root, bool mayOffer) {
    fRoot = std::move(root);
    fMayOffer = mayOffer;
  }
  // Whether to ask: allowed, and neither installed nor refused before.
  [[nodiscard]] bool shouldOffer() const {
    return fMayOffer && !std::filesystem::exists(fRoot / ".download-complete") &&
           !std::filesystem::exists(fRoot / ".download-declined");
  }
  [[nodiscard]] bool downloading() const noexcept { return fDownloading; }
  [[nodiscard]] const std::string &status() const noexcept { return fStatus; }
  // Installed since last asked: the skin is to be read again.
  [[nodiscard]] bool takeInstalled() noexcept { return std::exchange(fInstalled, false); }

  void start() {
    if (fDownloading) return;
    fDownloading = true;
    fIndex = 0;
    std::error_code ec;
    std::filesystem::create_directories(fRoot, ec);
    std::filesystem::remove(fRoot / ".download-declined", ec);
    std::ofstream(fRoot / ".download-in-progress") << "1\n";
    this->next();
  }
  // No, and not asked again.
  void decline() {
    if (fDownloading) return;
    std::error_code ec;
    std::filesystem::create_directories(fRoot, ec);
    std::filesystem::remove(fRoot / ".download-in-progress", ec);
    std::ofstream(fRoot / ".download-declined") << "1\n";
  }

  // The licence the resources are supplied under, as shipped with the client.
  [[nodiscard]] static std::string licence() {
    std::vector<std::filesystem::path> candidates;
    if (const auto exe = platform::system::executablePath({}); !exe.empty())
      candidates.emplace_back(exe.parent_path().parent_path() / "share" / "osu_client" / "licenses" / "WebOsu-CC-BY-NC-4.0.md");
#ifdef OSU_CLIENT_DATADIR
    candidates.emplace_back(std::filesystem::path(OSU_CLIENT_DATADIR) / "licenses" / "WebOsu-CC-BY-NC-4.0.md");
#endif
#ifdef OSU_CLIENT_SOURCE_ASSETS
    candidates.emplace_back(std::filesystem::path(OSU_CLIENT_SOURCE_ASSETS) / "licenses" / "WebOsu-CC-BY-NC-4.0.md");
#endif
    candidates.emplace_back(std::filesystem::path("assets") / "licenses" / "WebOsu-CC-BY-NC-4.0.md");
    for (const auto &path : candidates) {
      std::ifstream in(path, std::ios::binary);
      if (in) return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    }
    return "LICENCE FILE NOT FOUND";
  }

 private:
  static constexpr std::string_view kRevision = "71012317acc2764045e4f3112501907f877569a6";
  static constexpr std::array<std::string_view, 40> kFiles{
      "sprites/approachcircle.png", "sprites/cursor.png", "sprites/disc.png", "sprites/followpoint.png",
      "sprites/hitcircleoverlay.png", "sprites/hpbarleft.png", "sprites/hpbarmid.png", "sprites/hpbarright.png",
      "sprites/reversearrow.png", "sprites/ring-glow.png", "sprites/sliderb.png", "sprites/sliderfollowcircle.png",
      "sprites/sliderscorepoint.png", "sprites/spinnerbase.png", "sprites/spinnerprogress.png", "sprites/spinnertop.png",
      "sprites/score-0.png", "sprites/score-1.png", "sprites/score-2.png", "sprites/score-3.png", "sprites/score-4.png",
      "sprites/score-5.png", "sprites/score-6.png", "sprites/score-7.png", "sprites/score-8.png", "sprites/score-9.png",
      "hitsounds/normal-hitnormal.ogg", "hitsounds/normal-hitwhistle.ogg", "hitsounds/normal-hitfinish.ogg",
      "hitsounds/normal-hitclap.ogg", "hitsounds/soft-hitnormal.ogg", "hitsounds/soft-hitwhistle.ogg",
      "hitsounds/soft-hitfinish.ogg", "hitsounds/soft-hitclap.ogg", "hitsounds/drum-hitnormal.ogg",
      "hitsounds/drum-hitwhistle.ogg", "hitsounds/drum-hitfinish.ogg", "hitsounds/drum-hitclap.ogg",
      "hitsounds/combobreak.ogg", "hitsounds/LICENCE.md"};

  // The next file, written beside where it goes and moved there whole.
  void next() {
    if (fIndex >= kFiles.size()) {
      fDownloading = false;
      fInstalled = true;
      std::error_code ec;
      std::ofstream(fRoot / ".download-complete") << kRevision << '\n';
      std::filesystem::remove(fRoot / ".download-in-progress", ec);
      fStatus = "Installed. The new artwork is now active.";
      return;
    }
    const std::string remote(kFiles[fIndex]);
    fStatus = std::format("Downloading {} of {}…", fIndex + 1, kFiles.size());
    const std::string url = std::format("https://raw.githubusercontent.com/WebOsu-2/webosu-2.github.io/{}/{}", kRevision, remote);
    client::http::get(url, std::make_shared<client::http::Handle>(), [this, remote](client::http::Response response) {
      if (!response.fOk) {
        fDownloading = false;
        fStatus = std::format("Download failed: {}. Press Download to try again.",
                              response.fError.empty() ? std::to_string(response.fStatus) : response.fError);
        return;
      }
      const auto destination = fRoot / std::filesystem::path(remote).filename();
      const auto temporary = destination.string() + ".part";
      {
        std::ofstream out(temporary, std::ios::binary);
        out.write(response.fBody.data(), static_cast<std::streamsize>(response.fBody.size()));
        if (!out) {
          fDownloading = false;
          fStatus = "Could not write to the user skin directory.";
          return;
        }
      }
      std::error_code ec;
      std::filesystem::rename(temporary, destination, ec);
      if (ec) {
        std::filesystem::remove(destination, ec);
        ec.clear();
        std::filesystem::rename(temporary, destination, ec);
      }
      if (ec) {
        fDownloading = false;
        fStatus = "Could not finish writing a downloaded file.";
        return;
      }
      ++fIndex;
      this->next();
    });
  }

  std::filesystem::path fRoot;
  bool fMayOffer = false;
  bool fDownloading = false;
  bool fInstalled = false;
  std::size_t fIndex = 0;
  std::string fStatus = "Nothing will be downloaded without your consent.";
};

}  // namespace osu::svc
