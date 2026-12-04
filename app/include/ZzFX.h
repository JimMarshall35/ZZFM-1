/**
    @file Network.h
    @brief a port of https://github.com/KilledByAPixel/ZzFX - far from perfect
    
*/

#ifndef ZZFX_H
#define ZZFX_H

#ifdef __cplusplus
extern "C" {
#endif
#include <stdbool.h>

enum Waveform
{
    Sine,
    Triangle,
    Saw,
    Tan,
    Noise,
    Square,
    NumWaveforms
};

/// @brief A struct whos members match the arguments used by ZzFX
struct ZZFXSound
{
    float volume;
    float randomness;
    float frequency;
    float attack;
    float sustain;
    float release;
    enum Waveform shape;
    float shapeCurve;
    float slide;
    float deltaSlide;
    float pitchJump;
    float pitchJumpTime;
    float repeatTime;
    float noise;
    float modulation;
    float bitCrush;
    float delay;
    float sustainVolume;
    float decay;
    float tremolo;
    float filter;
};

struct ZzfxFilter
{
    float quality;
    float w;
    float cos_w;
    float alpha;
    float a0;
    float a1;
    float a2;
    float b0;
    float b1;
    float b2;
    float x1;
    float x2;
    float y1;
    float y2;
};

/*
    A note that is currently playing
*/
struct ZzfxNoteState
{
    bool bFinished;
    int onSample;
    float t;
    float f;
    float s;
    int crush;
    float modOffset;
    int jump;
    int repeat;
    float frequency;
    float startFrequency;
    float startSlide;
    float slide;
    float attack;
    float decay;
    float sustain;
    float release;
    float delay;
    float deltaSlide;
    float modulation;
    float pitchJump;
    int pitchJumpTime;
    int repeatTime;
    float volume;
    int length;

    struct ZzfxFilter filter;
    struct ZZFXSound sound;
};


void ZzFX_Play(float* buffer, int numSamples, float sampleRate, struct ZzfxNoteState* state);

struct ZzfxNoteState Zzfx_InitializeNoteState(float sampleRate, struct ZZFXSound* inSfx);

#ifdef __cplusplus
}
#endif

#endif