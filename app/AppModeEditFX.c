#include "AppModeEditFX.h"
#include "app.h"
#include "IntTypes.h"
#include "plat.h"
#include "Oscilloscope.h"
#include "ZzfxSynth.h"
#include "ZZApp.h"
#include "lib.h"
#include "ZZAppCommon.h"
#include "lib.h"

static int gLastIncrementedKnob = 0;
static int gVoice = 0;

static int UI_BlitZZFXState(int startY)
{
    cv_begin(240, 240, C_BLACK);
    const char* waveformName = ZZ_GetCurrentWaveShapeName(gVoice);
    int shapeTextW = text_w(&FONT_B, waveformName);
    const int topMarginY = 5;
    const int leftMarginX = 5;
    const int rightMarginX = 5;
    int32_t longestFieldW = text_w(&FONT_B, ZZ_LONGEST_SOUND_FIELD_NAME);
    int marginAfterFieldName = 10;
    int x = leftMarginX;
    int y = startY + topMarginY;

    /* waveform name in top right corner */
    cv_text(
        240 - shapeTextW - rightMarginX,
        topMarginY,
        &FONT_B,
        waveformName,
        C_HI
    );

    char buf[16];
    int_text(gVoice, buf);
    int voicetextW = text_w(&FONT_B, "Voice: ");
    int numW = text_w(&FONT_B, buf);
    cv_text(240 - voicetextW - numW- rightMarginX, y + FONT_B.h, &FONT_B, "Voice: ", C_DIM);
    cv_text(240 - numW- rightMarginX, y + FONT_B.h, &FONT_B, buf, C_DIM);

    /* the value of each knob */
    for(int i=0; i<4; i++)
    {
        char buf[16];
        enum ZZFXSoundField f = ZZ_GetKnobMappedField(i);
        float val = ZZ_GetSoundField(f, gVoice);
        FloatToString(buf, val);
        const char* name = ZZ_GetSoundFieldName(f);
        cv_text(x, y, &FONT_B, name, gLastIncrementedKnob == i ? C_HI : C_DIM);
        cv_text(x + longestFieldW + marginAfterFieldName, y, &FONT_B, buf, C_DIM);
        
        y += FONT_B.h;
    }

    cv_blit(0, startY);
    return topMarginY + (FONT_B.h * 4);
}

enum AppMode EditFX_Update(struct UI* pUI, settings_t* pSet)
{
    for (int i = 0; i < NE; i++)                 /* an encoder's light goes out */
    {
        if(pUI->turns[i] != pUI->last_frame_turns[i])
        {
            int incr = pUI->turns[i] - pUI->last_frame_turns[i];
            if(i > EN_PRESET)
            {
                /*
                    Change the value of a parameter
                */
                int synthKnobIndex = i - EN_K1;
                ZZ_KnobIncrement(synthKnobIndex, incr, gVoice);
                gLastIncrementedKnob = synthKnobIndex;
                pUI->redraw = 1;
            }
            else if(i == EN_SELECT)
            {
                /* 
                    Change the mapping of the last incremented knob
                */
                ZZ_IncrementKnobMapping(gLastIncrementedKnob, incr);
                pUI->redraw = 1;
            }
            else if(i == EN_PRESET)
            {
                /*
                    Change the waveform
                */
                ZZ_IncrementWaveformKnob(incr, gVoice);
                pUI->redraw = 1;
            }
            else if(i == EN_ALGO)
            {
                gVoice += incr;
                gVoice = WrapIndex(gVoice, ZZ_NUM_VOICES);
                pUI->redraw = 1;
            }
        }
    }
    if(Osc_BufferAvailable())
    {
        pUI->redraw = 1;
    }
    return EditFx;
}

enum AppMode EditFX_Input(struct UI* pUI, u32 keys, u32 btn, settings_t* pSet)
{
    for (int k = 0; k < NKEYS; k++)
    {
        uint32_t bit = 1u << k, v;
        int32_t note = 53 + (int32_t)k + 12 * pSet->octave;
        if ((keys & bit) && !(pUI->keys & bit))
        {
            float freq = 440.0f * fm_exp2f((float)(note - 69) / 12.0f);
            ZZ_Note(freq, gVoice);
        }
    }

    for (int k = 0; k < NB; k++)  /* a button pressed: its name, and what it does here */
    {
        uint32_t bit = 1u << k;
        if (!(btn & bit) || (pUI->btn & bit))
            continue;
        if (k == B_SEQ)
        {
            pUI->redraw = 1;
            return Sequencer;
        }
    }
    plat_leds(btn | (set_dirty ? 1u << B_SAVE : 0u), keys);
    return EditFx;
}

void EditFX_Draw(struct UI* pUI, settings_t* pSet)
{
    int onY = UI_BlitZZFXState(0);
    onY = UI_DrawOscilloscope(69);
}

void EditFX_1MsTick(struct UI* pUI, settings_t* pSet)
{
    
}
