#include "ZzSampler.h"
#define I16_TO_F (1.0f / 32768.0f)
#define I24_TO_F (1.0f / 8388608.0f)
#define I32_TO_F (1.0f / 2147483648.0f)

static inline u32 Fixed16_16_Whole(Fixed16_16 v)
{
    return v >> 16;
}

static inline float Fixed16_16_Fract(Fixed16_16 v)
{
    return (v & 0xffff) * (1.0f/65536.0f);
}


struct ZzPlayingSampleState ZzSample_InitSampleStateForPlayback(
    const void* pData,
    enum ZzSampleDataType dataType,
    u32 sampleRate,
    u32 totalSamples
)
{
    struct ZzPlayingSampleState r = {
        .bFinished = false,
        .dataType = dataType,
        .onSample = 0,
        .pSampleData = pData,
        .sampleRate = sampleRate,
        .totalSamples = totalSamples
    };
    return r;
}

void ZzSample_Play(float* buffer, int numSamples, float sampleRate, struct ZzPlayingSampleState* state)
{
    /*
        resample the sample (which is at a lower samplerate) to a higher one
    */
    uint32_t step = (uint32_t)(((uint64_t)state->sampleRate << 16) / sampleRate);
    for(int i = 0; i < numSamples; i++)
    {
        u32 j = Fixed16_16_Whole(state->onSample);
        float f = Fixed16_16_Fract(state->onSample);
        float out = 0.0f;
        switch (state->dataType)
        {
        case SampleTypeU8:
            {
                u8* pSrc = state->pSampleData;
                out = ((float)pSrc[j] + ((float)pSrc[j+1] - (float)pSrc[j]) * f);   // linear interpolation
                out = out - 128.0f;
                out /= 128.0f;
            }
            break;
        case SampleTypeI16:
            {
                i16* pSrc = state->pSampleData;
                out = ((float)pSrc[j] + ((float)pSrc[j+1] - (float)pSrc[j]) * f) * I16_TO_F;
            }
            break;
        case SampleTypeI24:
            {
                i32* pSrc = state->pSampleData;
                out = ((float)pSrc[j] + ((float)pSrc[j+1] - (float)pSrc[j]) * f) * I24_TO_F;
            }
            break;
        case SampleTypeI32:
            {
                i32* pSrc = state->pSampleData;
                out = ((float)pSrc[j] + ((float)pSrc[j+1] - (float)pSrc[j]) * f) * I32_TO_F;
            }
            break;
        }
        buffer[i] = out;
        state->onSample += step;
        if ((state->onSample >> 16) >= state->totalSamples - 1)
        {
            state->bFinished = true;
            return;
        }
    }
}
