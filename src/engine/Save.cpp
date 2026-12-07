#include "Save.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace cs {
namespace {

constexpr const char* kMagic = "CastleSiegeSave";
constexpr int kVersion = 1;
// Sanity bound so a corrupt count can never make us allocate/reserve wildly.
constexpr long long kMaxBuildings = 100000;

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

bool LoadGame(SaveData& out, const std::string& path) {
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
    long long declaredCount = 0;
    std::vector<SavedBuilding> buildings;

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
            std::string a, b, c, d;
            if (!(ss >> a >> b >> c >> d)) continue;  // ignore incomplete unknown-ish line
            long long gx, gy, level, flip;
            if (!ParseInt(a, gx) || !ParseInt(b, gy) || !ParseInt(c, level) || !ParseInt(d, flip))
                continue;
            SavedBuilding sb;
            sb.gx = static_cast<int>(std::clamp<long long>(gx, -100000, 100000));
            sb.gy = static_cast<int>(std::clamp<long long>(gy, -100000, 100000));
            sb.level = static_cast<int>(std::clamp<long long>(level, 1, 100000));
            sb.flip = (flip != 0) ? 1 : 0;
            buildings.push_back(sb);
        }
        // Anything else: unknown line, ignored for forward compatibility.
    }

    if (!sawMagic || !sawResources || !sawCount) return false;
    if (static_cast<long long>(buildings.size()) != declaredCount) return false;

    out.buildings = std::move(buildings);
    out.exists = true;
    return true;
}

bool SaveGame(const SaveData& data, const std::string& path) {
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
                << (b.flip != 0 ? 1 : 0) << "\n";
        }
        out.flush();
        if (!out) return false;
    }  // close before rename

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

} // namespace cs
