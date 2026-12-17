// GTA6RichPresence - Discord Rich Presence for GTA VI story mode.
// Copyright (C) 2026 Clovis500c. Licensed under the GNU GPL v3 or later: see LICENSE.
//
// Discovery mode: finds the stat the game keeps the criminal profile in. The stat's hash is not known (ViceHook's
// docs/VICEMENU.md: the game's stats file has no names), so the plugin watches every stat the game's own scripts read
// (STAT_ID_GET_INT / FLOAT / BOOL) and every number they hand to the UI (DATABINDING), with the values. Press F12 on
// the pause menu's "Jason and Lucia" page: GTA6RichPresence-discovery.txt then lists what was read in the last 10 s.
#pragma once
#include <atomic>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "main.h"

namespace disc {

enum Kind : uint8_t { StatInt, StatFloat, StatBool, BindAddInt, BindWriteInt };
inline const char* const kKindNames[] = {"STAT_ID_GET_INT", "STAT_ID_GET_FLOAT", "STAT_ID_GET_BOOL",
                                         "DATABINDING_ADD_DATA_INT_BY_HASH", "DATABINDING_WRITE_DATA_INT"};

struct Key {
    uint8_t kind;
    uint64_t a, b;  // stats: hash and scope; databinding: container and hash
    bool operator<(const Key& o) const {
        return kind != o.kind ? kind < o.kind : a != o.a ? a < o.a : b < o.b;
    }
};

struct Rec {
    uint64_t count = 0, firstMs = 0, lastMs = 0;
    std::vector<int64_t> values;  // the distinct values seen, up to 8
};

inline std::mutex g_mu;
inline std::map<Key, Rec> g_recs;
inline std::atomic<bool> g_mark{false};
inline uint64_t g_startMs = 0;

inline void record(uint8_t kind, uint64_t a, uint64_t b, int64_t value) {
    const uint64_t now = GetTickCount64();
    std::lock_guard<std::mutex> lock(g_mu);  // held for a few map operations only
    if (g_recs.size() > 20000) return;
    Rec& r = g_recs[Key{kind, a, b}];
    if (!r.count) r.firstMs = now;
    r.count++;
    r.lastMs = now;
    for (int64_t v : r.values)
        if (v == value) return;
    if (r.values.size() < 8) r.values.push_back(value);
}

// A stat getter: cell 0 points at the stat id (hash, scope), cell 1 at where the value went. Runs after the call.
inline void watchStat(uint8_t kind, const uint64_t* args, int argc, const uint64_t* ret) {
    if (argc < 2 || !ret || !(ret[0] & 0xFF)) return;  // the stat wasn't there
    alignas(16) uint64_t id[2] = {};
    alignas(16) uint64_t out[2] = {};
    if (!memRead(reinterpret_cast<const void*>(args[0]), id, sizeof(id))) return;
    if (!memRead(reinterpret_cast<const void*>(args[1]), out, sizeof(out))) return;
    int64_t v = static_cast<int32_t>(out[0]);
    if (kind == StatFloat) {
        float f;
        memcpy(&f, &out[0], sizeof(f));
        v = static_cast<int64_t>(f * 1000.f);  // a float is kept in thousandths
    } else if (kind == StatBool) {
        v = out[0] & 0xFF;
    }
    record(kind, id[0] & 0xFFFFFFFFull, id[1] & 0xFFFFFFFFull, v);
}

inline void onStatInt(uint64_t, const uint64_t* a, int n, const uint64_t* r) { watchStat(StatInt, a, n, r); }
inline void onStatFloat(uint64_t, const uint64_t* a, int n, const uint64_t* r) { watchStat(StatFloat, a, n, r); }
inline void onStatBool(uint64_t, const uint64_t* a, int n, const uint64_t* r) { watchStat(StatBool, a, n, r); }
// (container, hash, value)
inline void onBindAdd(uint64_t, const uint64_t* a, int n, const uint64_t*) {
    if (n >= 3) record(BindAddInt, a[0] & 0xFFFFFFFFull, a[1] & 0xFFFFFFFFull, static_cast<int32_t>(a[2]));
}
// (entry, value)
inline void onBindWrite(uint64_t, const uint64_t* a, int n, const uint64_t*) {
    if (n >= 2) record(BindWriteInt, a[0] & 0xFFFFFFFFull, 0, static_cast<int32_t>(a[1]));
}

inline void onKey(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL wasDownBefore, BOOL isUpNow) {
    if (key == VK_F12 && !wasDownBefore && !isUpNow) g_mark = true;
}

// From the script thread. Returns how many natives are watched.
inline int start() {
    g_startMs = GetTickCount64();
    int n = 0;
    n += nativeWatch(0x37FD10C1898043D5ull, onStatInt) != FALSE;    // STAT_ID_GET_INT
    n += nativeWatch(0x63953AB228519363ull, onStatFloat) != FALSE;  // STAT_ID_GET_FLOAT
    n += nativeWatch(0x518C0B70EE4A192Dull, onStatBool) != FALSE;   // STAT_ID_GET_BOOL
    n += nativeWatch(0x0BCAF521D9806AD8ull, onBindAdd) != FALSE;    // _DATABINDING_ADD_DATA_INT_BY_HASH
    n += nativeWatch(0xC8994726CCA3C094ull, onBindWrite) != FALSE;  // _DATABINDING_WRITE_DATA_INT
    keyboardHandlerRegister(onKey);
    return n;
}

inline void stop() { keyboardHandlerUnregister(onKey); }

// Appends a section to the discovery file: what was read in the 10 s before F12. Script thread.
inline bool writeMark(const std::wstring& path, int mark, const char* who) {
    const uint64_t now = GetTickCount64();
    std::vector<std::pair<Key, Rec>> recent;
    size_t total = 0;
    {
        std::lock_guard<std::mutex> lock(g_mu);
        total = g_recs.size();
        for (const auto& kv : g_recs)
            if (now - kv.second.lastMs <= 10000) recent.push_back(kv);
    }
    FILE* f = _wfopen(path.c_str(), L"ab");
    if (!f) return false;
    fprintf(f, "=== F12 #%d at %llu s, playing %s: %zu reads in the last 10 s (of %zu watched) ===\n", mark,
            static_cast<unsigned long long>((now - g_startMs) / 1000), who, recent.size(), total);
    fprintf(f, "kind\ta (hash or container)\tb (scope or hash)\tcount\tnew\tvalues\n");
    for (const auto& [k, r] : recent) {
        std::string values;
        for (int64_t v : r.values) values += (values.empty() ? "" : ",") + std::to_string(v);
        fprintf(f, "%s\t0x%08llX\t0x%08llX\t%llu\t%s\t%s\n", kKindNames[k.kind], static_cast<unsigned long long>(k.a),
                static_cast<unsigned long long>(k.b), static_cast<unsigned long long>(r.count),
                now - r.firstMs <= 10000 ? "yes" : "", values.c_str());
    }
    fprintf(f, "\n");
    fclose(f);
    return true;
}

}  // namespace disc
