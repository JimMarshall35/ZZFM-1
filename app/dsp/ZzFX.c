#include "ZzFX.h"

#include <stdlib.h>
#include <float.h>

#include <string.h>

#include "stdio.h"
#include "IntTypes.h"
#include "fastmath.h"

#define PI 3.14159265358979323846f
#define PI2 (2.0f * PI)

#define MAX(x, y) (((x) > (y)) ? (x) : (y))
#define MIN(x, y) (((x) < (y)) ? (x) : (y))


static inline float signf(float v) { return v < 0 ? -1.0f : 1.0f; }

static uint32_t rng_state = 0x2F6E2B1u;          /* any non-zero seed */

static inline uint32_t rng_u32(void)
{
    uint32_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return rng_state = x;
}

static inline float RandFloat01(void)               /* [0, 1) */
{
    return (float)(rng_u32() >> 8) * (1.0f / 16777216.0f);
}

/*

*/
int SafeMod(int a, int b)
{
    if(b == 0)
    {
        return 0;
    }
    return a % b;
}

static struct ZzfxFilter GetFilter(struct ZZFXSound* sfx, float sampleRate)
{
    float quality = 2.0f;
    float w = PI2 * fm_fabsf(sfx->filter) * 2.0f / sampleRate;
    float cos_w = fm_cosf(w);
    float alpha = fm_sinf(w) / 2.0f / quality;
    float a0 = 1.0f + alpha;
    float a1 = -2.0f * cos_w / a0;
    float a2 = (1.0f - alpha) / a0;
    float b0 = (1.0f + signf(sfx->filter) * cos_w) / 2.0f / a0;
    float b1 = -(signf(sfx->filter) + cos_w) / a0;
    float b2 = b0;
    float x1 = 0.0f, x2 = 0.0f, y1 = 0.0f, y2 = 0.0f;
    struct ZzfxFilter f =
    {
        .quality = quality,
        .w = w,
        .cos_w = cos_w,
        .alpha = alpha,
        .a0 = a0,
        .a1 = a1,
        .a2 = a2,
        .b0 = b0,
        .b1 = b1,
        .b2 = b2,
        .x1 = x1,
        .x2 = x2,
        .y1 = y1,
        .y2 = y2
    };
    return f;
}

static inline float fm_wrap1f(float x) { return x - (float)(int32_t)x; }

/* x mod y with a precomputed inv_y = 1.0f / y (compute it once outside the loop).
 * Approximate: rounding in x * inv_y can leave the result a hair outside [0, y), and
 * |x * inv_y| must stay below 2^31. Fine for wrapping LFO or oscillator phase. */
static inline float fm_wrapf(float x, float y, float inv_y)
{
    return x - (float)(int32_t)(x * inv_y) * y;
}

static float fm_roundf(float num) {
    if (num >= 0.0f)
        return (int)(num + 0.5f);
    else
        return (int)(num - 0.5f);
}

void ZzFX_Play(float* buffer, int numSamples, float sampleRate, struct ZzfxNoteState* state) 
{
    float minS = FLT_MAX;
    float maxS = FLT_MIN;

    int i = 0;

    for (; state->onSample < state->length; state->onSample++) 
    {
        // Bit crush
        if (!(SafeMod(++state->crush , (int)(state->sound.bitCrush * 100)))) 
        {
            // waveform generation
            switch(state->sound.shape)
            {
            case Sine:
                state->s = fm_sinf(state->t);
                break;
            case Triangle:
                state->s = 1.0f - 4.0f * fm_fabsf(fm_roundf(state->t/PI2) - state->t/PI2); 
                break;
            case Saw:
                state->s = fm_wrapf(
                            fm_wrapf(2.0f * state->t / PI2, 2.0f, 0.5f) + 2.0f,
                            2.0f, 0.5f
                        );
                break;
            case Tan:
                state->s = fm_maxf(fm_minf(fm_tanf(state->t),1.0f),-1.0f);
                break;
            case Noise:
                state->s = fm_sinf(state->t*state->t*state->t);
                break;
            case Square:
                state->s = fm_wrap1f(state->t/PI2) < state->sound.shapeCurve/2.0f ? 1.0f : -1.0f;
                break;
            }


            // tremolo
            if (state->repeatTime)
                state->s *= 1.0f - state->sound.tremolo + state->sound.tremolo * fm_sinf(PI2 * state->onSample / state->repeatTime);

            // shape curve
            //if (state->sound.shape <= 4) s = signf(s) * fm_powf(fm_fabsf(s), state->sound.shapeCurve);

            // envelope
            if (state->onSample < state->attack) 
            {
                state->s *= (float)state->onSample / state->attack;
            }
            else if (state->onSample < state->attack + state->decay)
            {
                state->s *= 1.0f - (((float)state->onSample - state->attack) / state->decay) * (1.0f - state->sound.sustainVolume);
            }
            else if (state->onSample < state->attack + state->decay + state->sustain)
            {
                state->s *= state->sound.sustainVolume;
            }
            else if (state->onSample < state->length - state->delay)
            {
                state->s *= (state->length -state->onSample - state->delay) / state->release * state->sound.sustainVolume;
            }
            else
            {
                state->s = 0.0f;
            }

            // delay
            /*
            

                s = delay ? s/2 + (delay > i ? 0 :           // delay
                    (i<length-delay? 1 : (length-i)/delay) * // release delay 
                    b[i-delay|0]/2/volume) : s;              // sample delay
            */
            if (state->delay > 0)
            {
                
                int dIndex = state->onSample - (int)state->delay;
                if (dIndex >= 0)
                {
                    state->s = state->s / 2.0f + buffer[dIndex] / 2.0f;
                }
                else
                {
                    state->s = state->s / 2.0f;
                }
            }
            // s = delay ? s/2.0f + (delay > i ? 0 : 
            //         (i < length - delay ? 1 : (length-1) / delay) * 
            //         (buffer[i-(int)delay] / 2.0) / sfx->volume) : s;

            // filter
            if (state->sound.filter != 0)
            {
                state->filter.y1 = state->s;
                state->s = state->filter.b2*state->filter.x2 + 
                    state->filter.b1*state->filter.x1 + 
                    state->filter.b0*state->s - state->filter.a2*state->filter.y2 - state->filter.a1*state->filter.y1;
                state->filter.x2 = state->filter.x1; state->filter.x1 = state->filter.y1;
                state->filter.y2 = state->filter.y1;
            }
        }

        // frequency + modulation + noise
        state->f = (state->frequency += state->slide += state->deltaSlide)
                * fm_cosf(state->modulation * state->modOffset++);
        float nz = (state->sound.noise != 0.0f)
                ? state->f * state->sound.noise * (RandFloat01() * 2.0f - 1.0f)
                : 0.0f;
        state->t += state->f + nz;
        
        // pitch jump
        if (state->jump && (++state->jump > state->pitchJumpTime))
        {
            state->frequency += state->pitchJump;
            state->startFrequency += state->pitchJump;
            state->jump = 0;
        }

        // repeat
        if (state->repeatTime && !(++state->repeat % state->repeatTime))
        {
            state->frequency = state->startFrequency;
            state->slide = state->startSlide;
            if (!state->jump) 
                state->jump = 1;
        }

        if(state->s * state->volume > maxS)
        {
            maxS = state->s * state->volume;
        }
        if(state->s * state->volume < minS)
        {
            minS = state->s * state->volume;
        }

        // write sample
        buffer[i] = state->s * state->volume;
        i++;
        if(i >= numSamples)
        {
            state->onSample++;
            return;
        }
    }
    state->bFinished = true;
}


struct ZzfxNoteState Zzfx_InitializeNoteState(float sampleRate, struct ZZFXSound* inSfx)
{
    struct ZzfxNoteState state = {
        .bFinished = false,
        .onSample = 0,
    };

    memcpy(&state.sound, inSfx, sizeof(struct ZZFXSound));
    struct ZZFXSound* sfx = &state.sound;
    state.startSlide = sfx->slide * 500.0f * PI2 / (sampleRate * sampleRate);
    state.startFrequency = sfx->frequency * 
        (1.0f + sfx->randomness * 2.0f * (RandFloat01() - sfx->randomness))
        * PI2 / sampleRate;
    
    state.slide = state.startSlide;
    state.frequency = state.startFrequency;
    state.modOffset = 0.0f;
    state.repeat = 0;
    state.crush = 0;
    state.jump = 1;
    state.bFinished = false;
    
    state.t = 0.0f;
    state.s = 0.0f;

    // biquad filter coefficients
    state.filter = GetFilter(sfx, sampleRate);

    // envelope scaling
    float minAttack = 9.0f;
    state.attack = sfx->attack * sampleRate;
    if (state.attack <= 0)
    {
        state.attack = minAttack;
    }
    state.decay = sfx->decay * sampleRate;
    state.sustain = sfx->sustain * sampleRate;
    state.release = sfx->release * sampleRate;
    state.delay = sfx->delay * sampleRate;
    state.deltaSlide = sfx->deltaSlide * 500.0f * PI2 / (sampleRate * sampleRate * sampleRate);
    state.modulation = sfx->modulation * PI2 / sampleRate;
    state.pitchJump = sfx->pitchJump * PI2 / sampleRate;
    state.pitchJumpTime = (int)(sfx->pitchJumpTime * sampleRate);
    state.repeatTime = (int)(sfx->repeatTime * sampleRate);
    state.volume = sfx->volume;
    state.onSample = 0;

    state.length = (int)(state.attack + state.decay + state.sustain + state.release + state.delay);

    return state;
}