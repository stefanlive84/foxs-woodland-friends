/* host-only: patch the loaded pet from $WG_CHEAT ("coins=120,feeds=9,own=27;28,...") once,
 * through the Tools tick hook (strong version overrides the weak stub) */
#include "woodland.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

void woodland_tools_tick(void)
{
    static bool done;
    const char *c = getenv("WG_CHEAT");
    if (done || !c || !sv.created)
        return;
    done = true;
    char buf[256], *tok, *sp = NULL;
    strncpy(buf, c, sizeof(buf) - 1); buf[sizeof(buf) - 1] = 0;
    for (tok = strtok_r(buf, ",", &sp); tok; tok = strtok_r(NULL, ",", &sp)) {
        char *eq = strchr(tok, '=');
        if (!eq) continue;
        *eq++ = 0;
        int v = atoi(eq);
        if (!strcmp(tok, "coins")) sv.coins = v;
        else if (!strcmp(tok, "coinstot")) sv.coins_total = v;
        else if (!strcmp(tok, "feeds")) sv.feeds = v;
        else if (!strcmp(tok, "washes")) sv.washes = v;
        else if (!strcmp(tok, "sleeps")) sv.sleeps = v;
        else if (!strcmp(tok, "plays")) sv.plays = v;
        else if (!strcmp(tok, "buys")) sv.buys = v;
        else if (!strcmp(tok, "songs")) sv.songs = v;
        else if (!strcmp(tok, "burrow")) sv.burrow = v;
        else if (!strcmp(tok, "tumble")) sv.tumble = v;
        else if (!strcmp(tok, "lines")) sv.lines = v;
        else if (!strcmp(tok, "best")) sv.best_score = v;
        else if (!strcmp(tok, "streak")) sv.best_streak = sv.streak = v;
        else if (!strcmp(tok, "egg")) { pet_add_egg(v); }
        else if (!strcmp(tok, "grow")) { pet_add_egg(v); sv.pets[sv.n_pets ? 0 : 0].used = 1; for (int i = 0; i < 8; i++) if (sv.pets[i].used && i != sv.active) sv.pets[i].age_min = 9000; }
        else if (!strcmp(tok, "species")) sv.look.species = v;
        else if (!strcmp(tok, "variant")) sv.look.variant = v;
        else if (!strcmp(tok, "age")) sv.age_min = v;
        else if (!strcmp(tok, "ach")) sv.ach = strtoul(eq, NULL, 0);
        else if (!strcmp(tok, "own")) { for (char *q = strtok(eq, ";"); q; q = strtok(NULL, ";")) own_set(atoi(q)); }
        else if (!strcmp(tok, "wear")) { for (char *q = strtok(eq, ";"); q; q = strtok(NULL, ";")) { int i = atoi(q); own_set(i); sv.look.worn[items[i].slot] = i + 1; } }
    }
}
