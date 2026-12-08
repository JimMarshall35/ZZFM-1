#ifndef APPMODESEQUENCER_H
#define APPMODESEQUENCER_H
#include "IntTypes.h"

typedef struct settings_t settings_t;
enum AppMode;

enum AppMode Sequencer_Update(struct UI* pUI, settings_t* pSet);

enum AppMode Sequencer_Input(struct UI* pUI, u32 keys, u32 btn, settings_t* pSet);

void Sequencer_Draw(struct UI* pUI, settings_t* pSet);

void Sequencer_1MsTick(struct UI* pUI, settings_t* pSet);

#endif