#include <vector>
#include "Save.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace cs {
namespace {

constexpr const char* kMagic = "CastleSiegeSave";
constexpr int kVersion = 2;
// Sanity bounds so a corrupt count can never make us allocate/reserve wildly.
constexpr long long kMaxBuildings = 100000;
constexpr long long kMaxTraining = 100000;

std::string Trim(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool ParseFloat(const std::string& tok, float& out) {
    try {
        size_t used = 0;
        double v = std::stod(tok, &used);
        if (used != tok.size()) return false;
        if (!(v > -1.0e12 && v < 1.0e12)) return false;  // reject inf/nan/absurd
        out = static_cast<float>(v);
        return true;
    } catch (...) {
        return false;
    }
}

bool ParseInt(const std::string& tok, long long& out) {
    try {
        size_t used = 0;
        long long v = std::stoll(tok, &used);
        if (used != tok.size()) return false;
        out = v;
        return true;
    } catch (...) {
        return false;
    }
}

} // namespace

namespace {

bool LoadOne(SaveData& out, const std::string& path) {
    out = SaveData{};
    out.exists = false;

    std::error_code ec;
    if (!std::filesystem::exists(path, ec) || ec) return false;
    if (!std::filesystem::is_regular_file(path, ec) || ec) return false;

    std::ifstream in(path);
    if (!in) return false;

    bool sawMagic = false;
    bool sawResources = false;
    bool sawCount = false;
    bool sawArmy = false;
    bool sawTraining = false;
    bool sawRaids = false;
    long long declaredRaids = 0;
    std::vector<SavedRaid> raids;
    long long declaredCount = 0;
    long long declaredTraining = 0;
    std::vector<SavedBuilding> buildings;
    std::vector<SavedTraining> training;

    std::string line;
    while (std::getline(in, line)) {
        // Tolerate CRLF and stray whitespace.
        std::string t = Trim(line);
        if (t.empty()) continue;

        std::istringstream ss(t);
        std::string key;
        if (!(ss >> key)) continue;
        key = Lower(key);

        if (key == "castlesiegesave" || key == "castlesiege") {
            // Optional version token on the header line (e.g. "CastleSiegeSave v1").
            std::string verTok;
            if (ss >> verTok) {
                long long v = 0;
                if (ParseInt(verTok, v) && v > kVersion) return false;  // newer format
            }
            sawMagic = true;
        } else if (key == "version") {
            long long v = 0;
            std::string tok;
            if (ss >> tok && ParseInt(tok, v) && v > kVersion) return false;
        } else if (key == "resources") {
            float r[3] = {};
            std::string a, b, c;
            if (!(ss >> a >> b >> c)) return false;  // malformed resources line
            if (!ParseFloat(a, r[0]) || !ParseFloat(b, r[1]) || !ParseFloat(c, r[2])) return false;
            out.resources[0] = r[0];
            out.resources[1] = r[1];
            out.resources[2] = r[2];
            sawResources = true;
        } else if (key == "buildings" || key == "buildingcount") {
            std::string tok;
            long long n = 0;
            if (!(ss >> tok) || !ParseInt(tok, n) || n < 0 || n > kMaxBuildings) return false;
            declaredCount = n;
            sawCount = true;
        } else if (key == "building") {
            std::string a, b, c, d, e;
            if (!(ss >> a >> b >> c >> d)) continue;  // ignore incomplete unknown-ish line
            long long ty = -1;
            if (ss >> e) { if (!ParseInt(e, ty)) ty = -1; }
            long long gx, gy, level, flip;
            if (!ParseInt(a, gx) || !ParseInt(b, gy) || !ParseInt(c, level) || !ParseInt(d, flip))
                continue;
            SavedBuilding sb;
            sb.gx = static_cast<int>(std::clamp<long long>(gx, -100000, 100000));
            sb.gy = static_cast<int>(std::clamp<long long>(gy, -100000, 100000));
            sb.level = static_cast<int>(std::clamp<long long>(level, 1, 100000));
            sb.flip = (flip != 0) ? 1 : 0;
            sb.type = static_cast<int>(std::clamp<long long>(ty, -1, kSaveBuildTypes - 1));
            // new fields for construction timers (backward-compatible: default 0)
            float rem = 0.f, tot = 0.f;
            bool is_upg = false;
            if (ss >> rem >> tot >> is_upg) {
                sb.remaining_secs = std::clamp(rem, 0.f, 1.0e6f);
                sb.total_secs = std::clamp(tot, 0.f, 1.0e6f);
                sb.is_upgrade = is_upg;
            } else {
                // old save format: remaining_secs, total_secs, is_upgrade are absent -> 0
                sb.remaining_secs = 0.f;
                sb.total_secs = 0.f;
                sb.is_upgrade = false;
            }
            int dmg = 0;
            if (ss >> dmg) sb.damaged = (dmg != 0) ? 1 : 0;   // absent in older saves -> undamaged
            buildings.push_back(sb);
        } else if (key == "army") {
            std::vector<std::string> tok;                       // seven numbers before Dec 19, nine after
            std::string one;
            while (ss >> one) tok.push_back(one);
            if (tok.size() < 7 || tok.size() > static_cast<size_t>(kSaveTroopTypes)) continue;
            long long vals[kSaveTroopTypes] = {};
            bool ok = true;
            for (size_t i = 0; i < tok.size() && ok; ++i) {
                if (!ParseInt(tok[i], vals[i])) ok = false;
            }
            if (!ok) continue;  // malformed army line: ignore, keep defaults
            for (int i = 0; i < kSaveTroopTypes; ++i)
                out.army[i] = static_cast<int>(std::clamp<long long>(vals[i], 0, 100000));
            sawArmy = true;
        } else if (key == "gold") {
            long long v = 0;
            std::string tok;
            if ((ss >> tok) && ParseInt(tok, v))
                out.gold = static_cast<int>(std::clamp<long long>(v, 0, 1000000000));
            out.hasGold = true;
        } else if (key == "trophies") {
            long long v = 0;
            std::string tok;
            if ((ss >> tok) && ParseInt(tok, v))
                out.trophies = static_cast<int>(std::clamp<long long>(v, 0, 1000000000));
        } else if (key == "research") {
            long long v;
            std::string tok;
            int i = 0;
            while (i < 5 && (ss >> tok)) {
                if (!ParseInt(tok, v)) break;
                out.research[i++] = static_cast<int>(std::clamp<long long>(v, 0, 5));
            }
        } else if (key == "researchtimer") {
            std::string a2, b2, c2;
            long long active = -1;
            float rem = 0.f, tot = 0.f;
            if (!(ss >> a2 >> b2 >> c2)) continue;
            if (!ParseInt(a2, active) || !ParseFloat(b2, rem) || !ParseFloat(c2, tot)) continue;
            out.research_active = static_cast<int>(std::clamp<long long>(active, -1, 4));
            out.research_remaining = std::clamp(rem, 0.f, 1.0e6f);
            out.research_total = std::clamp(tot, 0.f, 1.0e6f);
        } else if (key == "campaign") {
            long long v;
            std::string tok;
            int i = 0;
            while (i < 10 && (ss >> tok)) {
                if (!ParseInt(tok, v)) break;
                out.campaign[i++] = static_cast<int>(std::clamp<long long>(v, 0, 3));
            }
        } else if (key == "herolvl") {
            long long v;
            std::string tok;
            int i = 0;
            while (i < 2 && (ss >> tok)) {
                if (!ParseInt(tok, v)) break;
                out.heroLvl[i++] = static_cast<int>(std::clamp<long long>(v, 0, 5));
            }
        } else if (key == "objectives") {
            long long v = 0;
            std::string tok;
            if ((ss >> tok) && ParseInt(tok, v))
                out.objectives = static_cast<int>(std::clamp<long long>(v, 0, 1073741823));   // 30 bits
        } else if (key == "looted") {
            long long v;
            std::string tok;
            int i = 0;
            while (i < 3 && (ss >> tok)) {
                if (!ParseInt(tok, v)) break;
                out.looted[i++] = static_cast<int>(std::clamp<long long>(v, 0, 1000000000));
            }
        } else if (key == "raidswon") {
            long long v = 0;
            std::string tok;
            if ((ss >> tok) && ParseInt(tok, v))
                out.raidsHeld = static_cast<int>(std::clamp<long long>(v, 0, 1000000000));
        } else if (key == "saved") {
            long long v = 0;
            std::string tok;
            if ((ss >> tok) && ParseInt(tok, v))
                out.saved_at = std::clamp<long long>(v, 0, 4102444800LL);   // 2100-01-01
        } else if (key == "peace") {
            float v = 0.f;
            std::string tok;
            // A negative value is the "this save predates the peace field" sentinel, and it has to stay
            // negative: clamping it to zero would hand an older save straight to the raiders.
            if ((ss >> tok) && ParseFloat(tok, v))
                out.peace = (v < 0.f) ? -1.f : std::clamp(v, 0.f, 7.f * 86400.f);
        } else if (key == "pennants") {
            long long v = 0;
            std::string tok;
            if ((ss >> tok) && ParseInt(tok, v))
                out.pennants = static_cast<int>(std::clamp<long long>(v, 0, 1000000000));
        } else if (key == "built") {
            long long v;
            std::string tok;
            int i = 0;
            while (i < kSaveBuildTypes && (ss >> tok)) {
                if (!ParseInt(tok, v)) break;
                out.built[i++] = static_cast<int>(std::clamp<long long>(v, 0, 100000));
            }
        } else if (key == "training") {
            std::string tok;
            long long n = 0;
            if (!(ss >> tok) || !ParseInt(tok, n) || n < 0 || n > kMaxTraining) return false;
            declaredTraining = n;
            sawTraining = true;
        } else if (key == "raids") {
            std::string tok;
            long long n = 0;
            if (!(ss >> tok) || !ParseInt(tok, n) || n < 0 || n > kMaxRaids * 4) return false;
            declaredRaids = n;
            sawRaids = true;
        } else if (key == "raid") {
            std::string tok[26];
            int got = 0;
            while (got < 26 && (ss >> tok[got])) ++got;
            if (got < 10) continue;  // incomplete entry: ignore
            long long when = 0, pct = 0, st = 0, held = 0, f0 = 0, f1 = 0, f2 = 0, gl = 0, tl = 0, at = 0;
            if (!ParseInt(tok[0], when) || !ParseInt(tok[1], pct) || !ParseInt(tok[2], st) ||
                !ParseInt(tok[3], held) || !ParseInt(tok[4], f0) || !ParseInt(tok[5], f1) ||
                !ParseInt(tok[6], f2) || !ParseInt(tok[7], gl) || !ParseInt(tok[8], tl) ||
                !ParseInt(tok[9], at)) continue;
            SavedRaid r;
            r.when = when;
            r.percent = static_cast<int>(std::clamp<long long>(pct, 0, 100));
            r.stars = static_cast<int>(std::clamp<long long>(st, 0, 3));
            r.held = (held != 0) ? 1 : 0;
            r.lost[0] = static_cast<int>(std::clamp<long long>(f0, 0, 1000000000));
            r.lost[1] = static_cast<int>(std::clamp<long long>(f1, 0, 1000000000));
            r.lost[2] = static_cast<int>(std::clamp<long long>(f2, 0, 1000000000));
            r.gold = static_cast<int>(std::clamp<long long>(gl, 0, 1000000000));
            r.troopsLost = static_cast<int>(std::clamp<long long>(tl, 0, 100000));
            r.attacker = static_cast<int>(std::clamp<long long>(at, 0, 63));
            for (int i = 0; i < 6 && 10 + i < got; ++i) {
                long long v = 0;
                if (ParseInt(tok[10 + i], v)) r.army[i] = static_cast<int>(std::clamp<long long>(v, 0, 100000));
            }
            if (got > 16) {                      // newer saves carry the fight seed and the garrison
                long long sd = 0;
                if (ParseInt(tok[16], sd)) r.seed = static_cast<unsigned>(std::clamp<long long>(sd, 0, 4294967295LL));
                for (int i = 0; i < 9 && 17 + i < got; ++i) {   // older records carry 7 of the 9
                    long long v = 0;
                    if (ParseInt(tok[17 + i], v)) r.garrison[i] = static_cast<int>(std::clamp<long long>(v, 0, 100000));
                }
            }
            raids.push_back(r);
        } else if (key == "trainingentry") {
            std::string a, b, c;
            if (!(ss >> a >> b >> c)) continue;  // ignore incomplete entry
            long long troop;
            float remaining, total;
            if (!ParseInt(a, troop) || !ParseFloat(b, remaining) || !ParseFloat(c, total))
                continue;
            SavedTraining st;
            st.troop = static_cast<int>(std::clamp<long long>(troop, 0, kSaveTroopTypes - 1));
            st.remaining = std::clamp(remaining, 0.f, 1.0e6f);
            st.total = std::clamp(total, 0.f, 1.0e6f);
            training.push_back(st);
        }
        // Anything else: unknown line, ignored for forward compatibility.
    }

    if (!sawMagic || !sawResources || !sawCount) return false;
    if (static_cast<long long>(buildings.size()) != declaredCount) return false;
    if (sawTraining && static_cast<long long>(training.size()) != declaredTraining) return false;
    if (sawRaids && static_cast<long long>(raids.size()) != declaredRaids) return false;
    if (!sawRaids) raids.clear();  // ignore stray entries without a header
    if (!sawTraining) training.clear();  // ignore stray entries without a header
    (void)sawArmy;                      // presence is optional; defaults are zeros

    out.buildings = std::move(buildings);
    out.training = std::move(training);
    out.raids = std::move(raids);
    out.exists = true;
    return true;
}

}  // namespace

bool SaveFileParses(const std::string& path) {
    SaveData probe;
    return LoadOne(probe, path) && probe.exists;
}

// See Save.h. Set when the main save could not be read and no backup could replace it.
static bool gSaveWasUnreadable = false;
static bool gSaveUnreadableKept = false;

bool SaveWasUnreadable() { return gSaveWasUnreadable; }
bool SaveUnreadableKept() { return gSaveUnreadableKept; }

bool LoadGame(SaveData& out, const std::string& path) {
    if (LoadOne(out, path)) return true;

    std::error_code ec;
    if (!std::filesystem::exists(path, ec) || ec) return false;  // no file yet: a new player

    // The file is there but did not parse. Before treating the player as new, try the copy kept
    // from the previous save, and quarantine the damaged file so the next save cannot overwrite it.
    SaveData backup;
    if (LoadOne(backup, path + ".bak")) {
        std::filesystem::rename(path, path + ".bad", ec);
        out = backup;
        out.recovered = true;
        std::fprintf(stderr, "[save] main save unreadable, recovered from %s.bak\n", path.c_str());
        return true;
    }
    // Neither the save nor its backup can be read. Keep the damaged file instead of letting the next
    // autosave write over it, and tell the player his castle could not be loaded.
    std::error_code kec;
    std::filesystem::remove(path + ".bad", kec);
    ec.clear();
    std::filesystem::rename(path, path + ".bad", ec);
    gSaveWasUnreadable = (path == "save/castle.sav");
    gSaveUnreadableKept = gSaveWasUnreadable && !ec;
    std::fprintf(stderr, "[save] main save unreadable and no usable backup at %s.bak (%s %s.bad)\n",
                 path.c_str(), ec ? "could not keep" : "kept as", path.c_str());
    return false;
}

static bool WriteSaveFile(const SaveData& data, const std::string& path) {
    std::error_code ec;
    std::filesystem::path p(path);
    std::filesystem::path parent = p.parent_path();
    if (!parent.empty()) {
        std::filesystem::create_directories(parent, ec);
        if (ec) return false;
    }

    const std::filesystem::path tmp = std::filesystem::path(p.string() + ".tmp");

    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) return false;

        out << kMagic << " v" << kVersion << "\n";
        out << std::fixed << std::setprecision(3);
        out << "resources " << data.resources[0] << ' ' << data.resources[1] << ' '
            << data.resources[2] << "\n";
        out << "buildings " << data.buildings.size() << "\n";
        for (const SavedBuilding& b : data.buildings) {
            out << "building " << b.gx << ' ' << b.gy << ' ' << b.level << ' '
                << (b.flip != 0 ? 1 : 0);
            out << ' ' << b.type;  // always written so the construction fields stay aligned
            out << ' ' << b.remaining_secs << ' ' << b.total_secs << ' ' << (b.is_upgrade ? 1 : 0);
            out << ' ' << (b.damaged != 0 ? 1 : 0);
            out << "\n";
        }
        out << "army";
        for (int i = 0; i < kSaveTroopTypes; ++i) out << ' ' << data.army[i];
        out << "\n";
        out << "built";
        for (int i = 0; i < kSaveBuildTypes; ++i) out << ' ' << data.built[i];
        out << "\n";
        out << "gold " << data.gold << "\n";
        out << "trophies " << data.trophies << "\n";
        out << "research";
        for (int i = 0; i < 5; ++i) out << ' ' << data.research[i];
        out << "\n";
        out << "researchtimer " << data.research_active << ' ' << data.research_remaining << ' '
            << data.research_total << "\n";
        out << "campaign";
        for (int i = 0; i < 10; ++i) out << ' ' << data.campaign[i];
        out << "\n";
        out << "pennants " << data.pennants << "\n";
        out << "herolvl " << data.heroLvl[0] << ' ' << data.heroLvl[1] << "\n";
        out << "objectives " << data.objectives << "\n";
        out << "looted " << data.looted[0] << ' ' << data.looted[1] << ' ' << data.looted[2] << "\n";
        out << "raidswon " << data.raidsHeld << "\n";
        out << "peace " << data.peace << "\n";
        out << "saved " << (long long)std::time(nullptr) << "\n";
        out << "raids " << data.raids.size() << "\n";
        for (const SavedRaid& r : data.raids) {
            out << "raid " << r.when << ' ' << r.percent << ' ' << r.stars << ' ' << r.held
                << ' ' << r.lost[0] << ' ' << r.lost[1] << ' ' << r.lost[2]
                << ' ' << r.gold << ' ' << r.troopsLost << ' ' << r.attacker;
            for (int i = 0; i < 6; ++i) out << ' ' << r.army[i];
            out << ' ' << r.seed;
            for (int i = 0; i < 9; ++i) out << ' ' << r.garrison[i];
            out << "\n";
        }
        out << "training " << data.training.size() << "\n";
        for (const SavedTraining& t : data.training) {
            out << "trainingentry " << t.troop << ' ' << t.remaining << ' ' << t.total << "\n";
        }
        out.flush();
        if (!out) return false;
    }  // close before rename

    // Keep one previous generation, so a save that is later damaged (or a run that dies between
    // the remove and the rename below) can still be recovered from.
    if (std::filesystem::exists(p, ec) && !ec) {
        std::error_code bec;
        std::filesystem::copy_file(p, std::filesystem::path(p.string() + ".bak"),
                                   std::filesystem::copy_options::overwrite_existing, bec);
    }

    // Atomic-ish replace. std::filesystem::rename does not overwrite on all
    // platforms (notably Windows), so remove the target first if it exists.
    if (std::filesystem::exists(p, ec)) {
        std::filesystem::remove(p, ec);
        if (ec) {
            std::filesystem::remove(tmp, ec);
            return false;
        }
    }
    std::filesystem::rename(tmp, p, ec);
    if (ec) {
        std::filesystem::remove(tmp, ec);
        return false;
    }
    return true;
}

// A write that fails used to be invisible: every caller dropped SaveGame's result, so a game that could
// not write its folder (unzipped into Program Files, a read-only drive, a full disk) let the player keep
// playing and lose the whole session at the next launch. Only the main save is tracked - an export to a
// path the player picked is not the game failing to keep his progress.
static bool gSaveWriteFailed = false;

bool SaveWriteFailed() { return gSaveWriteFailed; }

bool SaveGame(const SaveData& data, const std::string& path) {
    const bool ok = WriteSaveFile(data, path);
    if (path == "save/castle.sav") gSaveWriteFailed = !ok;
    return ok;
}

} // namespace cs
