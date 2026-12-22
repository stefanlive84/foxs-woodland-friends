/* Woodland Isle: the island-only wearables, shared by the pet game (core) and the
 * fwf_isle plugin so both agree on ids, names and rules. Include with the macro
 * you need: ISLE_LIST(X) calls X(id, slot, name, rarity, biomes, when, hint).
 *   slot   0 outfit 1 neck 2 head 3 face 4 held (same numbers as the game's SL_*)
 *   rarity 1 rare, 2 legendary
 *   when   0 any time, 1 night only, 2 day only
 * The pet game stores island item n as wearable (ISLE_FIRST + n). */
#ifndef ISLE_ITEMS_H
#define ISLE_ITEMS_H

#define ISLE_N 16
#define ISLE_FIRST 49             /* index of the first island wearable in the game's item table */
#define ISLE_MAX_PETS 8

enum { B_MEADOW = 1, B_WATER = 2, B_FOREST = 4, B_HILLS = 8, B_BEACH = 16, B_CAVE = 32 };

#define ISLE_LIST(X) \
    X(0,  2, "Crystal tiara",      2, B_CAVE | B_HILLS,       0, "Deep in caves, very rare") \
    X(1,  0, "Mossy cape",         1, B_FOREST,               0, "Found in deep forest") \
    X(2,  1, "Acorn pendant",      2, B_FOREST,               0, "Forest treasure, very rare") \
    X(3,  1, "Rainbow scarf",      1, B_MEADOW,               2, "Found in meadows by day") \
    X(4,  2, "Starlight bow",      1, 63,                     1, "Found at night") \
    X(5,  2, "Mushroom cap",       1, B_FOREST,               0, "Found in the forest") \
    X(6,  1, "Shell necklace",     1, B_BEACH,                0, "Found on the beach") \
    X(7,  4, "Firefly lantern",    1, B_MEADOW | B_FOREST,    1, "Found in woods at night") \
    X(8,  2, "River-stone crown",  1, B_WATER,                0, "Found near water") \
    X(9,  0, "Autumn leaf cloak",  1, B_FOREST,               2, "Found in forest by day") \
    X(10, 3, "Moon glasses",       1, B_WATER,                1, "Found near water at night") \
    X(11, 3, "Sea glass goggles",  1, B_BEACH,                2, "Found on the beach by day") \
    X(12, 4, "Crystal staff",      1, B_CAVE,                 0, "Found in caves") \
    X(13, 2, "Hilltop wreath",     1, B_HILLS,                0, "Found on the hills") \
    X(14, 0, "Dragonfly wings",    2, B_WATER,                2, "Over water by day, very rare") \
    X(15, 0, "Aurora cape",        2, 63,                     1, "At night, very rare")

/* species order: fox hedgehog owl rabbit deer squirrel badger frog bear mouse */
#define ISLE_LIKES   { B_MEADOW, B_MEADOW | B_FOREST, B_FOREST, B_HILLS, B_FOREST | B_MEADOW, B_FOREST, \
                       B_CAVE, B_WATER, B_FOREST | B_HILLS, B_MEADOW | B_CAVE }
#define ISLE_DISLIKES { B_WATER | B_CAVE, B_WATER, B_BEACH | B_WATER, B_CAVE | B_WATER, B_CAVE, \
                        B_BEACH | B_WATER | B_CAVE, B_BEACH | B_WATER, B_HILLS | B_CAVE, B_WATER, B_HILLS | B_WATER }

#endif
