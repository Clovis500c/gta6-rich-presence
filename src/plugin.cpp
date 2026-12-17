// GTA6RichPresence - Discord Rich Presence for GTA VI story mode.
// Copyright (C) 2026 Clovis500c
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the
// implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more
// details. You should have received a copy of it along with this program (LICENSE); if not, see
// <https://www.gnu.org/licenses/>.
//
// A ViceHook plugin (it runs under VODKA, larp, VIctory...). Shows the lead you play (Jason or Lucia), where you are in
// Leonida, your wanted level and a conscience meter that the plugin works out from how you play.
#include <ctime>
#include <memory>

#include "natives.h"  // main.h, types.h, nativecaller.h

#include "discord_ipc.h"
#include "discovery.h"
#include "presence.h"

static HMODULE g_module;
static std::unique_ptr<DiscordIpc> g_ipc;

static void logMsg(const std::string& line) { logLine(("GTA6RichPresence: " + line).c_str()); }

// The game's BOOL is one byte in an 8-byte cell: look at that byte only.
static bool yes(BOOL v) { return (v & 0xFF) != 0; }

// A file beside the .asi, such as GTA6RichPresence.ini (GetModuleFileName gives the mods folder, even on a hot reload).
static std::wstring besideMe(const wchar_t* suffix) {
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(g_module, path, MAX_PATH);
    std::wstring p(path, n);
    size_t dot = p.find_last_of(L'.');
    return (dot == std::wstring::npos ? p : p.substr(0, dot)) + suffix;
}

// A stat of the game's: a stat id is two cells, the stat's hash and its scope (as ViceMenu reads the bank).
static bool statInt(uint32_t stat, uint32_t scope, int64_t* value) {
    alignas(16) uint64_t id[4] = {stat, scope};
    alignas(16) int64_t out[2] = {};
    if (!yes(STATS::STAT_ID_GET_INT(reinterpret_cast<Any>(id), reinterpret_cast<Any>(out)))) return false;
    *value = static_cast<int32_t>(out[0]);
    return true;
}

static rp::Config loadConfig() {
    std::string text;
    if (FILE* f = _wfopen(besideMe(L".ini").c_str(), L"rb")) {
        char buf[4096];
        for (size_t n; (n = fread(buf, 1, sizeof(buf), f)) > 0;) text.append(buf, n);
        fclose(f);
    } else {
        logMsg("GTA6RichPresence.ini not found next to the .asi");
    }
    return rp::configFrom(rp::parseIni(text));
}

static void onUnload() {
    disc::stop();
    if (!g_ipc) return;
    g_ipc->setActivity("null");  // a reload clears the card; the new copy sets it again
    g_ipc->close();
}

static void scriptMain() {
    const rp::Config cfg = loadConfig();
    if (cfg.clientId.empty() || cfg.clientId.find_first_not_of("0123456789") != std::string::npos) {
        logMsg("no valid client_id in [discord] of GTA6RichPresence.ini: Rich Presence off");
        showNotification("GTA6RichPresence: put your Discord Application ID in GTA6RichPresence.ini");
        for (;;) WAIT(60000);
    }
    unloadHandlerRegister(g_module, onUnload);
    g_ipc = std::make_unique<DiscordIpc>(cfg.clientId);

    const long long start = static_cast<long long>(time(nullptr));
    rp::ProfileEstimate estimate;
    rp::ProfileEstimate::Second second;
    int marks = 0;
    if (cfg.discovery) {
        const int n = disc::start();
        logMsg("discovery mode: watching " + std::to_string(n) + " of 5 natives; F12 writes a snapshot");
        showNotification("GTA6RichPresence discovery: open the pause menu's Jason and Lucia page, then press F12");
    }
    int64_t lastProfileValue = INT64_MIN;
    bool wasDead = false;
    std::string sent, lastError;
    ULONGLONG lastTick = GetTickCount64(), lastTry = 0, lastSend = 0;
    bool announced = false;

    for (;;) {
        WAIT(0);
        // Every frame: catch a shot or a punch, which last only a few frames.
        const bool loading = yes(DLC::GET_IS_LOADING_SCREEN_ACTIVE());
        const Ped me = loading ? Ped{} : PLAYER::PLAYER_PED_ID();
        if (me.valid()) {
            second.shot |= yes(PED::IS_PED_SHOOTING(me));
            second.melee |= yes(PED::IS_PED_IN_MELEE_COMBAT(me));
        }

        const ULONGLONG now = GetTickCount64();
        if (now - lastTick < 1000) continue;
        lastTick = now;

        // Once a second: read the rest, move the conscience meter, talk to Discord.
        rp::Snapshot s;
        if (me.valid()) {
            s.loading = false;
            s.character = static_cast<uint32_t>(PLAYER::VI_GET_PLAYER_CHARACTER_HASH(PLAYER::GET_PLAYER_INDEX()));
            s.wanted = PLAYER::GET_PLAYER_WANTED_LEVEL(me);
            if (s.wanted < 0 || s.wanted > 10) s.wanted = 0;
            const Vector3 p = ENTITY::GET_ENTITY_COORDS(me, FALSE);
            s.x = p.x;
            s.y = p.y;
            const bool dead = yes(ENTITY::IS_ENTITY_DEAD(me));
            second.wanted = s.wanted;
            second.died = dead && !wasDead;
            wasDead = dead;
            estimate.update(second);
            if (cfg.profileStat) {  // the game's own criminal profile, once its stat is known
                const uint32_t scope = s.character == rp::kLucia ? cfg.profileScopeLucia : cfg.profileScopeJason;
                int64_t v = 0;
                if (statInt(cfg.profileStat, scope, &v)) {
                    s.profile = rp::tierOfValue(cfg, v);
                    if (v != lastProfileValue) {
                        lastProfileValue = v;
                        logMsg("criminal profile stat reads " + std::to_string(v) +
                               (s.profile < 0 ? " (no tier has this value)" : ""));
                    }
                }
            }
        }
        second = {};
        s.heat = estimate.heat();
        if (cfg.discovery && disc::g_mark.exchange(false)) {
            const char* who = s.character == rp::kJason ? "Jason" : s.character == rp::kLucia ? "Lucia" : "another model";
            const bool ok = disc::writeMark(besideMe(L"-discovery.txt"), ++marks, who);
            showNotification(ok ? ("GTA6RichPresence: snapshot #" + std::to_string(marks) + " saved").c_str()
                                : "GTA6RichPresence: can't write the discovery file");
        }
        const std::string activity = rp::activityJson(s, cfg, start);

        if (g_ipc->state() == DiscordIpc::State::Disconnected && (lastTry == 0 || now - lastTry > 15000)) {
            lastTry = now;
            sent.clear();
            g_ipc->connect();
        }
        g_ipc->poll();
        if (g_ipc->lastError() != lastError) {
            lastError = g_ipc->lastError();
            logMsg("Discord: " + lastError);
        }
        if (g_ipc->state() == DiscordIpc::State::Ready) {
            if (!announced) {
                announced = true;
                logMsg("connected to Discord");
                showNotification("Discord Rich Presence connected");
            }
            // Discord takes 5 updates per 20 s: send a change at most every 5 s.
            if (activity != sent && (sent.empty() || now - lastSend >= 5000) && g_ipc->setActivity(activity)) {
                sent = activity;
                lastSend = now;
            }
        }
    }
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        DisableThreadLibraryCalls(module);
        scriptRegister(module, scriptMain);
    } else if (reason == DLL_PROCESS_DETACH) {
        scriptUnregister(module);
        g_ipc.reset();  // closes the pipe; Discord clears the card when the game exits
    }
    return TRUE;
}
