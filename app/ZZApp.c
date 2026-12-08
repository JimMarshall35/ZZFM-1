#include "ZZApp.h"
#include "app.h"
#include "AppModeEditFX.h"
#include "AppModeSequencer.h"

static enum AppMode gAppMode = EditFx;

void ZZ_Update(struct UI* pUI, settings_t* pSet)
{
    switch(gAppMode)
    {
    case EditFx:
        gAppMode = EditFX_Update(pUI, pSet);
        break;
    case Sequencer:
        gAppMode = Sequencer_Update(pUI, pSet);
        break;
    }
}

void ZZ_Input(struct UI* pUI, u32 keys, u32 btn, settings_t* pSet)
{
    switch(gAppMode)
    {
    case EditFx:
        gAppMode = EditFX_Input(pUI, keys, btn, pSet);
        break;
    case Sequencer:
        gAppMode = Sequencer_Input(pUI, keys, btn, pSet);
        break;
    }
}

void ZZ_Draw(struct UI* pUI, settings_t* pSet)
{
    switch(gAppMode)
    {
    case EditFx:
        EditFX_Draw(pUI, pSet);
        break;
    case Sequencer:
        Sequencer_Draw(pUI, pSet);
        break;
    }
}

void ZZ_1MsTick(struct UI* pUI, settings_t* pSet)
{
    switch(gAppMode)
    {
    case EditFx:
        EditFX_1MsTick(pUI, pSet);
        break;
    case Sequencer:
        Sequencer_1MsTick(pUI, pSet);
        break;
    }
}

