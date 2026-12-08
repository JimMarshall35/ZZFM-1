#ifndef ZZAPP_H
#define ZZAPP_H
#include "IntTypes.h"

enum AppMode
{
    EditFx,
    Sequencer,
};

struct UI;
typedef struct settings_t settings_t;

void ZZ_Update(struct UI* pUI, settings_t* pSet);
void ZZ_Input(struct UI* pUI, u32 keys, u32 btn, settings_t* pSet);
void ZZ_Draw(struct UI* pUI, settings_t* pSet);
void ZZ_1MsTick(struct UI* pUI, settings_t* pSet);

#endif