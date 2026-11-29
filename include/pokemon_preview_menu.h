#ifndef GUARD_POKEMON_PREVIEW_MENU_H
#define GUARD_POKEMON_PREVIEW_MENU_H

extern bool8 (*gMenuCallback)(void);

void Task_ShowPokemonPreviewMenu(u8 taskId);
void ShowPokemonPreviewMenu(void);
void HidePokemonPreviewMenu(void);
bool8 IsPokemonPreviewMenuOpen(void);

#endif // GUARD_POKEMON_PREVIEW_MENU_H
