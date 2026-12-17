// GTA6RichPresence - Discord Rich Presence for GTA VI story mode.
// Copyright (C) 2026 Clovis500c. Licensed under the GNU GPL v3 or later: see LICENSE.
//
// What the Rich Presence says, from a snapshot of the game: no game or Discord calls here, so tests/ can check it.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <map>
#include <string>

#include "zones.h"

namespace rp {

constexpr uint32_t kJason = 0x072B3FF4u;  // VI_GET_PLAYER_CHARACTER_HASH (ViceHook docs/research/player-model.md)
constexpr uint32_t kLucia = 0xD058819Fu;
constexpr int kTiers = 5;  // the criminal profile's tiers, best to worst

struct Snapshot {
    bool loading = true;     // loading screen, or no player ped yet
    uint32_t character = 0;  // 0 while the player is another model (ViceMenu's Change model)
    int wanted = 0;
    float x = 0, y = 0;
    float heat = 0;          // ProfileEstimate::heat(), for the estimate
    int profile = -1;        // the game's own criminal profile tier, -1 when it can't be read
};

// ---------------------------------------------------------------------------
// The criminal profile estimate, used until the game's own profile stat is known (see [criminal_profile] in the .ini
// and the discovery mode). Shooting, fighting and earning stars heat it up, and it cools down while the player
// behaves. 0 = professional, 100 = the worst tier. Fed once a second.
// ---------------------------------------------------------------------------
class ProfileEstimate {
public:
    struct Second {
        bool shot = false;     // IS_PED_SHOOTING was true on some frame of this second
        bool melee = false;    // IS_PED_IN_MELEE_COMBAT likewise
        int wanted = 0;        // the wanted level now
        bool died = false;     // the player died this second
    };

    void update(const Second& s) {
        float d = 0;
        if (s.shot) d += 4.f;
        if (s.melee) d += 3.f;
        if (s.wanted > lastWanted_) d += 10.f * static_cast<float>(s.wanted - lastWanted_);
        d += 0.4f * static_cast<float>(s.wanted);
        if (!s.shot && !s.melee) d -= 0.6f;  // cooling down
        heat_ = std::clamp(heat_ + d, 0.f, 100.f);
        if (s.died) heat_ *= 0.6f;  // death sobers you up a bit
        lastWanted_ = s.wanted;
    }

    float heat() const { return heat_; }
    void set(float heat) { heat_ = std::clamp(heat, 0.f, 100.f); }

private:
    float heat_ = 0;
    int lastWanted_ = 0;
};

// The estimate's tier: 0 best to kTiers - 1 worst.
inline int tierOf(float heat) { return std::min(kTiers - 1, static_cast<int>(heat / (100.f / kTiers))); }

// ---------------------------------------------------------------------------
// Settings: GTA6RichPresence.ini, read as UTF-8 (GetPrivateProfileString would read it as ANSI and break "★").
// ---------------------------------------------------------------------------
#define TWEMOJI "https://cdn.jsdelivr.net/gh/jdecked/twemoji@15.1.0/assets/72x72/"

struct Config {
    std::string clientId;
    std::string details = "{character} · {zone}";
    std::string state = "{profile} · {wanted}";
    std::string wantedNone = "Not wanted";
    std::string wantedSome = "Wanted {stars}";
    std::string loading = "Loading…";
    std::string jason = "Jason";
    std::string lucia = "Lucia";
    std::string other = "Someone else";
    std::string offshore = "Off the coast of Leonida";
    std::string profileText = "{character}: {profile}";
    std::string estimated = "{profile} (estimated)";
    std::string tiers[kTiers] = {"Professional", "Hardened", "Violent", "Psycho", "Irredeemable"};
    // Linked, not copied: the GTA VI logo on Rockstar Games' site, and Twemoji faces (CC BY 4.0) on jsDelivr.
    std::string logoImage = "https://wsrv.nl/?url=www.rockstargames.com/VI/_next/static/media/poster_logo.0gjrky9to8luz.png&cx=315&cy=394&cw=1130&ch=1130&precrop&w=512&output=png";
    std::string logoText = "Grand Theft Auto VI";
    std::string tierImages[kTiers] = {TWEMOJI "1f607.png", TWEMOJI "1f610.png", TWEMOJI "1f620.png",
                                      TWEMOJI "1f608.png", TWEMOJI "1f47f.png"};
    // The game's criminal profile stat: a stat id is its hash and a scope per lead (0 = not known yet).
    uint32_t profileStat = 0;
    uint32_t profileScopeJason = 0x25350e5cu, profileScopeLucia = 0xb3634b85u;  // ViceMenu's lead scopes
    int profileValues[kTiers] = {0, 1, 2, 3, 4};  // the stat's value for each tier
    bool discovery = false;
    int maxStars = 5;
    bool showZone = true;
    bool showWanted = true;
    bool showProfile = true;
    bool showElapsed = true;
};

#undef TWEMOJI

inline std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

// "section.key" -> value. Lines starting with ; or # are comments.
inline std::map<std::string, std::string> parseIni(std::string text) {
    std::map<std::string, std::string> out;
    if (text.rfind("\xEF\xBB\xBF", 0) == 0) text.erase(0, 3);  // UTF-8 BOM
    std::string section;
    size_t pos = 0;
    while (pos < text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        std::string line = trim(text.substr(pos, end - pos));
        pos = end + 1;
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        if (line.front() == '[' && line.back() == ']') {
            section = trim(line.substr(1, line.size() - 2));
            continue;
        }
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        out[section + "." + trim(line.substr(0, eq))] = trim(line.substr(eq + 1));
    }
    return out;
}

inline Config configFrom(const std::map<std::string, std::string>& ini) {
    Config c;
    auto str = [&](const std::string& key, std::string& v) {
        auto it = ini.find(key);
        if (it != ini.end()) v = it->second;
    };
    auto flag = [&](const char* key, bool& v) {
        auto it = ini.find(key);
        if (it != ini.end()) v = it->second == "1" || it->second == "true" || it->second == "yes";
    };
    str("discord.client_id", c.clientId);
    str("text.details", c.details);
    str("text.state", c.state);
    str("text.wanted_none", c.wantedNone);
    str("text.wanted_some", c.wantedSome);
    str("text.loading", c.loading);
    str("text.jason", c.jason);
    str("text.lucia", c.lucia);
    str("text.other", c.other);
    str("text.offshore", c.offshore);
    str("text.profile_hover", c.profileText);
    str("text.estimated", c.estimated);
    str("images.logo", c.logoImage);
    str("images.logo_text", c.logoText);
    auto hex = [&](const char* key, uint32_t& v) {
        auto it = ini.find(key);
        if (it != ini.end() && !it->second.empty()) v = static_cast<uint32_t>(strtoul(it->second.c_str(), nullptr, 0));
    };
    for (int i = 0; i < kTiers; i++) {
        str("criminal_profile.tier_" + std::to_string(i), c.tiers[i]);
        str("images.profile_" + std::to_string(i), c.tierImages[i]);
        auto it = ini.find("criminal_profile.value_" + std::to_string(i));
        if (it != ini.end() && !it->second.empty()) c.profileValues[i] = atoi(it->second.c_str());
    }
    hex("criminal_profile.stat", c.profileStat);
    hex("criminal_profile.scope_jason", c.profileScopeJason);
    hex("criminal_profile.scope_lucia", c.profileScopeLucia);
    flag("criminal_profile.discovery", c.discovery);
    flag("show.zone", c.showZone);
    flag("show.wanted", c.showWanted);
    flag("show.profile", c.showProfile);
    flag("show.elapsed", c.showElapsed);
    auto it = ini.find("text.max_stars");
    if (it != ini.end()) c.maxStars = atoi(it->second.c_str());
    if (c.maxStars < 1 || c.maxStars > 10) c.maxStars = 5;
    return c;
}

// ---------------------------------------------------------------------------
// Where the player is: the nearest of the map's areas, named by its first named neighbourhood or town, and the
// town or county that holds it ("Little Cuba, Vice City", "Grassrivers, Mariana County").
// ---------------------------------------------------------------------------
inline int namedUp(int i) {
    while (i >= 0 && !kZones[i].named) i = kZones[i].parent;
    return i;
}

inline std::string zoneName(float x, float y, const std::string& offshore) {
    int best = -1;
    float bestD = 0;
    for (int i = 0; i < static_cast<int>(std::size(kZones)); i++) {
        if (kZones[i].kind < 3) continue;  // state, counties and districts are too large for their centre to mean much
        float dx = kZones[i].x - x, dy = kZones[i].y - y, d = dx * dx + dy * dy;
        if (best < 0 || d < bestD) best = i, bestD = d;
    }
    if (best < 0 || std::sqrt(bestD) > 2500.f) return offshore;
    int a = namedUp(best);
    if (a < 0 || kZones[a].kind < 1) return offshore;
    int b = namedUp(kZones[a].parent);
    if (kZones[a].kind == 1 || b < 0 || kZones[b].kind < 1) return kZones[a].name;
    return std::string(kZones[a].name) + ", " + kZones[b].name;
}

// ---------------------------------------------------------------------------
// The activity sent to Discord.
// ---------------------------------------------------------------------------
inline std::string replaceAll(std::string s, const std::string& from, const std::string& to) {
    for (size_t p = s.find(from); p != std::string::npos; p = s.find(from, p + to.size())) s.replace(p, from.size(), to);
    return s;
}

inline std::string jsonString(const std::string& s) {
    std::string o = "\"";
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') o += '\\', o += static_cast<char>(c);
        else if (c < 0x20) {
            char b[8];
            snprintf(b, sizeof(b), "\\u%04x", c);
            o += b;
        } else o += static_cast<char>(c);
    }
    return o + "\"";
}

// Discord wants 2 to 128 characters in details, state and the image texts.
inline std::string fit(std::string s) {
    s = trim(s);
    if (s.size() > 120) {
        size_t cut = 120;
        while (cut && (static_cast<unsigned char>(s[cut]) & 0xC0) == 0x80) cut--;  // not inside a UTF-8 character
        s = s.substr(0, cut) + "…";
    }
    while (s.size() < 2) s += ' ';
    return s;
}

inline std::string stars(int level, int maxStars) {
    if (level > maxStars) maxStars = level;
    std::string s;
    for (int i = 0; i < maxStars; i++) s += i < level ? "★" : "☆";
    return s;
}

// The tier of a value of the game's profile stat, -1 for a value no tier has.
inline int tierOfValue(const Config& c, int64_t value) {
    for (int i = 0; i < kTiers; i++)
        if (c.profileValues[i] == value) return i;
    return -1;
}

inline std::string activityJson(const Snapshot& g, const Config& c, long long startEpoch) {
    const bool jason = g.character == kJason, lucia = g.character == kLucia;
    const std::string character = jason ? c.jason : lucia ? c.lucia : c.other;
    const bool real = g.profile >= 0 && g.profile < kTiers;
    const int tier = real ? g.profile : tierOf(g.heat);
    const std::string zone = c.showZone ? zoneName(g.x, g.y, c.offshore) : "";
    const std::string profile =
        !c.showProfile ? "" : real ? c.tiers[tier] : replaceAll(c.estimated, "{profile}", c.tiers[tier]);
    std::string wanted;
    if (c.showWanted)
        wanted = g.wanted > 0 ? replaceAll(replaceAll(c.wantedSome, "{stars}", stars(g.wanted, c.maxStars)), "{level}",
                                           std::to_string(g.wanted))
                              : c.wantedNone;

    auto fill = [&](std::string t) {
        t = replaceAll(t, "{character}", character);
        t = replaceAll(t, "{zone}", zone);
        t = replaceAll(t, "{wanted}", wanted);
        t = replaceAll(t, "{profile}", profile);
        // A part switched off leaves no dangling separator.
        const std::string sep = "·";  // two bytes in UTF-8
        t = replaceAll(t, " " + sep + "  " + sep + " ", " " + sep + " ");
        for (bool cut = true; cut;) {
            t = trim(t);
            cut = false;
            if (t.rfind(sep, 0) == 0) t.erase(0, sep.size()), cut = true;
            if (t.size() >= sep.size() && t.compare(t.size() - sep.size(), sep.size(), sep) == 0)
                t.erase(t.size() - sep.size()), cut = true;
        }
        return fit(t);
    };

    const std::string details = g.loading ? fit(c.loading) : fill(c.details);
    const std::string state = g.loading ? "" : fill(c.state);

    std::string j = "{\"type\":0,\"details\":" + jsonString(details);
    if (!trim(state).empty()) j += ",\"state\":" + jsonString(state);
    if (c.showElapsed) j += ",\"timestamps\":{\"start\":" + std::to_string(startEpoch) + "}";

    // Large picture: the GTA VI logo. Small picture: the criminal profile's face.
    std::string assets;
    if (!c.logoImage.empty())
        assets += "\"large_image\":" + jsonString(c.logoImage) + ",\"large_text\":" + jsonString(fit(c.logoText));
    if (!g.loading && c.showProfile && !c.tierImages[tier].empty()) {
        if (!assets.empty()) assets += ",";
        assets += "\"small_image\":" + jsonString(c.tierImages[tier]) + ",\"small_text\":" + jsonString(fill(c.profileText));
    }
    if (!assets.empty()) j += ",\"assets\":{" + assets + "}";
    return j + "}";
}

}  // namespace rp
