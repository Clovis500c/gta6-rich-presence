// GTA6RichPresence - Discord Rich Presence for GTA VI story mode.
// Copyright (C) 2026 Clovis500c. Licensed under the GNU GPL v3 or later: see LICENSE.
//
// Shows a sample GTA VI card on your Discord profile for 30 s, without the game, to check GTA6RichPresence.ini.
//   rpc_test.exe [path\to\GTA6RichPresence.ini]
#include <cstdio>
#include <ctime>
#include <string>

#include "discord_ipc.h"
#include "presence.h"

int main(int argc, char** argv) {
    const char* path = argc > 1 ? argv[1] : "GTA6RichPresence.ini";
    std::string text;
    if (FILE* f = fopen(path, "rb")) {
        char buf[4096];
        for (size_t n; (n = fread(buf, 1, sizeof(buf), f)) > 0;) text.append(buf, n);
        fclose(f);
    } else {
        printf("Can't open %s\n", path);
        return 2;
    }
    rp::Config cfg = rp::configFrom(rp::parseIni(text));
    if (cfg.clientId.empty()) {
        printf("No client_id in [discord] of %s\n", path);
        return 2;
    }

    DiscordIpc ipc(cfg.clientId);
    if (!ipc.connect()) {
        printf("Can't reach Discord: %s\n", ipc.lastError().c_str());
        return 1;
    }
    for (int i = 0; i < 50 && ipc.state() != DiscordIpc::State::Ready; i++) {
        if (!ipc.poll()) break;
        Sleep(100);
    }
    if (ipc.state() != DiscordIpc::State::Ready) {
        printf("Discord refused the connection: %s\n", ipc.lastError().c_str());
        return 1;
    }

    rp::Snapshot g;
    g.loading = false;
    g.character = rp::kLucia;
    g.wanted = 3;
    g.x = -1146.3f;  // Little Cuba, Vice City
    g.y = 77.1f;
    g.profile = 3;  // Psycho
    std::string activity = rp::activityJson(g, cfg, static_cast<long long>(time(nullptr)));
    printf("Sending: %s\n", activity.c_str());
    ipc.setActivity(activity);
    for (int i = 0; i < 300; i++) {
        ipc.poll();
        if (!ipc.lastError().empty() && ipc.lastError().find("ERROR") != std::string::npos) {
            printf("Discord answered: %s\n", ipc.lastError().c_str());
            return 1;
        }
        Sleep(100);
    }
    printf("Done: the card should have shown on your Discord profile for 30 s.\n");
    return 0;
}
