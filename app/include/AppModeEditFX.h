#ifndef APPMODEEDITFX_H
#define APPMODEEDITFX_H

typedef struct settings_t settings_t;
enum AppMode;

enum AppMode EditFX_Update(struct UI* pUI, settings_t* pSet);

enum AppMode EditFX_Input(struct UI* pUI, u32 keys, u32 btn, settings_t* pSet);

void EditFX_Draw(struct UI* pUI, settings_t* pSet);

void EditFX_1MsTick(struct UI* pUI, settings_t* pSet);

#endif