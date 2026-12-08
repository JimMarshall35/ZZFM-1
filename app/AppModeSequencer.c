#include "AppModeSequencer.h"

#include "app.h"
#include "IntTypes.h"
#include "ZZApp.h"


enum AppMode Sequencer_Update(struct UI* pUI, settings_t* pSet)
{
    return Sequencer;
}

enum AppMode Sequencer_Input(struct UI* pUI, u32 keys, u32 btn, settings_t* pSet)
{
    return Sequencer;
}

void Sequencer_Draw(struct UI* pUI, settings_t* pSet)
{
}

void Sequencer_1MsTick(struct UI* pUI, settings_t* pSet)
{
}
