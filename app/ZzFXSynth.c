/*
    ZZFXSynth.c

    A layer that implements a synth using the zzfx dsp code.
    It hard codes the signature of the fm1-base render function and a 24bit 
    integer sample type but other than that is platform agnostic.

    - Call ZZ_Render in your fm1-base derivered app's app_render
    - Call ZZ_IncrementSoundField to change the sound fields from knob input, change the increment
        value with ZZ_SetSoundFieldIncrement
    - Call ZZ_Play to play a note
*/
#include "ZzfxSynth.h"
#include <stdbool.h>
//#include <string.h>
#include "ZzFX.h"
#include "Pool.h"
#include "plat.h"
#include "IntTypes.h"
#include "Oscilloscope.h"
#include "ZzSampler.h"
#include "Samples.h"
#include "lib.h"

#define SAMPLE_RATE 44100


enum NoteType
{
    NoteTypeSynth,
    NoteTypeSample
};

typedef struct Note
{
    enum NoteType type;
    union 
    {
        struct ZzfxNoteState synth;
        struct ZzPlayingSampleState sample;
    }data;
    
    
    struct Note* pNext;
    struct Note* pPrev;
}Note;

#define NUM_MAPPABLE_KNOBS 4

typedef struct KnobMappings
{
    enum ZZFXSoundField knobFields[NUM_MAPPABLE_KNOBS];
}KnobMappings;

static KnobMappings gKnobMappings = {
    .knobFields = {
        ZZFX_ATTACK,
        ZZFX_DECAY,
        ZZFX_SUSTAIN,
        ZZFX_RELEASE
    }
};
//{1.0,0.05,465.09,0.06,0.101,0.131,1,1.0,-3.5690709399999987,187.63897320000004,416.984,0.058,0.071,0.0,0.0,0.136,0.2,0.509,0.157,0.496,0.0}

static float gSoundFieldIncrementVals[] = 
{
    0.05f,// ZZFX_RANDOMNESS,
    0.05f,// ZZFX_ATTACK,
    0.05f,// ZZFX_SUSTAIN,
    0.05f,// ZZFX_RELEASE,
    1.00f,// ZZFX_SHAPE_CURVE,
    0.50f,// ZZFX_SLIDE,
    10.0f,// ZZFX_DELTA_SLIDE,
    10.0f,// ZZFX_PITCH_JUMP,
    0.02f,// ZZFX_PITCH_JUMP_TIME,
    0.02f,// ZZFX_REPEAT_TIME,
    0.02f,// ZZFX_NOISE,
    0.10f,// ZZFX_MODULATION,
    0.02f,// ZZFX_BIT_CRUSH,
    0.05f,// ZZFX_DELAY,
    0.05f,// ZZFX_SUSTAIN_VOLUME,
    0.05f,// ZZFX_DECAY,
    0.05f,// ZZFX_TREMOLO,
    100.0f// ZZFX_FILTER,
};

//static struct ZZFXSound gCurrentSound = {1.0,0.05,220.0,0.0,1.0,1.0,0,1.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,1.0,0.0,0.0,0.0};

static struct ZZFXSound gVoices[ZZ_NUM_VOICES] = 
{
    {1.0,0.05,220.0,0.0,1.0,1.0,0,1.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,1.0,0.0,0.0,0.0},
    {1.0,0.05,220.0,0.0,1.0,1.0,0,1.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,1.0,0.0,0.0,0.0},
    {1.0,0.05,220.0,0.0,1.0,1.0,0,1.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,1.0,0.0,0.0,0.0},
    {1.0,0.05,220.0,0.0,1.0,1.0,0,1.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,0.0,1.0,0.0,0.0,0.0},
};

static ObjectPool gNotePool;

static Note* gNoteListHead = NULL;
static Note* gNoteListTail = NULL;


void ZZ_Init(u8* memory, size_t size)
{
    size_t num_notes = size / sizeof(Note);
    PoolInit(&gNotePool, memory, sizeof(Note), num_notes);
    Osc_Init();
}

static inline int32_t ToS24(float x)
{
    x *= 8388607.0f;
    x = x > 8388607.0f ? 8388607.0f : (x < -8388608.0f ? -8388608.0f : x);
    return (int32_t)x;
}

static void FreeNote(Note* pNote)
{
    if(pNote->pPrev)
    {
        pNote->pPrev->pNext = pNote->pNext;
    }
    if(pNote->pNext)
    {
        pNote->pNext->pPrev = pNote->pPrev;
    }
    if(gNoteListHead == pNote)
    {
        gNoteListHead = pNote->pNext;
    }
    if(gNoteListTail == pNote)
    {
        gNoteListTail = pNote->pPrev;
    }
    PoolFree(&gNotePool, pNote);
}

void ZZ_Render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    float buf1[512];
    float buf2[512];
    memset(buf1, 0, 512 * sizeof(float));
    memset(buf2, 0, 512 * sizeof(float));
    Note* pNote = gNoteListHead;
    float gain = (float)master_q12 / 4096.0f;
    while(pNote)
    {
        switch(pNote->type)
        {
        case NoteTypeSample:
            if(!pNote->data.sample.bFinished)
            {
                ZzSample_Play(buf1, n, SAMPLE_RATE, &pNote->data.sample);
            }
            break;
        case NoteTypeSynth:
            if(!pNote->data.synth.bFinished)
            {
                ZzFX_Play(buf1, n, SAMPLE_RATE, &pNote->data.synth);
            }
            break;
        }
        
        for(int i = 0; i < n; i++)
        {
            buf2[i] += buf1[i] * gain;
        }

        memset(buf1, 0, 512 * sizeof(float));
        pNote = pNote->pNext;
    }
    for(int i = 0; i < n; i++)
    {
        i32 s = ToS24(buf2[i]);
        lr[i * 2] = s;
        lr[i * 2 + 1] = s;
        Osc_Capture(&lr[i*2]);
    }
    /*
        free notes that have finished playing
    */
    pNote = gNoteListHead;
    while(pNote)
    {
        Note* next = pNote->pNext;
        switch (pNote->type)
        {
        case NoteTypeSample:
            if(pNote->data.sample.bFinished)
            {
                FreeNote(pNote);
            }
            break;
        case NoteTypeSynth:
            if(pNote->data.synth.bFinished)
            {
                FreeNote(pNote);
            }
            break;
        }
        pNote = next;
    }
}

void ZZ_Note(float frequency, int voice)
{    
    gVoices[voice].frequency = frequency;
    gVoices[voice].randomness = 0.0f;
    struct ZzfxNoteState state = Zzfx_InitializeNoteState(
        SAMPLE_RATE,
        &gVoices[voice]
    );
    u32 lock = plat_lock();
    struct Note* pNote = PoolAlloc(&gNotePool);
    
    memcpy(&pNote->data.synth, &state, sizeof(struct ZzfxNoteState));
    pNote->type = NoteTypeSynth;
    pNote->pNext = NULL;
    pNote->pPrev = NULL;
    if(gNoteListTail)
    {
        gNoteListTail->pNext = pNote;
        pNote->pPrev = gNoteListTail;
        gNoteListTail = pNote;
    }
    else
    {
        gNoteListHead = pNote;
        gNoteListTail = pNote;
    }
    plat_unlock(lock);
}

enum ZzSampleDataType SampleDataTypeFromNumBytes(int num)
{
    switch(num)
    {
    case 1: return SampleTypeU8;
    case 2: return SampleTypeI16;
    case 3: return SampleTypeI24;
    case 4: return SampleTypeI32;
    }
    return SampleTypeI16;
}

void ZZ_Sample(int sampleNum)
{
    //gSampleDatas[sampleNum]
    struct ZzPlayingSampleState state = ZzSample_InitSampleStateForPlayback(
        gSampleDatas[sampleNum].pData,
        SampleDataTypeFromNumBytes(gSampleDatas[sampleNum].bytesPerSample),
        gSampleDatas[sampleNum].sampleRate,
        gSampleDatas[sampleNum].numSamples
    );
    u32 lock = plat_lock();
    struct Note* pNote = PoolAlloc(&gNotePool);
    
    memcpy(&pNote->data.sample, &state, sizeof(struct ZzPlayingSampleState));
    pNote->type = NoteTypeSample;
    pNote->pNext = NULL;
    pNote->pPrev = NULL;
    if(gNoteListTail)
    {
        gNoteListTail->pNext = pNote;
        pNote->pPrev = gNoteListTail;
        gNoteListTail = pNote;
    }
    else
    {
        gNoteListHead = pNote;
        gNoteListTail = pNote;
    }
    plat_unlock(lock);
}

float ZZ_GetSoundFieldIncrement(enum ZZFXSoundField field)
{
    return gSoundFieldIncrementVals[(int)field];
}

void ZZ_SetSoundFieldIncrement(enum ZZFXSoundField field, float v)
{
    gSoundFieldIncrementVals[(int)field] = v;
}

void ZZ_IncrementSoundField(enum ZZFXSoundField field, int voice, i32 inc)
{
    float incr = ZZ_GetSoundFieldIncrement(field);
    float v = ZZ_GetSoundField(field, voice);
    ZZ_SetSoundField(
        field,
        voice,
        v + (float)inc * incr
    );
}

float ZZ_GetSoundField(enum ZZFXSoundField field, int voice)
{
    switch (field)
    {
    case ZZFX_RANDOMNESS:      return gVoices[voice].randomness;
    case ZZFX_ATTACK:          return gVoices[voice].attack;
    case ZZFX_SUSTAIN:         return gVoices[voice].sustain;
    case ZZFX_RELEASE:         return gVoices[voice].release;
    case ZZFX_SHAPE_CURVE:     return gVoices[voice].shapeCurve;
    case ZZFX_SLIDE:           return gVoices[voice].slide;
    case ZZFX_DELTA_SLIDE:     return gVoices[voice].deltaSlide;
    case ZZFX_PITCH_JUMP:      return gVoices[voice].pitchJump;
    case ZZFX_PITCH_JUMP_TIME: return gVoices[voice].pitchJumpTime;
    case ZZFX_REPEAT_TIME:     return gVoices[voice].repeatTime;
    case ZZFX_NOISE:           return gVoices[voice].noise;
    case ZZFX_MODULATION:      return gVoices[voice].modulation;
    case ZZFX_BIT_CRUSH:       return gVoices[voice].bitCrush;
    case ZZFX_DELAY:           return gVoices[voice].delay;
    case ZZFX_SUSTAIN_VOLUME:  return gVoices[voice].sustainVolume;
    case ZZFX_DECAY:           return gVoices[voice].decay;
    case ZZFX_TREMOLO:         return gVoices[voice].tremolo;
    case ZZFX_FILTER:          return gVoices[voice].filter;
    default:                   return 0.0f;
    }
}

void ZZ_SetSoundField(enum ZZFXSoundField field, int voice, float val)
{
    switch (field)
    {
    case ZZFX_RANDOMNESS:      gVoices[voice].randomness     = val; break;
    case ZZFX_ATTACK:          gVoices[voice].attack         = val; break;
    case ZZFX_SUSTAIN:         gVoices[voice].sustain        = val; break;
    case ZZFX_RELEASE:         gVoices[voice].release        = val; break;
    case ZZFX_SHAPE_CURVE:     gVoices[voice].shapeCurve     = val; break;
    case ZZFX_SLIDE:           gVoices[voice].slide          = val; break;
    case ZZFX_DELTA_SLIDE:     gVoices[voice].deltaSlide     = val; break;
    case ZZFX_PITCH_JUMP:      gVoices[voice].pitchJump      = val; break;
    case ZZFX_PITCH_JUMP_TIME: gVoices[voice].pitchJumpTime  = val; break;
    case ZZFX_REPEAT_TIME:     gVoices[voice].repeatTime     = val; break;
    case ZZFX_NOISE:           gVoices[voice].noise          = val; break;
    case ZZFX_MODULATION:      gVoices[voice].modulation     = val; break;
    case ZZFX_BIT_CRUSH:       gVoices[voice].bitCrush       = val; break;
    case ZZFX_DELAY:           gVoices[voice].delay          = val; break;
    case ZZFX_SUSTAIN_VOLUME:  gVoices[voice].sustainVolume  = val; break;
    case ZZFX_DECAY:           gVoices[voice].decay          = val; break;
    case ZZFX_TREMOLO:         gVoices[voice].tremolo        = val; break;
    case ZZFX_FILTER:          gVoices[voice].filter         = val; break;
    default: break;
    }
}
void ZZ_SetWaveform(enum Waveform waveform, int voice)
{
    gVoices[voice].shape = waveform;
}

void ZZ_KnobIncrement(int knobNum, int incr, int voice)
{
    enum ZZFXSoundField f = gKnobMappings.knobFields[knobNum];
    ZZ_IncrementSoundField(f, voice, incr);
}

void ZZ_IncrementKnobMapping(int knobNum, int incr)
{
    int v = (int)gKnobMappings.knobFields[knobNum];
    v += incr;
    v = WrapIndex(v, ZZFX_FIELD_COUNT);
    gKnobMappings.knobFields[knobNum] = (enum ZZFXSoundField)v;
}

void ZZ_IncrementWaveformKnob(int incr, int voice)
{
    int v = (int)gVoices[voice].shape;
    v += incr;
    v = WrapIndex(v, (int)NumWaveforms);
    gVoices[voice].shape = (enum Waveform)v;
}

const char* ZZ_GetSoundFieldName(enum ZZFXSoundField field)
{
    switch (field)
    {
        case ZZFX_RANDOMNESS:       return "Randomness";
        case ZZFX_ATTACK:           return "Attack";
        case ZZFX_SUSTAIN:           return "Sustain";
        case ZZFX_RELEASE:           return "Release";
        case ZZFX_SHAPE_CURVE:      return "Shape Curve";
        case ZZFX_SLIDE:            return "Slide";
        case ZZFX_DELTA_SLIDE:      return "Delta Slide";
        case ZZFX_PITCH_JUMP:       return "Pitch Jump";
        case ZZFX_PITCH_JUMP_TIME:  return "Pitch Jump T";
        case ZZFX_REPEAT_TIME:      return "Repeat T";
        case ZZFX_NOISE:            return "Noise";
        case ZZFX_MODULATION:       return "Modulation";
        case ZZFX_BIT_CRUSH:        return "Bit Crush";
        case ZZFX_DELAY:            return "Delay";
        case ZZFX_SUSTAIN_VOLUME:   return "Sustain Vol";
        case ZZFX_DECAY:            return "Decay";
        case ZZFX_TREMOLO:          return "Tremolo";
        case ZZFX_FILTER:           return "Filter";
        default:                    return "Unknown";
    }
}

enum ZZFXSoundField ZZ_GetKnobMappedField(int knobNum)
{
    return gKnobMappings.knobFields[knobNum];
}

const char* ZZ_GetCurrentWaveShapeName(int voice)
{
    switch(gVoices[voice].shape)
    {
    case Sine:
        return "SIN";
    case Triangle:
        return "TRI";
    case Saw:
        return "SAW";
    case Tan:
        return "TAN";
    case Noise:
        return "NSE";
    case Square:
        return "SQU";
    }
    return "ERR";
}
