#include "Oscilloscope.h"
#define PLATFORM FM1_BASE
#if PLATFORM == FM1_BASE
#include "plat.h"
#endif

#ifndef NULL
#define NULL (0)
#endif

#if PLATFORM == FM1_BASE
#define LOCK uint32_t l = plat_lock();
#define UNLOCK plat_unlock(l); 
#endif


#define INT24_MAX   8388607      /* 0x7FFFFF */
#define INT24_MIN  (-8388608)    /* -0x800000 */

#define HYSTERISIS_LO (0.05)
#define HYSTERISIS_HI (0.05)

struct HysterisisSignalTrigger
{
    bool bArmed;
};

static bool UpdateHysterisisTrigger(struct HysterisisSignalTrigger* pTrigger, i32 signalVal)
{
    bool bTriggered = false;
    if(pTrigger->bArmed && signalVal > ((float)INT24_MAX * HYSTERISIS_HI))
    {
        // fire
        bTriggered = true;
        // disarm
        pTrigger->bArmed = false;
    }
    else if(signalVal < ((float)INT24_MIN * HYSTERISIS_LO))
    {
        pTrigger->bArmed = true;
    }
    return bTriggered;
}

static struct OscRenderableBuffer gBuffer = {
    .bRendered = true,
    .bProcessed = false
};

bool gBufferAvailable = false;

static i32 gWriteIndex = 0;
static bool gCapturing = false;
struct HysterisisSignalTrigger gTrigger = {
    .bArmed = false
};

static struct {
    i32 onSample;
    struct OscMinAndMaxSamples minAndMax;
} gCurrentBucket;

static void ResetCurrentBucket()
{
    gCurrentBucket.onSample = 0;
    gCurrentBucket.minAndMax.max[0] = INT24_MIN;
    gCurrentBucket.minAndMax.max[1] = INT24_MIN;
    gCurrentBucket.minAndMax.min[0] = INT24_MAX;
    gCurrentBucket.minAndMax.min[1] = INT24_MAX;
}

void Osc_Capture(i32* pChannels)
{
    if(!gBuffer.bRendered)
    {
        /*
            don't write to buffer until its finished being
            rendered by the main task
        */
        return;
    }
    gBufferAvailable = false;

    if (!gCapturing)
    {
        gCapturing = UpdateHysterisisTrigger(&gTrigger, pChannels[0]);
        if(!gCapturing)
        {
            return;
        }
    }

    /*
        update the current buckets min and max sample values.
    */
    for(int i=0; i < OSC_NUM_AUDIO_CHANNELS; i++)
    {
        i32 s = pChannels[i];
        if(s < gCurrentBucket.minAndMax.min[i])
        {
            gCurrentBucket.minAndMax.min[i] = s;
        }
        if(s > gCurrentBucket.minAndMax.max[i])
        {
            gCurrentBucket.minAndMax.max[i] = s;
        }
    }
    /*
        update the bucket captured count leading to 
        a line being written into gBuffers[gWritingBuffer] when
        the bucket has been updated OSC_CAPTURE_BUCKET_SIZE times.

        when OSCILLOSCOPE_VIEW_WIDTH lines have been written
        gAvailableBuffer is

    */
    if(++gCurrentBucket.onSample >= OSC_CAPTURE_BUCKET_SIZE)
    {
        gBuffer.data.minAndMaxSamples[gWriteIndex++] = gCurrentBucket.minAndMax;
        ResetCurrentBucket();
        if(gWriteIndex >= OSCILLOSCOPE_VIEW_WIDTH)
        {
            gBuffer.bRendered = false;
            gBufferAvailable = true;
            gWriteIndex = 0;
            gCapturing = false;
        }
    }
}

struct OscRenderableBuffer* Osc_GetBuffer()
{
    LOCK
    struct OscRenderableBuffer* p = gBufferAvailable ? &gBuffer : NULL;
    UNLOCK
    return p;
}

void Osc_ConvertToScreenLines(struct OscRenderableBuffer* pBuf)
{
    if(pBuf->bProcessed)
    {
        return;
    }
    for(int i=0; i<OSCILLOSCOPE_VIEW_WIDTH; i++)
    {
        for(int j=0; j<OSC_NUM_AUDIO_CHANNELS; j++)
        {
            i32 min = pBuf->data.minAndMaxSamples[i].min[j];
            i32 max = pBuf->data.minAndMaxSamples[i].max[j];

            if(min < 0)
            {
                float f = (float)min / (float)INT24_MIN;
                const int halfViewHeight = (OSCILLOSCOPE_VIEW_HEIGHT / 2);
                pBuf->data.lines[i].lineYStart[j] = halfViewHeight + (i32)((float)halfViewHeight * f);
            }
            else
            {
                float f = (float)min / (float)INT24_MAX;
                const int halfViewHeight = (OSCILLOSCOPE_VIEW_HEIGHT / 2);
                pBuf->data.lines[i].lineYStart[j] = halfViewHeight - (i32)((float)halfViewHeight * f);
            }

            if(max < 0)
            {
                float f = (float)max / (float)INT24_MIN;
                const int halfViewHeight = (OSCILLOSCOPE_VIEW_HEIGHT / 2);
                pBuf->data.lines[i].lineYEnd[j] = halfViewHeight + (i32)((float)halfViewHeight * f);
            }
            else
            {
                float f = (float)max / (float)INT24_MAX;
                const int halfViewHeight = (OSCILLOSCOPE_VIEW_HEIGHT / 2);
                pBuf->data.lines[i].lineYEnd[j] = halfViewHeight - (i32)((float)halfViewHeight * f);
            }
        }
    }
    pBuf->bProcessed = true;
}

void Osc_MarkBufferRead(struct OscRenderableBuffer* pBuffer)
{
    LOCK
    pBuffer->bRendered = true;
    pBuffer->bProcessed = false;
    gBufferAvailable = false;
    UNLOCK
}

void Osc_Init()
{
    ResetCurrentBucket();
}

bool Osc_BufferAvailable()
{
    return gBufferAvailable;
}