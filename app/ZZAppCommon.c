#include "ZZAppCommon.h"
#include "Oscilloscope.h"
#include "plat.h"

int UI_DrawOscilloscope(i32 startY)
{
    struct OscRenderableBuffer* pBuf = Osc_GetBuffer();
    if(pBuf && !pBuf->bRendered)
    {
        Osc_ConvertToScreenLines(pBuf);
        int x = 0;
        int y = startY;
        cv_begin(240, 240, C_BLACK);
        for(int i = 0; i < OSCILLOSCOPE_VIEW_WIDTH; i++)
        {
            cv_line(
                x, pBuf->data.lines[i].lineYStart[0] + startY,
                x, pBuf->data.lines[i].lineYEnd[0] + startY,
                RGB(0, 200, 72)
            );
            x++;
        }
        cv_blit(0, startY);
        Osc_MarkBufferRead(pBuf);
    }
    else if(!pBuf)
    {
        cv_begin(240, 240, C_BLACK);
        cv_line(
            0, startY + OSCILLOSCOPE_VIEW_HEIGHT / 2,
            OSCILLOSCOPE_VIEW_WIDTH, startY + OSCILLOSCOPE_VIEW_HEIGHT / 2,
            RGB(0, 200, 72)
        );
        cv_blit(0, startY);
    }
    return startY + OSCILLOSCOPE_VIEW_HEIGHT;
}