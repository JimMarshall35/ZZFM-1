#ifndef ZZFXSYNTH_H
#define ZZFXSYNTH_H
#include "IntTypes.h"
//#include <stdlib.h>
#include "ZzFX.h"

struct ZZFXSound;

/*
    the number of editable voice slots
*/
#define ZZ_NUM_VOICES 4

void ZZ_Init(u8* memory, size_t size);

void ZZ_Render(int32_t *lr, uint32_t n, uint32_t master_q12);

void ZZ_Note(float frequency, int voice);

void ZZ_Sample(int sampleNum);

enum ZZFXSoundField
{
    ZZFX_RANDOMNESS,
    ZZFX_ATTACK,
    ZZFX_SUSTAIN,
    ZZFX_RELEASE,
    ZZFX_SHAPE_CURVE,
    ZZFX_SLIDE,
    ZZFX_DELTA_SLIDE,
    ZZFX_PITCH_JUMP,
    ZZFX_PITCH_JUMP_TIME,
    ZZFX_REPEAT_TIME,
    ZZFX_NOISE,
    ZZFX_MODULATION,
    ZZFX_BIT_CRUSH,
    ZZFX_DELAY,
    ZZFX_SUSTAIN_VOLUME,
    ZZFX_DECAY,
    ZZFX_TREMOLO,
    ZZFX_FILTER,
    ZZFX_FIELD_COUNT,
};

float ZZ_GetSoundFieldIncrement(enum ZZFXSoundField field);

void ZZ_SetSoundFieldIncrement(enum ZZFXSoundField field, float v);

void ZZ_IncrementSoundField(enum ZZFXSoundField field, int voice, i32 inc);

void ZZ_SetSoundField(enum ZZFXSoundField field, int voice, float val);

float ZZ_GetSoundField(enum ZZFXSoundField field, int voice);

void ZZ_SetWaveform(enum Waveform waveform, int voice);

void ZZ_KnobIncrement(int knobNum, int incr, int voice);

void ZZ_IncrementKnobMapping(int knobNum, int incr);

void ZZ_IncrementWaveformKnob(int incr, int voice);

enum ZZFXSoundField ZZ_GetKnobMappedField(int knobNum);

const char* ZZ_GetSoundFieldName(enum ZZFXSoundField field);

const char* ZZ_GetCurrentWaveShapeName(int voice);

#define ZZ_LONGEST_SOUND_FIELD_NAME "Pitch Jump T"


#endif
