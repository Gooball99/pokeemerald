#ifndef GUARD_POKEMON_PREVIEW_MENU_H
#define GUARD_POKEMON_PREVIEW_MENU_H

extern bool8 (*gMenuCallback)(void);

enum
{
    LAND_MON,
    SURF_MON,
    FISH_MON,
    ROCK_MON,
};

void Task_ShowPokemonPreviewMenu(u8 taskId);
void ShowPokemonPreviewMenu(void);
void HidePokemonPreviewMenu(bool8 playAudio);
void SpriteCB_BlackenSprite(struct Sprite *sprite);
bool8 IsPokemonPreviewMenuOpen(void);

#endif // GUARD_POKEMON_PREVIEW_MENU_H
