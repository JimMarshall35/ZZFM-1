#include "AppModeSequencer.h"

#include "app.h"
#include "IntTypes.h"
#include "Samples.h"
#include "ZZApp.h"
#include <stdbool.h>
#include "ZzfxSynth.h"
#include "lib.h"
#include "ZZAppCommon.h"

#include "Oscilloscope.h"


/* ---- Defines --------------------------------------------------------------------- */

#define SEQUENCE_LENGTH 16
#define NUM_SEQUENCER_CHANNELS 20
#define NUM_WHITE_KEYS 16
#define STEP_INCREMENT 20
#define MAX_STEP_INTERVAL 1000
#define MIN_STEP_INTERVAL 20

/* ---- Types ----------------------------------------------------------------------- */

enum SequencerChannelType
{
    SCT_Sample,
    SCT_SynthNote,
};

struct SequenceItem
{
    bool bSet;
    float freq;
};


struct SequencerChannel
{
    enum SequencerChannelType type;
    union
    {
        struct
        {
            u32 sampleNum;
        }sample;
        
        struct
        {
            u32 synthVoiceNum;
        }synthNote;
        
    }data;
    struct SequenceItem sequence[SEQUENCE_LENGTH];
    char name[8];
};



/* ---- Globals --------------------------------------------------------------------- */

const static u32 gWhiteKeys[NUM_WHITE_KEYS] = PLAT_WHITE_KEYS;

static int gStepIntervalMS = 100;

static int gTimer = 0;

static int gCurrentSequenceIndex = 0;

static int gCurrentSelectedChannel = 0;

static bool gPaused = false;

static bool gAwaitingNote = false;

static int gAwaitingNoteForSequenceIndex = -1;

static float gLastNotePlayedAwaitingNote = 440.0f;

static struct SequencerChannel gChannels[NUM_SEQUENCER_CHANNELS] =
{
    {
        .type = SCT_Sample,
        .data.sample = BassDrum1_808,
        .name = "BD1"
    },
    {
        .type = SCT_Sample,
        .data.sample = CowBell1_808,
        .name = "CB1"
    },
    {
        .type = SCT_Sample,
        .data.sample = ClosedHat1_808,
        .name = "CH1"
    },
    {
        .type = SCT_Sample,
        .data.sample = Clave1_808,
        .name = "CL1"
    },
    {
        .type = SCT_Sample,
        .data.sample = Clap1_808,
        .name = "CP1"
    },
    {
        .type = SCT_Sample,
        .data.sample = Cymbal1_808,
        .name = "CY1"
    },
    {
        .type = SCT_Sample,
        .data.sample = HighConga1_808,
        .name = "HC1"
    },
    {
        .type = SCT_Sample,
        .data.sample = HighTom1_808,
        .name = "HT1"
    },
    {
        .type = SCT_Sample,
        .data.sample = LowConga1_808,
        .name = "LC1"
    },
    {
        .type = SCT_Sample,
        .data.sample = LowTom1_808,
        .name = "LT1"
    },
    {
        .type = SCT_Sample,
        .data.sample = Maraca1_808,
        .name = "MA1"
    },
    {
        .type = SCT_Sample,
        .data.sample = MidConga1_808,
        .name = "MC1"
    },
    {
        .type = SCT_Sample,
        .data.sample = MidTom1_808,
        .name = "MT1"
    },
    {
        .type = SCT_Sample,
        .data.sample = OpenHat1_808,
        .name = "OH1"
    },
    {
        .type = SCT_Sample,
        .data.sample = RimShot1_808,
        .name = "RS1"
    },
    {
        .type = SCT_Sample,
        .data.sample = SnareDrum1_808,
        .name = "SD1"
    },
    {
        .type = SCT_SynthNote,
        .data.synthNote.synthVoiceNum = 0,
        .name = "V1"
    },
    {
        .type = SCT_SynthNote,
        .data.synthNote.synthVoiceNum = 1,
        .name = "V2"
    },
    {
        .type = SCT_SynthNote,
        .data.synthNote.synthVoiceNum = 2,
        .name = "V3"
    },
    {
        .type = SCT_SynthNote,
        .data.synthNote.synthVoiceNum = 3,
        .name = "V4"
    }
};




/* ---- Private Helpers ------------------------------------------------------------- */

static void StepSequencer()
{
    if(++gCurrentSequenceIndex >= SEQUENCE_LENGTH)
    {
        gCurrentSequenceIndex = 0;
    }
    
    
    for(int i=0; i < NUM_SEQUENCER_CHANNELS; i++)
    {
        if(gChannels[i].sequence[gCurrentSequenceIndex].bSet)
        {
            switch (gChannels[i].type)
            {
            case SCT_Sample:
                ZZ_Sample(gChannels[i].data.sample.sampleNum);
                break;
            case SCT_SynthNote:
                ZZ_Note(gChannels[i].sequence[gCurrentSequenceIndex].freq, gChannels[i].data.synthNote.synthVoiceNum);
                break;
            }
        }
    }
}

static void IncrementCurrentSelectedChannel(int incr)
{
    gCurrentSelectedChannel += incr;
    gCurrentSelectedChannel = WrapIndex(gCurrentSelectedChannel, NUM_SEQUENCER_CHANNELS);
}

static void IncrementTempo(int incr)
{
    gStepIntervalMS += incr * STEP_INCREMENT;
    if(gStepIntervalMS < MIN_STEP_INTERVAL)
    {
        gStepIntervalMS = MIN_STEP_INTERVAL;
    }
    if(gStepIntervalMS > MAX_STEP_INTERVAL)
    {
        gStepIntervalMS = MAX_STEP_INTERVAL;
    }
}

static void ToggleSequence(int sequenceIndex)
{
    if(gChannels[gCurrentSelectedChannel].type == SCT_SynthNote && 
        gChannels[gCurrentSelectedChannel].sequence[sequenceIndex].bSet == false)
    {
        gAwaitingNote = true;
        gAwaitingNoteForSequenceIndex = sequenceIndex;
        return;
    }
    
    gChannels[gCurrentSelectedChannel].sequence[sequenceIndex].bSet = 
        gChannels[gCurrentSelectedChannel].sequence[sequenceIndex].bSet ? false : true; 
}

static u32 GetSequenceKeys()
{
    struct SequencerChannel* pChan = &gChannels[gCurrentSelectedChannel];
    u32 r = 0;
    for(int i = 0; i < SEQUENCE_LENGTH; i++)
    {
        int asWhiteKey = gWhiteKeys[i];
        if (pChan->sequence[i].bSet)
            r |= 1 << asWhiteKey;
    }
    return r;
}


/* ---- Public API ------------------------------------------------------------------ */

enum AppMode Sequencer_Update(struct UI* pUI, settings_t* pSet)
{
    if(!gAwaitingNote)
    {
        for (int i = 0; i < NE; i++)                 /* an encoder's light goes out */
        {
            if(pUI->turns[i] != pUI->last_frame_turns[i])
            {
                int incr = pUI->turns[i] - pUI->last_frame_turns[i];
                if(i == EN_SELECT)
                {
                    IncrementCurrentSelectedChannel(incr);
                    pUI->redraw = 1;
                }
                else if(i == EN_K1)
                {
                    IncrementTempo(incr);
                    pUI->redraw = 1;
                }
            }
        }
    }
    
    if(Osc_BufferAvailable())
    {
        pUI->redraw = 1;
    }
    return Sequencer;
}

enum AppMode InputNotAwaitingNote(struct UI* pUI, u32 keys, u32 btn, settings_t* pSet)
{
    for (int i = 0; i < NUM_WHITE_KEYS; i++)
    {
        int k = gWhiteKeys[i];
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(pUI->keys & bit))
        {
            ToggleSequence(i);
        }
    }
    if(gAwaitingNote)
    {
        pUI->redraw;
    }

    for (int k = 0; k < NB; k++)  /* a button pressed: its name, and what it does here */
    {
        uint32_t bit = 1u << k;
        if (!(btn & bit) || (pUI->btn & bit))
            continue;
        if (k == B_SEQ)
        {
            pUI->redraw = 1;
            return EditFx;
        }
        if(k == B_PLAY)
        {
            gPaused = gPaused ? false : true;
        }
    }
    return Sequencer;
}

enum AppMode InputAwaitingNote(struct UI* pUI, u32 keys, u32 btn, settings_t* pSet)
{
    for (int i = 0; i < NUM_WHITE_KEYS; i++)
    {
        int k = gWhiteKeys[i];
        uint32_t bit = 1u << k;
        int32_t note = 53 + (int32_t)k + 12 * pSet->octave;
        if ((keys & bit) && !(pUI->keys & bit))
        {
            gLastNotePlayedAwaitingNote = 440.0f * fm_exp2f((float)(note - 69) / 12.0f);
            ZZ_Note(gLastNotePlayedAwaitingNote, gChannels[gCurrentSelectedChannel].data.synthNote.synthVoiceNum);
        }
    }

    for (int k = 0; k < NB; k++)  /* a button pressed: its name, and what it does here */
    {
        uint32_t bit = 1u << k;
        if (!(btn & bit) || (pUI->btn & bit))
            continue;
        if(k == B_SEL)
        {
            // apply the note
            gChannels[gCurrentSelectedChannel].sequence[gAwaitingNoteForSequenceIndex].bSet = true;
            gChannels[gCurrentSelectedChannel].sequence[gAwaitingNoteForSequenceIndex].freq = gLastNotePlayedAwaitingNote;
            gAwaitingNote = false;
        }
    }
    return Sequencer;
}

enum AppMode Sequencer_Input(struct UI* pUI, u32 keys, u32 btn, settings_t* pSet)
{
    /*
        toggle sequence
    */
    if (gAwaitingNote)
    {
        enum AppMode r = InputAwaitingNote(pUI, keys, btn, pSet);
        if(r != Sequencer)
        {
            return r;
        }
    }
    else
    {
        enum AppMode r = InputNotAwaitingNote(pUI, keys, btn, pSet);
        if(r != Sequencer)
        {
            return r;
        }
        /*
            light LEDs like a 606
        */
        u32 stepKey = 1 << gWhiteKeys[gCurrentSequenceIndex];
        u32 sequenceKeys = GetSequenceKeys();
        plat_leds(btn, stepKey | sequenceKeys);
    }
    return Sequencer;
}

static void DrawNotAwaitingNote(struct UI* pUI, settings_t* pSet)
{
    char buf[32];
    //pUI->
    cv_begin(240, 240, C_BLACK);
    int shapeTextW = text_w(&FONT_B, gChannels[gCurrentSelectedChannel].name);
    cv_text(5, 5, &FONT_B, gChannels[gCurrentSelectedChannel].name, C_HI);
    int_text(gStepIntervalMS, buf);
    cv_text(5, 5 + FONT_B.h, &FONT_B, buf, C_HI);

    cv_blit(0,0);
    int onY = UI_DrawOscilloscope(69);
}

static void DrawAwaitingNote(struct UI* pUI, settings_t* pSet)
{
    char buf[32];
    FloatToString(buf, gLastNotePlayedAwaitingNote);
    cv_begin(240, 69, C_BLACK);
    cv_text(5, 5, &FONT_B, "Press SEL to select this note:", C_HI);
    cv_text(5, 5 + FONT_B.h, &FONT_B, buf, C_HI);
    cv_blit(0,0);
    int onY = UI_DrawOscilloscope(69);
}

void Sequencer_Draw(struct UI* pUI, settings_t* pSet)
{
    if(gAwaitingNote)
    {
        DrawAwaitingNote(pUI, pSet);
    }
    else
    {
        DrawNotAwaitingNote(pUI, pSet);
    }
}

void Sequencer_1MsTick(struct UI* pUI, settings_t* pSet)
{
    if(++gTimer >= gStepIntervalMS)
    {
        StepSequencer();
        gTimer = 0;
    }
}
