#ifndef ZZSAMPLER_H
#define ZZSAMPLER_H
#include "IntTypes.h"

/*
    a fixed point number 16 bits each for whole
    and fractional parts
*/
typedef u32 Fixed16_16;

enum ZzSampleDataType
{
    SampleTypeU8,
    SampleTypeI16,
    SampleTypeI24,
    SampleTypeI32
};

struct ZzPlayingSampleState
{
    Fixed16_16 onSample;

    void* pSampleData;

    enum ZzSampleDataType dataType;

    u32 sampleRate;

    u32 totalSamples;

    bool bFinished;
};

struct ZzPlayingSampleState ZzSample_InitSampleStateForPlayback(
    const void* pData,
    enum ZzSampleDataType dataType,
    u32 sampleRate,
    u32 totalSamples
);

void ZzSample_Play(float* buffer, int numSamples, float sampleRate, struct ZzPlayingSampleState* state);


#endif
