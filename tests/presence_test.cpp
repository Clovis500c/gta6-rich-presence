// GTA6RichPresence - Discord Rich Presence for GTA VI story mode.
// Copyright (C) 2026 Clovis500c. Licensed under the GNU GPL v3 or later: see LICENSE.
//
// Checks what the Rich Presence says, without the game or Discord. Run: presence_test.exe
#include <cstdio>
#include <string>

#include "presence.h"

static int g_failed = 0;

static void expect(const std::string& got, const std::string& want, const char* what) {
    if (got == want) return;
    g_failed++;
    printf("FAIL %s\n  got:  %s\n  want: %s\n", what, got.c_str(), want.c_str());
}

static void expectHas(const std::string& got, const std::string& part, const char* what) {
    if (got.find(part) != std::string::npos) return;
    g_failed++;
    printf("FAIL %s\n  got:     %s\n  missing: %s\n", what, got.c_str(), part.c_str());
}

static void expectNot(const std::string& got, const std::string& part, const char* what) {
    if (got.find(part) == std::string::npos) return;
    g_failed++;
    printf("FAIL %s\n  got:        %s\n  should lack: %s\n", what, got.c_str(), part.c_str());
}

int main() {
    const std::string off = "Off the coast of Leonida";
    // Centres from the map's own areas (data/placelist.h).
    expect(rp::zoneName(-1146.3f, 77.1f, off), "Little Cuba, Vice City", "neighbourhood centre");
    expect(rp::zoneName(-1170.1f, 5.9f, off), "Little Cuba, Vice City", "small area goes up to its neighbourhood");
    expect(rp::zoneName(-562.7f, 34.1f, off), "Downtown, Vice City", "Downtown");
    expect(rp::zoneName(-4733.0f, -2423.6f, off), "Grassrivers, Mariana County", "town with its county");
    expect(rp::zoneName(-6329.9f, 4107.5f, off), "Port Gellhorn, Kelly County", "Port Gellhorn");
    expect(rp::zoneName(40000.f, 40000.f, off), off, "far out at sea");

    expect(rp::stars(0, 5), "☆☆☆☆☆", "no star");
    expect(rp::stars(3, 5), "★★★☆☆", "three stars");
    expect(rp::stars(6, 5), "★★★★★★", "more than the maximum");

    // The estimate: calm stays professional, a rampage climbs, behaving cools it down.
    rp::ProfileEstimate e;
    for (int i = 0; i < 30; i++) e.update({});
    expect(std::to_string(rp::tierOf(e.heat())), "0", "calm play stays at the best tier");
    rp::ProfileEstimate::Second rampage;
    rampage.shot = true;
    for (int i = 0; i < 10; i++) e.update(rampage);
    rampage.wanted = 4;
    for (int i = 0; i < 10; i++) e.update(rampage);
    expect(std::to_string(rp::tierOf(e.heat())), "5", "shooting with 4 stars reaches the worst tier");
    const float hot = e.heat();
    for (int i = 0; i < 120; i++) e.update({});
    if (!(e.heat() < hot - 50)) g_failed++, printf("FAIL the estimate doesn't cool down\n");

    rp::Config c;
    rp::Snapshot g;
    g.loading = false;
    g.character = rp::kLucia;
    g.wanted = 3;
    g.x = -1146.3f;
    g.y = 77.1f;
    g.profile = rp::tierOfValue(c, 2);  // the game says 2: Violent
    std::string j = rp::activityJson(g, c, 1797500000);
    expectHas(j, "\"details\":\"Lucia · Little Cuba, Vice City\"", "details");
    expectHas(j, "\"state\":\"Violent · Wanted ★★★☆☆\"", "state with the game's profile");
    expectHas(j, "\"large_image\":\"https://wsrv.nl/?url=www.rockstargames.com/VI/", "the GTA VI logo");
    expectHas(j, "violent.png\",\"small_text\":\"Lucia: Violent\"", "profile face and hover text");
    // The game's numbers, as its own table names them.
    const char* names[] = {"Psycho", "Sadistic", "Violent", "Hardened", "Professional", "Irredeemable", "", "Psycho"};
    for (int v = 0; v < 8; v++) {
        const int t = rp::tierOfValue(c, v);
        expect(t < 0 ? "" : c.tiers[t], names[v], ("game value " + std::to_string(v)).c_str());
    }
    expectHas(j, "\"timestamps\":{\"start\":1797500000}", "elapsed time");

    g.character = rp::kJason;
    g.wanted = 0;
    g.profile = -1;  // not readable: the estimate
    g.heat = 0;
    j = rp::activityJson(g, c, 0);
    expectHas(j, "\"details\":\"Jason · Little Cuba, Vice City\"", "Jason");
    expectHas(j, "\"state\":\"Professional (estimated) · Not wanted\"", "estimated profile, not wanted");

    g.character = 0;
    j = rp::activityJson(g, c, 0);
    expectHas(j, "\"details\":\"Someone else · Little Cuba, Vice City\"", "another model");
    expectHas(j, "professional.png", "the best tier's face");

    rp::Snapshot loading;
    j = rp::activityJson(loading, c, 0);
    expectHas(j, "\"details\":\"Loading…\"", "loading");
    expectHas(j, "large_image", "logo while loading");
    expectNot(j, "\"state\"", "no state while loading");
    expectNot(j, "small_image", "no profile while loading");

    // Settings, as a player would write them (UTF-8 with a BOM, comments, spaces).
    auto ini = rp::parseIni(
        "\xEF\xBB\xBF; comment\n[discord]\nclient_id = 123456789012345678\n\n[text]\ndetails = Joue {character}\n"
        "state = {zone} · {wanted}\nwanted_some = Recherché {level}/5\n[show]\nzone = 1\nelapsed = 0\n"
        "[images]\nlogo =\n[criminal_profile]\nread = 0\nvalue_4 = 9\ntier_4 = Psychopathe\n");
    rp::Config c2 = rp::configFrom(ini);
    expect(c2.clientId, "123456789012345678", "client id");
    expect(c2.readProfile ? "1" : "0", "0", "read = 0");
    expect(std::to_string(rp::tierOfValue(c2, 9)), "4", "a tier's value from the ini");
    expect(std::to_string(rp::tierOfValue(c2, 99)), "-1", "a value no tier has");
    g.character = rp::kJason;
    g.wanted = 2;
    g.profile = 4;
    j = rp::activityJson(g, c2, 0);
    expectHas(j, "\"details\":\"Joue Jason\"", "custom details");
    expectHas(j, "\"state\":\"Little Cuba, Vice City · Recherché 2/5\"", "custom state with {level}");
    expectHas(j, "Jason: Psychopathe", "custom tier name");
    expectNot(j, "timestamps", "elapsed=0");
    expectNot(j, "large_image", "no large picture when the logo is emptied");

    c2.showWanted = false;
    j = rp::activityJson(g, c2, 0);
    expectHas(j, "\"state\":\"Little Cuba, Vice City\"", "no dangling separator when the wanted level is off");

    expect(rp::jsonString("a\"b\\c\n"), "\"a\\\"b\\\\c\\u000a\"", "JSON escaping");

    printf(g_failed ? "%d test(s) failed\n" : "all tests passed\n", g_failed);
    return g_failed ? 1 : 0;
}
