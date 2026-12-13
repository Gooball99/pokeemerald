#include "global.h"
#include "menu.h"
#include "new_game.h"
#include "option_menu.h"
#include "overworld.h"
#include "palette.h"
#include "party_menu.h"
#include "pokedex.h"
#include "map_name_popup.h"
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
static void GetPokemonIconXandY(u8 *x, u8 *y, u8 drawIndex);
static u8 FilterUniqueMonData(const struct WildPokemon *monsInfo, u16 *monArray, size_t arraySize);
static bool8 ArrayContainsMon(u16 *monArray, size_t size, u16 species);
static void PokemonIconToSilhouette(struct Sprite *sprite);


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
void HidePokemonPreviewMenu(bool8 playAudio)
{
    HidePokemonPreviewMenuWindow();
    RemovePokemonPreviewMenuWindow();
    ErasePokemonIcons();
    if (playAudio)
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

    HideMapNamePopUpWindow();

    DrawWildMonData(&drawIndex, landMons, NUM_LAND_MONS_ENCOUNTER_SLOTS);
    DrawWildMonData(&drawIndex, surfMons, NUM_WATER_MONS_ENCOUNTER_SLOTS);
    DrawWildMonData(&drawIndex, fishMons, NUM_FISHING_MONS_ENCOUNTER_SLOTS);
    DrawWildMonData(&drawIndex, rockMons, NUM_ROCK_SMASH_MONS_ENCOUNTER_SLOTS);

    LoadMessageBoxAndBorderGfx();
    DrawStdWindowFrame(AddPokemonPreviewMenuWindow(drawIndex), FALSE);
    // FillWindowPixelBuffer(GetPokemonPreviewMenuWindowId(), PIXEL_FILL(5));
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

// Function to draw the pokemon icon onto the menu
static void DrawWildMonData(u8 *drawIndex, u16 *mons, u8 numSlots)
{
    u8 i = 0;
    u8 spriteId = 0;

    u8 x = 0;
    u8 y = 0;
    
    for (i = 0; i < numSlots; i++)
    {
        // Determine X and Y coordinates for drawing the pokemon
        GetPokemonIconXandY(&x, &y, *drawIndex);
        if (mons[i] != SPECIES_NONE && !ArrayContainsMon(sDrawnPokemon, MAX_NUM_SPRITES, mons[i]))
        {
            SafeLoadMonIconPalette(mons[i]);
            // If the pokemon is caught, don't withhold anything
            if(GetSetPokedexFlag(SpeciesToNationalPokedexNum(mons[i]), FLAG_GET_CAUGHT))
                spriteId = CreateMonIconNoPersonality(mons[i], SpriteCB_MonIcon, x, y, 4, FALSE);

            // If the pokemon is seen but not caught, show a silhouette
            else if (GetSetPokedexFlag(SpeciesToNationalPokedexNum(mons[i]), FLAG_GET_SEEN))
            {
                spriteId = CreateMonIconNoPersonality(mons[i], SpriteCB_BlackenSprite, x, y, 4, FALSE);
                gSprites[spriteId].invisible = TRUE;
            }
            
            // If the pokemon has never been seen, display a question mark sprite
            else
                spriteId = CreateMonIconNoPersonality(SPECIES_OLD_UNOWN_Z, SpriteCB_MonIcon, x, y, 4, FALSE);
        
            gSprites[spriteId].oam.priority = 0;

            // Save loaded sprites so we know what needs to be destroyed later
            sPokemonActiveSprites[*drawIndex] = spriteId;
            sDrawnPokemon[*drawIndex] = mons[i];

            (*drawIndex)++;
        }
    }
}

// This doesn't need to be a function but I already made it so too late.
static void GetPokemonIconXandY(u8 *x, u8 *y, u8 drawIndex)
{
    // Define our default coordinates
    u8 defaultYCoordinate = 12;
    u8 defaultXCoordinate = 20;
    u8 iconWidth = 24;
    u8 iconHeight = 24;

    (*x) = ((drawIndex % MAX_POKEMON_PREVIEW_WIDTH) * iconWidth) + defaultXCoordinate; 
    (*y) = ((drawIndex / MAX_POKEMON_PREVIEW_WIDTH) * iconHeight) + defaultYCoordinate;

    //DebugPrintfLevel(MGBA_LOG_DEBUG, "X: %d, Y: %d\n", *x, *y);
}

// Replace all pixels in vram to nothing but black
// Since unseen pokemon are given the same palette as the player, we can safely use palette index 15 as our all black
static void PokemonIconToSilhouette(struct Sprite *sprite)
{
    u32 numBytes = 0;
    u16 *vramPtr = 0;
    size_t i = 0;

    // Set to trainer palette
    // Maybe it's always 0 lmao?
    sprite->oam.paletteNum = 0; //IndexOfSpritePaletteTag(OBJ_EVENT_PAL_TAG_BRENDAN);

    numBytes = 16 * TILE_SIZE_4BPP;
    vramPtr = (u16 *)(OBJ_VRAM0 + sprite->oam.tileNum * TILE_SIZE_4BPP);
    
    // Check each pixel to see if it is a nonzero (transparent) bit
    // Each pixel is a nibble (half a byte), yet consists of four nibbles
    // Since C only supports down to single bytes, we gotta do it like this and look at nibbles the dumb way
    for (i = 0; i < numBytes/2; i++)
    {
        u16 pixel = vramPtr[i];

        // Check our nibbles, then do bitwise operations. (& is checking if the value is a 0 or not. If it is, replace all nonzero values with F)
        // |= is bitwise for or equals so it will always take the value if nonzero
        // F is the palette index for player sprite black
        if (pixel & 0x000F) vramPtr[i] |= 0x000F;
        if (pixel & 0x00F0) vramPtr[i] |= 0x00F0;
        if (pixel & 0x0F00) vramPtr[i] |= 0x0F00;
        if (pixel & 0xF000) vramPtr[i] |= 0xF000;
    }
    sprite->invisible = FALSE;
}

void SpriteCB_BlackenSprite(struct Sprite *sprite)
{
    switch (sprite->data[0])
    {
        // We have to wait for the guy to be ready in VRAM, apparently
        case 0:
            sprite->data[0] = 1;
            break;
        case 1:
            PokemonIconToSilhouette(sprite);
            sprite->data[0] = 2;
            sprite->callback = SpriteCallbackDummy; // This tells the sprite it's done. Stops any updates that would clear the vram modifcations
            break;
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
