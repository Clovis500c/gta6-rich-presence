// GTA6RichPresence - Discord Rich Presence for GTA VI story mode.
// Copyright (C) 2026 Clovis500c. Licensed under the GNU GPL v3 or later: see LICENSE.
//
// Shows a sample GTA VI card on your Discord profile, without the game, to check GTA6RichPresence.ini. The criminal
// profile is picked at random, so each run shows another tier's name and face.
//   rpc_test.exe [path\to\GTA6RichPresence.ini] [seconds, 30 by default]
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>

#include "discord_ipc.h"
#include "presence.h"

int main(int argc, char** argv) {
    const char* path = argc > 1 ? argv[1] : "GTA6RichPresence.ini";
    const int seconds = argc > 2 && atoi(argv[2]) > 0 ? atoi(argv[2]) : 30;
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
    srand(static_cast<unsigned>(time(nullptr)));
    g.profile = rand() % rp::kTiers;
    printf("Criminal profile: %s\n", cfg.tiers[g.profile].c_str());
    std::string activity = rp::activityJson(g, cfg, static_cast<long long>(time(nullptr)));
    printf("Sending: %s\n", activity.c_str());
    ipc.setActivity(activity);
    for (int i = 0; i < seconds * 10; i++) {
        ipc.poll();
        if (!ipc.lastError().empty() && ipc.lastError().find("ERROR") != std::string::npos) {
            printf("Discord answered: %s\n", ipc.lastError().c_str());
            return 1;
        }
        Sleep(100);
    }
    printf("Done: the card should have shown on your Discord profile for %d s.\n", seconds);
    return 0;
}
