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
// Leonida, your wanted level and your criminal profile, read from the game.
#include <ctime>
#include <memory>

#include "natives.h"  // main.h, types.h, nativecaller.h

#include "discord_ipc.h"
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

// The game's criminal profile ("temperament") of a lead: the number the game's own table turns into a name. Native
// 0x6FD083FFCF8D1155 is a plain getter (a hash table lookup, then the score's tier), cheap once a second. It returns
// 6 for a key it has no profile for: then the lead's stat scope is tried, in case the game keys it by that.
static int criminalProfile(uint32_t character) {
    const int v = PLAYER::_0x6FD083FFCF8D1155(static_cast<Hash>(character));
    if (v != 6) return v;
    const uint32_t scope = character == rp::kLucia ? 0xB3634B85u : 0x25350E5Cu;
    return PLAYER::_0x6FD083FFCF8D1155(static_cast<Hash>(scope));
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
            if (cfg.readProfile && (s.character == rp::kJason || s.character == rp::kLucia)) {
                const int v = criminalProfile(s.character);
                s.profile = rp::tierOfValue(cfg, v);
                if (v != lastProfileValue) {
                    lastProfileValue = v;
                    logMsg(std::string(s.character == rp::kLucia ? "Lucia" : "Jason") + "'s criminal profile: " +
                           std::to_string(v) + (s.profile < 0 ? " (no tier has it: the estimate shows instead)"
                                                              : " = " + cfg.tiers[s.profile]));
                }
            }
        }
        second = {};
        s.heat = estimate.heat();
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
