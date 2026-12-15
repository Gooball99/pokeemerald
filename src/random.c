#include "global.h"
#include "random.h"
#include "constants/flags.h"
#include "constants/species.h"
#include "event_data.h"
#include "new_game.h"

EWRAM_DATA static u8 sUnknown = 0;
EWRAM_DATA static u32 sRandCount = 0;

// IWRAM common
COMMON_DATA u32 gRngValue = 0;
COMMON_DATA u32 gRng2Value = 0;

static bool8 isValidPokemon(u16 species);

u16 Random(void)
{
    gRngValue = ISO_RANDOMIZE1(gRngValue);
    sRandCount++;
    return gRngValue >> 16;
}

void SeedRng(u16 seed)
{
    gRngValue = seed;
    sUnknown = 0;
}

void SeedRng2(u16 seed)
{
    gRng2Value = seed;
}

u16 Random2(void)
{
    gRng2Value = ISO_RANDOMIZE1(gRng2Value);
    return gRng2Value >> 16;
}

// Randomization factor to be applied across the board
u32 GetRandomizerSeed()
{
    // Trainer id is a 32 bit, where the first 16 is secret and second 16 is visible
    u32 seed = GetTrainerId(gSaveBlock2Ptr->playerTrainerId);
    DebugPrintfLevel(MGBA_LOG_DEBUG, "Randomizer Flag: %d", FlagGet(FLAG_RANDOMIZER));

    if(FlagGet(FLAG_RANDOMIZER))
    {
        if (seed == 0) seed = 1; // In the unreal situation that your seed is 0 (trainer and secret is just 0), make it 1 so randomization is applied.
        return seed;
    }
    else return 0;
}

u16 GetRandomizedSpecies(u16 species)
{
    u32 seed = GetRandomizerSeed();
    u16 newSpecies = species;
    u16 locationModifier = abs(gSaveBlock1Ptr->location.mapGroup) + abs(gSaveBlock1Ptr->location.mapNum);
    u8 randomizationAttempts = 0;
    // Don't randomize if our seed is set to 0 (inactive) 
    if (seed == 0) return species;
    if (species == SPECIES_NONE) return species;

    // Randomization function is simple.
    // Take the pokemon, multiply it by the seed.
    // Add the location modifier multiplied by the seed/2
    // Should get some obscene number. Take that and modulo by the available species, then check if valid
    // If the mon is invalid, try again
    // If we fail to generate a valid pokemon 5 times, it's freaking bulbasaur at that point I don't care.

    while(randomizationAttempts < 5)
    {
        newSpecies = ((newSpecies * seed) + (locationModifier * (seed/2))) % NUM_SPECIES;
        if (isValidPokemon(newSpecies)) return newSpecies;
        randomizationAttempts++;
    }
    return SPECIES_BULBASAUR;
}

// Make sure the pokemon we propose is actually y'know, valid.
static bool8 isValidPokemon(u16 species)
{
    if (species == SPECIES_NONE) return FALSE;
    if (species == SPECIES_EGG) return FALSE;
    if (species >= SPECIES_OLD_UNOWN_B && species <= SPECIES_OLD_UNOWN_Z) return FALSE;
    if (species > NUM_SPECIES) return FALSE; // This case should be unreachable, but it's just in case.
    return TRUE;
}