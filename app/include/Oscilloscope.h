#ifndef OSCILLOSCOPE_H
#define OSCILLOSCOPE_H
/*
    Code to provide a renderable oscilloscope buffer
    from a digital audio signal
*/

#include "IntTypes.h"
#define OSCILLOSCOPE_VIEW_WIDTH 240
#define OSCILLOSCOPE_VIEW_HEIGHT 100

#define OSC_ONE_VIEW_NUM_SAMPLES 1024

#define OSC_CAPTURE_BUCKET_SIZE (OSC_ONE_VIEW_NUM_SAMPLES / OSCILLOSCOPE_VIEW_WIDTH)

#define OSC_NUM_AUDIO_CHANNELS 2

struct OscMinAndMaxSamples
{
    i32 min[OSC_NUM_AUDIO_CHANNELS];
    i32 max[OSC_NUM_AUDIO_CHANNELS];
};

struct OscRenderableVerticalLine
{
    i32 lineYStart[OSC_NUM_AUDIO_CHANNELS];
    i32 lineYEnd[OSC_NUM_AUDIO_CHANNELS];
};

struct OscRenderableBuffer
{
    union
    {
        struct OscMinAndMaxSamples minAndMaxSamples[OSCILLOSCOPE_VIEW_WIDTH];
        struct OscRenderableVerticalLine lines[OSCILLOSCOPE_VIEW_WIDTH];
    }data;
    bool bRendered;
    bool bProcessed;
};

/// @brief Capture a sample for each channel
/// @param s a pointer to OSC_NUM_AUDIO_CHANNELS samples
void Osc_Capture(i32* s);

/// @brief May return NULL.
struct OscRenderableBuffer* Osc_GetBuffer();

/// @brief populates pBuf->data.lines and sets pBuf->bProcessed = true, if pBuf->bProcessed == false, else does nothing
/// @param pBuf 
void Osc_ConvertToScreenLines(struct OscRenderableBuffer* pBuf);

/// @brief Signal that you've finished rendering this buffer
/// @param pBuffer 
void Osc_MarkBufferRead(struct OscRenderableBuffer* pBuffer);

void Osc_Init();

bool Osc_BufferAvailable();

#endif