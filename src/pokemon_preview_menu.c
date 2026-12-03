#include "global.h"
#include "menu.h"
#include "new_game.h"
#include "option_menu.h"
#include "overworld.h"
#include "palette.h"
#include "party_menu.h"
#include "pokedex.h"
#include "pokenav.h"
#include "safari_zone.h"
#include "save.h"
#include "scanline_effect.h"
#include "script.h"
#include "sound.h"
#include "pokemon_preview_menu.h"
#include "wild_encounter.h"
#include "pokemon_icon.h"
#include "strings.h"
#include "string_util.h"
#include "task.h"
#include "text.h"
#include "text_window.h"
#include "trainer_card.h"
#include "window.h"
#include "union_room.h"
#include "constants/battle_frontier.h"
#include "constants/rgb.h"
#include "constants/songs.h"

#define MAX_NUM_SPRITES (NUM_LAND_MONS_ENCOUNTER_SLOTS + NUM_WATER_MONS_ENCOUNTER_SLOTS + NUM_FISHING_MONS_ENCOUNTER_SLOTS + NUM_ROCK_SMASH_MONS_ENCOUNTER_SLOTS)
#define HEADER_NONE 0xFFFF

EWRAM_DATA bool8 sPokemonPreviewMenuOpen = 0;
EWRAM_DATA s16 sPokemonActiveSprites[MAX_NUM_SPRITES] = {0};
EWRAM_DATA u16 sDrawnPokemon[MAX_NUM_SPRITES] = {0};

// Util private functions
static void CreatePokemonPreviewMenuTask(TaskFunc followupFunc);
static void HidePokemonPreviewMenuWindow(void);
static void PokemonPreviewMenuTask(u8 taskId);
static void ErasePokemonIcons(void);
static bool32 InitPokemonPreviewMenuStep(void);
static u8 GetWildMonHeaderData(u16 *landMons, u16 *surfMons, u16 *fishMons, u16 *rockMons);
// Get mons, return number of unique encounters
static u8 GetWildMonData(u16 headerId, u16 *landMons, u8 monType);
// Draw mons, returns an index of where the next mon should be drawn
static void DrawWildMonData(u8 *drawIndex, u16 *mons, u8 numSlots);
static u8 FilterUniqueMonData(const struct WildPokemon *monsInfo, u16 *monArray, size_t arraySize);
static bool8 ArrayContainsMon(u16 *monArray, size_t size, u16 species);


// Create a task action to display the menu
// Not convinced this is necessary just yet
void Task_ShowPokemonPreviewMenu(u8 taskId)
{
    DestroyTask(taskId); // Clean out the task; causes a crash if we don't
    return;
}

// Public function to call to display the window
void ShowPokemonPreviewMenu(void)
{
    CreatePokemonPreviewMenuTask(Task_ShowPokemonPreviewMenu);
}

// Public function to call to hide the pokemon preview menu
void HidePokemonPreviewMenu(void)
{
    HidePokemonPreviewMenuWindow();
    RemovePokemonPreviewMenuWindow();
    ErasePokemonIcons();
    PlaySE(SE_PC_OFF);
    sPokemonPreviewMenuOpen = 0;
}

static void CreatePokemonPreviewMenuTask(TaskFunc followupFunc)
{
    u8 taskId;

    taskId = CreateTask(PokemonPreviewMenuTask, 0x50);
    SetTaskFuncWithFollowupFunc(taskId, PokemonPreviewMenuTask, followupFunc);
}

static void PokemonPreviewMenuTask(u8 taskId)
{
    if (InitPokemonPreviewMenuStep() == TRUE)
        SwitchTaskToFollowupFunc(taskId);
    DestroyTask(taskId);
}

// This is where I'll need to find all the route data and all that jazz
// And draw the window frame.
static bool32 InitPokemonPreviewMenuStep(void)
{
    u8 numPokemon = 0;
    u8 drawIndex = 0;

    //memset(sPokemonActiveSprites, -1, MAX_NUM_SPRITES); // This is causing a syntax error and I'm not sure why.

    // Possible amount of encounters
    // While this looks rather scary, you won't have to see so many different while actively playing
    u16 landMons[NUM_LAND_MONS_ENCOUNTER_SLOTS] = {0};
    u16 surfMons[NUM_WATER_MONS_ENCOUNTER_SLOTS] = {0};
    u16 fishMons[NUM_FISHING_MONS_ENCOUNTER_SLOTS] = {0};
    u16 rockMons[NUM_ROCK_SMASH_MONS_ENCOUNTER_SLOTS] = {0};

    numPokemon = GetWildMonHeaderData(landMons, surfMons, fishMons, rockMons);

    if(numPokemon == 0)
        return FALSE;

    DrawWildMonData(&drawIndex, landMons, NUM_LAND_MONS_ENCOUNTER_SLOTS);
    DrawWildMonData(&drawIndex, surfMons, NUM_WATER_MONS_ENCOUNTER_SLOTS);
    DrawWildMonData(&drawIndex, fishMons, NUM_FISHING_MONS_ENCOUNTER_SLOTS);
    DrawWildMonData(&drawIndex, rockMons, NUM_ROCK_SMASH_MONS_ENCOUNTER_SLOTS);

    LoadMessageBoxAndBorderGfx();
    FillWindowPixelBuffer(GetPokemonPreviewMenuWindowId(), PIXEL_FILL(1));
    DrawStdWindowFrame(AddPokemonPreviewMenuWindow(drawIndex), FALSE);
    CopyWindowToVram(GetPokemonPreviewMenuWindowId(), COPYWIN_FULL);
    PlaySE(SE_DEX_PAGE);
    sPokemonPreviewMenuOpen = 1;
    return TRUE;
}

// Determine how many unique encounters there are
static u8 GetWildMonHeaderData(u16 *landMons, u16 *surfMons, u16 *fishMons, u16 *rockMons)
{
    u8 monCount = 0;
    u16 headerId;
    headerId = GetCurrentMapWildMonHeaderId();

    if(headerId == HEADER_NONE)
        return 0;

    monCount = monCount + GetWildMonData(headerId, landMons, LAND_MON);
    monCount = monCount + GetWildMonData(headerId, surfMons, SURF_MON);
    monCount = monCount + GetWildMonData(headerId, fishMons, FISH_MON);
    monCount = monCount + GetWildMonData(headerId, rockMons, ROCK_MON);

    return monCount;
}

// Mon Data Function
static u8 GetWildMonData(u16 headerId, u16 *landMons, u8 monType)
{
    const struct WildPokemonInfo *monsInfo;
    // Determine which mon category we have
    switch (monType)
    {
        case LAND_MON:
            monsInfo = gWildMonHeaders[headerId].landMonsInfo;
            if (monsInfo == NULL)
                return 0;
            
            // Now we can actually check which pokemon are present
            return FilterUniqueMonData(monsInfo->wildPokemon, landMons, NUM_LAND_MONS_ENCOUNTER_SLOTS);
        case SURF_MON:
            monsInfo = gWildMonHeaders[headerId].waterMonsInfo;
            if (monsInfo == NULL)
                return 0;
            
            // Now we can actually check which pokemon are present
            return FilterUniqueMonData(monsInfo->wildPokemon, landMons, NUM_WATER_MONS_ENCOUNTER_SLOTS);
        case FISH_MON:
            monsInfo = gWildMonHeaders[headerId].fishingMonsInfo;
            if (monsInfo == NULL)
                return 0;
            
            // Now we can actually check which pokemon are present
            return FilterUniqueMonData(monsInfo->wildPokemon, landMons, NUM_FISHING_MONS_ENCOUNTER_SLOTS);
        case ROCK_MON:
            monsInfo = gWildMonHeaders[headerId].rockSmashMonsInfo;
            if (monsInfo == NULL)
                return 0;
            
            // Now we can actually check which pokemon are present
            return FilterUniqueMonData(monsInfo->wildPokemon, landMons, NUM_ROCK_SMASH_MONS_ENCOUNTER_SLOTS);
        default:
            return 0;
    }

}

// Takes the struct of wild mons
static u8 FilterUniqueMonData(const struct WildPokemon *monsInfo, u16 *monArray, size_t arraySize)
{
    u8 uniqueMonCount = 0;
    size_t i = 0;

    for (i = 0; i < arraySize; i++)
    {
        if(!ArrayContainsMon(monArray, arraySize, monsInfo[i].species))
        {
            DebugPrintfLevel(MGBA_LOG_DEBUG, "Found unique species: %d", monsInfo[i].species);
            monArray[uniqueMonCount] = monsInfo[i].species;
            uniqueMonCount++;
        }
    }

    return uniqueMonCount;
}

// My awesome and inefficient array checking device
static bool8 ArrayContainsMon(u16 *monArray, size_t size, u16 species)
{
    size_t i = 0;
    for (i = 0; i < size; i++)
    {
        if(monArray[i] == species)
            return 1;
    }
    return 0;
}

// Draw the pokemon functions
static void DrawWildMonData(u8 *drawIndex, u16 *mons, u8 numSlots)
{
    u8 i = 0;
    u8 spriteId = 0;
    
    for (i = 0; i < numSlots; i++)
    {
        if (mons[i] != SPECIES_NONE && !ArrayContainsMon(sDrawnPokemon, MAX_NUM_SPRITES, mons[i]))
        {
            LoadMonIconPalette(mons[i]);
            // If the pokemon is caught, don't withhold anything
            if(GetSetPokedexFlag(SpeciesToNationalPokedexNum(mons[i]), FLAG_GET_CAUGHT))
                spriteId = CreateMonIconNoPersonality(mons[i], SpriteCB_MonIcon, (20 * *drawIndex) + 17, 15, 4, FALSE);

            // If the pokemon is seen but not caught, show a silhouette
            else if (GetSetPokedexFlag(SpeciesToNationalPokedexNum(mons[i]), FLAG_GET_SEEN))
                spriteId = CreateMonIconNoPersonality(SPECIES_OLD_UNOWN_Z, SpriteCB_MonIcon, (20 * *drawIndex) + 17, 15, 4, FALSE);
            
            // If the pokemon has never been seen, display a question mark sprite
            else
                spriteId = CreateMonIconNoPersonality(SPECIES_OLD_UNOWN_Z, SpriteCB_MonIcon, (20 * *drawIndex) + 17, 15, 4, FALSE);
            gSprites[spriteId].oam.priority = 0;

            // Save loaded sprites so we know what needs to be destroyed later
            sPokemonActiveSprites[*drawIndex] = spriteId;
            sDrawnPokemon[*drawIndex] = mons[i];

            (*drawIndex)++;
            DebugPrintfLevel(MGBA_LOG_DEBUG, "Species to draw: %d at index %d\n", mons[i], *drawIndex);
        }
    }
}


// Lets us tell other functions to close this thing
bool8 IsPokemonPreviewMenuOpen(void)
{
    return sPokemonPreviewMenuOpen;
}

// Close the menu
static void HidePokemonPreviewMenuWindow(void)
{
    ClearStdWindowAndFrame(GetPokemonPreviewMenuWindowId(), TRUE);
}

// Iterate through all active sprites and delete them
static void ErasePokemonIcons(void)
{
    u8 i = 0;
    for (i = 0; i < MAX_NUM_SPRITES; i++)
    {
        // I really hope we are never sprite ID 0, that would be awkward!
        if(sPokemonActiveSprites[i] != 0)
        {
            FreeAndDestroyMonIconSprite(&gSprites[(u8)sPokemonActiveSprites[i]]);
            sPokemonActiveSprites[i] = 0;
            sDrawnPokemon[i] = 0;
        }
    }
    FreeMonIconPalettes();
}

