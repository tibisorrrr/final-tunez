#pragma once
#include "Common.h"

// Effect indices (the order of effectDefs() below must match)
enum FxIndex
{
    FX_HALF = 0, FX_STR, FX_TST, FX_REV, FX_STU,      // TIME
    FX_VOL, FX_PAN, FX_WID, FX_SCR, FX_WOB,           // MOTION
    FX_FLT, FX_PIT, FX_PHA, FX_FL,                    // TONE
    FX_VERB, FX_RVB, FX_DL, FX_GRN,                   // SPACE
    NUM_FX
};

static constexpr int MAX_PARAMS = 6;
static constexpr int NUM_MACROS = 4;

inline const char* macroName (int m)
{
    static const char* n[NUM_MACROS] = { "TIME", "MOTION", "TONE", "SPACE" };
    return n[m];
}
inline const char* macroId (int m)
{
    static const char* n[NUM_MACROS] = { "time", "motion", "tone", "space" };
    return n[m];
}
inline const char* macroCaption (int m)
{
    static const char* n[NUM_MACROS] = { "halftime / stretch / tape stop", "volume / pan / wobble", "filter / pitch / phase", "reverb / delay / clouds" };
    return n[m];
}

struct EffectDef
{
    const char* name;
    int macro;      // which of the 4 big knobs drives this effect
    int numParams;  // params[0] is always the effect's Amount
    int chanceIdx;  // index of a "chance" parameter, or -1
};

inline const std::vector<EffectDef>& effectDefs()
{
    static const std::vector<EffectDef> d = {
        { "HALFTIME", 0, 3, 2 }, { "STRETCH", 0, 3, -1 }, { "TAPE STOP", 0, 3, 2 }, { "REVERSE", 0, 2, -1 }, { "STUTTER", 0, 3, 2 },
        { "VOLUME", 1, 3, -1 }, { "PAN", 1, 3, -1 }, { "WIDTH", 1, 3, -1 }, { "SCRAMBLE", 1, 3, -1 }, { "WOBBLE", 1, 3, -1 },
        { "FILTER", 2, 6, -1 }, { "PITCH", 2, 3, -1 }, { "PHASER", 2, 4, -1 }, { "FLANGER", 2, 4, -1 },
        { "REVERB", 3, 3, -1 }, { "REV VERB", 3, 3, -1 }, { "DELAY", 3, 3, -1 }, { "GRANULAR", 3, 4, -1 },
    };
    return d;
}

// One complete "sound". Randomize builds a new one each click. The 4 macro knobs then scale it.
struct Preset
{
    float sens[NUM_FX][NUM_MACROS] {};  // how strongly each macro drives each effect's amount
    float base[NUM_FX][MAX_PARAMS] {};  // static settings of each effect
    float mod[NUM_FX][MAX_PARAMS] {};   // how much the effect's own macro also moves its settings
    int order[NUM_FX] {};               // processing order
    float curve[3][16] {};              // random smooth shapes: 0 volume, 1 filter, 2 pan
    int recipe = -1;
};

// Curated effect combinations. Randomize builds around one of these ~60% of the time.
struct Recipe
{
    const char* name;
    std::vector<int> fx;
};

inline const std::vector<Recipe>& recipes()
{
    static const std::vector<Recipe> r = {
        { "Dreamy", { FX_STR, FX_RVB, FX_PHA, FX_VERB } },
        { "Glitch Lab", { FX_STU, FX_SCR, FX_TST, FX_DL } },
        { "Outer Space", { FX_GRN, FX_PIT, FX_VERB, FX_DL } },
        { "Seasick", { FX_WOB, FX_FLT, FX_PAN, FX_DL } },
        { "Backwards Day", { FX_REV, FX_RVB, FX_DL, FX_VOL } },
        { "Tape Meltdown", { FX_TST, FX_WOB, FX_HALF } },
        { "Swirly", { FX_PHA, FX_FL, FX_PAN, FX_GRN } },
        { "Time Warp", { FX_STR, FX_SCR, FX_PIT, FX_HALF } },
        { "Pump and Float", { FX_VOL, FX_VERB, FX_WID, FX_FLT } },
        { "Chop Shop", { FX_VOL, FX_STU, FX_FLT, FX_PAN } },
        { "Half Speed Hug", { FX_HALF, FX_RVB, FX_WID, FX_FLT } },
    };
    return r;
}
