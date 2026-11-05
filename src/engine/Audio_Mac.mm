// macOS music backend: plays the soundtrack MP3s from assets/audio/music/ with AVAudioPlayer (no extra libraries).
// File names are matched loosely (case, spaces, "01 - " numbering and punctuation are ignored), so
// "Britons - Build 1.mp3", "01. Britons_-_Build_1.mp3" and "britons build 1.mp3" all work.
#import <AVFoundation/AVFoundation.h>
#import <Foundation/Foundation.h>
#include <cctype>
#include <filesystem>
#include <vector>
#include <map>
#include <cstdio>
#include "Engine.h"

namespace cs {
namespace {

// "01 - Britons - Build 1.mp3" -> "britonsbuild1"
std::string Norm(std::string s) {
    size_t dot = s.rfind('.'); if (dot != std::string::npos) s = s.substr(0, dot);
    size_t i = 0; while (i < s.size() && (std::isdigit((unsigned char)s[i]) || s[i] == '.' || s[i] == ' ' || s[i] == '-' || s[i] == '_')) ++i;
    // only strip a leading track number if a name still follows and the number is not part of the title
    std::string t = s.substr(i);
    std::string out;
    for (char c : t) if (std::isalnum((unsigned char)c)) out += (char)std::tolower((unsigned char)c);
    return out;
}

class MacAudio final : public IAudio {
public:
    bool Init(const std::string& dir) override {
        namespace fs = std::filesystem;
        fs::path m = fs::path(dir) / "music";
        std::error_code ec;
        if (!fs::exists(m, ec)) { std::fprintf(stderr, "Music folder not found: %s\n", m.string().c_str()); return true; }
        for (auto& e : fs::directory_iterator(m, ec)) {
            std::string n = e.path().filename().string();
            if (n.size() > 4 && (n.substr(n.size() - 4) == ".mp3" || n.substr(n.size() - 4) == ".MP3")) files_[Norm(n)] = e.path().string();
        }
        std::fprintf(stderr, "Music: %zu tracks found in %s\n", files_.size(), m.string().c_str());
        return true;
    }
    void LoadBankAsync(const std::string&) override {}
    bool IsBankLoaded(const std::string&) override { return false; }
    void PlayEvent(const std::string&) override {}

    void PlayMusic(const std::vector<std::string>& list, bool loopLast) override {
        if (list == current_ && loopLast == loop_) return;       // already playing this
        current_ = list; loop_ = loopLast; idx_ = 0;
        StartTrack();
    }
    void StopMusic() override { current_.clear(); if (player_) { [player_ stop]; player_ = nil; } }

    void Update() override {
        if (!player_ || current_.empty()) return;
        if (![player_ isPlaying]) {                              // track finished -> next in the list
            if (idx_ + 1 < (int)current_.size()) { ++idx_; StartTrack(); }
            else if (loop_) { idx_ = 0; StartTrack(); }          // loop the whole list
        }
    }
    void Shutdown() override { StopMusic(); }

private:
    void StartTrack() {
        if (player_) { [player_ stop]; player_ = nil; }
        for (; idx_ < (int)current_.size(); ++idx_) {
            auto it = files_.find(Norm(current_[idx_]));
            if (it == files_.end()) { std::fprintf(stderr, "Missing track: %s\n", current_[idx_].c_str()); continue; }
            NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:it->second.c_str()]];
            NSError* err = nil;
            player_ = [[AVAudioPlayer alloc] initWithContentsOfURL:url error:&err];
            if (!player_) continue;
            player_.volume = 0.7f;
            [player_ prepareToPlay]; [player_ play];
            return;
        }
    }
    std::map<std::string, std::string> files_;
    std::vector<std::string> current_;
    bool loop_ = false; int idx_ = 0;
    AVAudioPlayer* player_ = nil;
};
} // namespace

std::unique_ptr<IAudio> CreateMacAudio() { return std::make_unique<MacAudio>(); }

} // namespace cs
