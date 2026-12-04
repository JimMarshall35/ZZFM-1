/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal */
/* The template app: every control on the screen as it arrives, by the name the app knows it by (plat.h B_*, EN_*,
 * the keys), and a few of them doing something: the keys play a voice and go out over USB-MIDI (MIDI in plays it
 * too), OCT- / OCT+ set the octave, PRESET the wave, MASTER the volume, SAVE stores the settings; the keys are
 * played with velocity and pressure (lib/touch.h), shown on them. One of each thing the platform offers, kept short. Part of the unity build (device/unity.c, host/plat_host.c), after the platform:
 * gfx.c and announce.c are in scope. */
#include "fastmath.h"
#include <string.h>
#include "Pool.c"
#include "ZzFXSynth.c"

#define SET_MAGIC 0x54504C31u            /* "TPL1": the settings record; another magic loads defaults */
typedef struct {
    uint32_t magic;
    int8_t octave;                       /* -2 .. +2 */
    uint8_t wave;                        /* 0 sine, 1 triangle */
    uint8_t ble_off;                     /* Bluetooth switched off (REC held); 0, the default: on */
    uint8_t rsv[1];
} settings_t;
static settings_t set;
static uint8_t set_dirty;                /* changed since the last save: SAVE is lit */

int gLastIncrementedKnob = 0;
#define KiB 1024
#define NOTE_POOL_SIZE (KiB * 5)
static char gNotePoolMem[NOTE_POOL_SIZE];


static const char *const WAVE_NAME[] = {"SINE", "TRIANGLE"};
/* the controls by their names in plat.h, in its order */
static const char *const BTN_NAME[NB] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ",
                                         "PLAY", "REC", "OCT-", "OCT+"};
static const char *const ENC_NAME[NE] = {"SELECT", "ALGO", "PRESET", "K1", "K2", "K3", "K4"};

/* ------------------------------------------------------------------ voice --- */
/* one voice, the last note wins; the main loop and MIDI in set it, the audio interrupt plays it */
static volatile int32_t voice_note = -1;     /* MIDI note, -1 = released */
static volatile float voice_vel = 1.0f;      /* the note's velocity, 0..1 */
static float voice_phase, voice_level, gain_now;   /* gain_now glides to MASTER: no step at a block's edge */

static void note_on(int32_t note, uint32_t vel)
{
    voice_vel = (float)vel / 127.0f;
    voice_note = note;
}
static void note_off(int32_t note)
{
    if (voice_note == note)
        voice_note = -1;
}

static volatile uint32_t midi_last, midi_last_port, midi_count;   /* the last message in (shown), and how many */
static void midi_in(void)                    /* audio interrupt: the packets that came in */
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = pkt >> 24;
        if (st != 0xF8u && st != 0xFEu) {    /* (clock and active sensing would flood the screen) */
            midi_last = pkt;
            midi_last_port = (uint32_t)port;
            midi_count++;
        }
        if ((st & 0xF0u) == 0x90u && d2)
            note_on((int32_t)d1, d2);
        else if ((st & 0xF0u) == 0x80u || (st & 0xF0u) == 0x90u)
            note_off((int32_t)d1);
    }
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    // uint32_t i;
    // int32_t note = voice_note;
    // float target = note >= 0 ? 0.25f * voice_vel : 0.0f;
    // float inc = note >= 0 ? 440.0f * fm_exp2f((float)(note - 69) / 12.0f) / 44100.0f : 0.0f;
    // float gain = (float)master_q12 / 4096.0f * 8300000.0f;   /* MASTER, read once a block */
    // midi_in();
    // for (i = 0; i < n; i++) {
    //     float s;
    //     voice_level += (target - voice_level) * 0.002f;          /* ~10 ms attack and release */
    //     gain_now += (gain - gain_now) * 0.004f;                  /* ~5 ms: turning MASTER does not click */
    //     voice_phase += inc;
    //     if (voice_phase >= 1.0f)
    //         voice_phase -= 1.0f;
    //     s = set.wave ? 4.0f * fm_fabsf(voice_phase - 0.5f) - 1.0f : fm_sinf(voice_phase * 6.2831853f);
    //     s *= voice_level * gain_now;
    //     lr[2 * i] = (int32_t)s;
    //     lr[2 * i + 1] = (int32_t)s;
    // }
    ZZ_Render(lr, n, master_q12);
}

void app_panic(void)
{
    voice_note = -1;
    voice_level = 0.0f;
}

/* --------------------------------------------------------------- settings --- */
static void settings_defaults(void)
{
    set.magic = SET_MAGIC;
    set.octave = 0;
    set.wave = 0;
    set.ble_off = 0;
}

static void settings_load(void)          /* the saved settings, or the defaults when there are none or they are wrong */
{
    if (plat_store_load(OBJ_SETTINGS, &set, sizeof set) != (int)sizeof set || set.magic != SET_MAGIC
        || set.octave < -2 || set.octave > 2 || set.wave > 1u || set.ble_off > 1u)
        settings_defaults();
}

void app_init(void) 
{ 
    settings_load(); 
    ZZ_Init((u8*)&gNotePoolMem[0], NOTE_POOL_SIZE);
}

/* --------------------------------------------------------------------- UI --- */
static struct {
    char msg[2][24];                     /* a short message over the header */
    uint32_t msg_until;
    uint32_t keys, btn;                  /* held at the last input */
    uint8_t vel[NKEYS], prs[NKEYS];      /* each key's last velocity, and its pressure while held */
    int32_t last_key;                    /* the key pressed last: its numbers in the header */
    uint8_t looking;                     /* Bluetooth MIDI devices: REC pressed, the scan's list up (lib/btdev) */
    uint32_t rec_t;                      /* REC went down (0: not held, or its hold already acted) */
    int32_t turns[NE];                   /* detents since boot, per encoder */
    uint32_t turned_at[NE];              /* when each was last turned: it shows lit for a moment */
    int32_t last_frame_turns[NE];
    uint8_t redraw;
} ui;

static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}

static void int_text(int32_t v, char *b)     /* signed, no padding */
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
}

void FloatToString(char* buffer, float value)
{
    int integerPart = (int)value;
    int decimalPart = (int)((value - integerPart) * 100.0f + 0.5f);

    if (decimalPart >= 100)
    {
        integerPart += (value >= 0.0f) ? 1 : -1;
        decimalPart = 0;
    }

    char* p = buffer;

    if (value < 0.0f)
    {
        *p++ = '-';
        integerPart = -integerPart;
    }

    // Integer part
    char temp[16];
    int count = 0;

    do
    {
        temp[count++] = '0' + (integerPart % 10);
        integerPart /= 10;
    } while (integerPart > 0);

    while (count > 0)
        *p++ = temp[--count];

    // Decimal separator
    *p++ = '.';

    // Two decimal digits
    *p++ = '0' + (decimalPart / 10);
    *p++ = '0' + (decimalPart % 10);

    *p = '\0';
}

void app_say(const char *a, const char *b)
{
    uint32_t i;
    char t[48];
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
    ui.redraw = 1;
    if (ann_on()) {                          /* and to a screen reader (announce.c, fm1-reader) */
        t[0] = 0;
        text_cat(t, ui.msg[0]);
        if (ui.msg[1][0]) {
            text_cat(t, " ");
            text_cat(t, ui.msg[1]);
        }
        ann_say(t, 0, ANN_NOW);
    }
}

static void octave_text(char *t)
{
    t[0] = set.octave < 0 ? '-' : '+';
    t[1] = (char)('0' + (set.octave < 0 ? -set.octave : set.octave));
    t[2] = 0;
}

/* a screen reader that has just started listening (or asks) hears the whole screen */
static void speak(void)
{
    char t[96], o[4];
    if (ann_on() && ann_where()) {
        octave_text(o);
        t[0] = 0;
        text_cat(t, APP_NAME ". OCTAVE ");
        text_cat(t, o);
        text_cat(t, ". WAVE ");
        text_cat(t, WAVE_NAME[set.wave]);
        if (midi_count) {                    /* the last MIDI message in, as the screen shows it */
            static const char *const PORT[NPORTS] = {"USB", "BLE", "TRS"};
            static const char HEX[] = "0123456789ABCDEF";
            uint32_t m = midi_last, b;
            char h[10];
            for (b = 0; b < 3u; b++) {
                uint32_t v = (m >> (8u + 8u * b)) & 0xFFu;
                h[3 * b] = HEX[v >> 4];
                h[3 * b + 1] = HEX[v & 15u];
                h[3 * b + 2] = b < 2u ? ' ' : 0;
            }
            text_cat(t, ". MIDI IN ");
            text_cat(t, midi_last_port < NPORTS ? PORT[midi_last_port] : "");
            text_cat(t, " ");
            text_cat(t, h);
        }
        ann_say(t, 0, ANN_NOW);
    }
    ann_tick(plat_ms());
}

static void note_name(int32_t note, char *b)
{
    static const char *const N[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    char o[12];
    b[0] = 0;
    text_cat(b, N[note % 12]);
    int_text(note / 12 - 1, o);
    text_cat(b, o);
}

static void octave_step(int32_t d)
{
    int32_t o = clamp(set.octave + d, -2, 2);
    char t[4];
    if (o == set.octave)
        return;
    voice_note = -1;                         /* a key held across the change would not find its note off */
    set.octave = (int8_t)o;
    set_dirty = 1;
    octave_text(t);
    app_say("OCTAVE", t);
}

int template_ble_off(void) { return set.ble_off; }

/* REC held a second: Bluetooth off or on (kept with the settings, so it stays so at the next power-on) */
static void ble_toggle(void)
{
    set.ble_off = (uint8_t)!set.ble_off;
    set_dirty = 1;
    plat_ble_enable(!set.ble_off);
    app_say("BLUETOOTH", set.ble_off ? "OFF" : "ON");
}

/* REC: a Bluetooth MIDI device (FM1B_BLE_CENTRAL, lib/btdev): look for devices, then connect to the one ALGORITHM
 * picks, then let it go */
static void ble_device_say(void)
{
    char name[21];
    if (btdev_found(btdev_pick(), name, 0))
        app_say("DEVICE", name);
    else
        app_say("BLE", "SCANNING");
}
static void ble_device_button(void)
{
    int ev;
    if (!btdev_busy() && !ui.looking) {
        ui.looking = 1;
        app_say("BLE", "SCANNING");
        return;
    }
    ev = btdev_save();
    ui.looking = 0;
    app_say(ev == BTDEV_CONNECTING ? btdev_word(ev) : "BLE", ev == BTDEV_CONNECTING ? btdev_name() : btdev_word(ev));
}

static void input(void)
{
    uint32_t keys, btn = plat_buttons(), k;
    int32_t e;
    touch_poll();                            /* the sensed keys' presses, velocities and pressure */
    keys = touch_keys();
    for (k = 0; k < NKEYS; k++) {            /* key 0 is F3 (MIDI 53) */
        uint32_t bit = 1u << k, v;
        int32_t note = 53 + (int32_t)k + 12 * set.octave;
        if ((keys & bit) && !(ui.keys & bit)) {
            v = touch_vel(k);
            ui.vel[k] = (uint8_t)v;
            ui.prs[k] = 0;
            ui.last_key = (int32_t)k;
            note_on(note, v);
            float freq = 440.0f * fm_exp2f((float)(note - 69) / 12.0f);
            ZZ_Note(freq);
            plat_midi_send(0x09u | 0x90u << 8 | (uint32_t)note << 16 | v << 24, TO_USB | TO_BLE);   /* BLE: if built with it */
        } else if (!(keys & bit) && (ui.keys & bit)) {
            ui.prs[k] = 0;
            note_off(note);
            plat_midi_send(0x08u | 0x80u << 8 | (uint32_t)note << 16, TO_USB | TO_BLE);
        } else if ((keys & bit) && touch_pressure(k) != ui.prs[k]) {   /* pressure: poly aftertouch */
            ui.prs[k] = touch_pressure(k);
            ui.redraw = 1;
            plat_midi_send(0x0Au | 0xA0u << 8 | (uint32_t)note << 16 | (uint32_t)ui.prs[k] << 24, TO_USB | TO_BLE);
        }
    }
    for (k = 0; k < NB; k++) {               /* a button pressed: its name, and what it does here */
        uint32_t bit = 1u << k;
        if (!(btn & bit) || (ui.btn & bit))
            continue;
        if (k == B_OCTDN)
            octave_step(-1);
        else if (k == B_OCTUP)
            octave_step(1);
        else if (k == B_REC && FM1B_BLE)
            ui.rec_t = plat_ms();                /* a press: on release (a hold switches Bluetooth) */
        else if (k == B_SAVE) {
            if (plat_store_save(OBJ_SETTINGS, &set, sizeof set) == 0) {
                set_dirty = 0;
                app_say("SAVED", "");
            } else {
                app_say("SAVE", "FAILED");
            }
        } else {
            app_say("BUTTON", BTN_NAME[k]);
        }
    }
    if (FM1B_BLE && ui.rec_t) {             /* REC: held a second, Bluetooth on / off; a press, a device */
        if (btn >> B_REC & 1u) {
            if (plat_ms() - ui.rec_t >= 1000u) {
                ui.rec_t = 0;
                ble_toggle();
            }
        } else {
            ui.rec_t = 0;
            if (FM1B_BLE_CENTRAL && !set.ble_off)
                ble_device_button();
            else
                app_say("BUTTON", "REC");
        }
    }
    for (k = 0; k < NE; k++) {               /* an encoder turned: its count; PRESET also changes the wave */
        char t[12];
        if ((e = plat_enc((int)k)) == 0)
            continue;
        ui.turns[k] += e;
        ui.turned_at[k] = plat_ms();
        ui.redraw = 1;
        if (k == EN_ALGO && FM1B_BLE_CENTRAL && ui.looking) {
            btdev_choose(btdev_pick() + e);
            ble_device_say();
        } else if (k == EN_PRESET) {
            set.wave ^= 1u;
            set_dirty = 1;
            app_say("WAVE", WAVE_NAME[set.wave]);
        } else {
            int_text(ui.turns[k], t);
            app_say(ENC_NAME[k], t);
        }
    }
    if (keys != ui.keys || btn != ui.btn)
        ui.redraw = 1;
    ui.keys = keys;
    ui.btn = btn;
    plat_glow(1);                            /* the unlit buttons glow, readable in the dark */
    plat_leds(btn | (set_dirty ? 1u << B_SAVE : 0u), keys);
}

void app_input_only(void) { input(); }

static void cell(int32_t x, int32_t y, int32_t w, const char *s, int on)   /* a labelled box, lit when on */
{
    cv_rect(x, y, w, 18, on ? C_HI : C_LINE);
    cv_text(x + (w - text_w(&FONT_XS, s)) / 2, y + 2, &FONT_XS, s, on ? C_BLACK : C_GRAY);
}

static int UI_BlitHeader()
{
    cv_begin(240, 32, C_BLACK);
    char t[24];
    enum ZZFXSoundField currentField = ZZ_GetKnobMappedField(gLastIncrementedKnob);
    const char* name = ZZ_GetSoundFieldName(currentField);
    const char* waveformName = ZZ_GetCurrentWaveShapeName();
    int headerTextMarginx = 5, headerTextMarginy = 5;
    cv_text(headerTextMarginx, headerTextMarginy, &FONT_B, name, C_HI);
    int shapeTextW = text_w(&FONT_B, ZZ_GetCurrentWaveShapeName());
    cv_text(
        240 - shapeTextW - headerTextMarginx,
        headerTextMarginy,
        &FONT_B,
        waveformName,
        C_HI
    );
    cv_blit(0, 0);
    return headerTextMarginy + FONT_B.h;
}

static int UI_BlitZZFXState(int startY)
{
    cv_begin(240, 240, C_BLACK);
    const char* waveformName = ZZ_GetCurrentWaveShapeName();
    int shapeTextW = text_w(&FONT_B, waveformName);
    const int topMarginY = 5;
    const int leftMarginX = 5;
    const int rightMarginX = 5;
    int32_t longestFieldW = text_w(&FONT_B, ZZ_LONGEST_SOUND_FIELD_NAME);
    int marginAfterFieldName = 10;
    int x = leftMarginX;
    int y = startY + topMarginY;

    /* waveform name in top right corner */
    cv_text(
        240 - shapeTextW - rightMarginX,
        topMarginY,
        &FONT_B,
        waveformName,
        C_HI
    );

    /* the value of each knob */
    for(int i=0; i<4; i++)
    {
        char buf[16];
        enum ZZFXSoundField f = ZZ_GetKnobMappedField(i);
        float val = ZZ_GetSoundField(f);
        FloatToString(buf, val);
        const char* name = ZZ_GetSoundFieldName(f);
        cv_text(x, y, &FONT_B, name, gLastIncrementedKnob == i ? C_HI : C_DIM);
        cv_text(x + longestFieldW + marginAfterFieldName, y, &FONT_B, buf, C_DIM);
        
        y += FONT_B.h;
    }
    // int32_t spaceAfterText = 40;

    // int x = leftMarginX;
    // int y = topMarginY;

    // for(int i = 0; i < (int)ZZFX_FIELD_COUNT; i++)
    // {
    //     float val = ZZ_GetSoundField((enum ZZFXSoundField)i);
    //     const char* name = ZZ_GetSoundFieldName((enum ZZFXSoundField)i);
    //     char buf[16];
    //     u16 colour = (int)ZZ_GetKnobMappedField(gLastIncrementedKnob) == i ? C_HI : C_GRAY;

    //     cv_text(x, y, &FONT_XS, name, colour);
        
    //     FloatToString(buf, val);

    //     cv_text(x + longestFieldW + 3, y, &FONT_XS, buf, colour);
        
    //     if(x == leftMarginX)
    //     {
    //         x = longestFieldW + spaceAfterText + leftMarginX;
    //     }
    //     else
    //     {
    //         x = leftMarginX;
    //         y += FONT_XS.h;
    //     }
        
    // }
    cv_blit(0, startY);
    return topMarginY + (FONT_B.h * 4);
}

static void draw(void)
{
    //int onY = UI_BlitHeader();

    int onY = UI_BlitZZFXState(0);
    //int i;
    // int32_t note = voice_note;
    // uint32_t i, now = plat_ms(), pct = plat_master() * 100u / 4096u;
    // cv_begin(240, 144, C_BLACK);
    // for (i = 0; i < NE; i++) {
    //     int32_t x = 4 + (int32_t)(i % 4u) * 58, y = 88 + (int32_t)(i / 4u) * 28;
    //     int lit = ui.turned_at[i] && now - ui.turned_at[i] < 300u;
    //     cv_text(x, y, &FONT_XS, ENC_NAME[i], lit ? C_HI : C_GRAY);
    //     int_text(ui.turns[i], t);
    //     cv_text(x, y + 13, &FONT_XS, t, lit ? C_WHITE : C_DIM);
    // }
    // cv_blit(0, 36);
}

void app_ui_init(void)
{
    touch_on(1);                             /* velocity and pressure: the keys' readings on */
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.redraw = 1;
}

void app_frame(void)
{
    static uint32_t last_pct, lit_until, last_ble, last_midi;
    uint32_t i, now = plat_ms(), pct = plat_master() * 100u / 4096u;
    input();
    speak();
    for (i = 0; i < NE; i++)                 /* an encoder's light goes out */
    {
        if (ui.turned_at[i] && now - ui.turned_at[i] < 400u && now > lit_until)
            lit_until = ui.turned_at[i] + 300u;
        if(ui.turns[i] != ui.last_frame_turns[i])
        {
            int incr = ui.turns[i] - ui.last_frame_turns[i];
            if(i > EN_PRESET)
            {
                /*
                    Change the value of a parameter
                */
                int synthKnobIndex = i - EN_K1;
                ZZ_KnobIncrement(synthKnobIndex, incr);
                gLastIncrementedKnob = synthKnobIndex;
                ui.redraw = 1;
            }
            else if(i == EN_SELECT)
            {
                /* 
                    Change the mapping of the last incremented knob
                */
                ZZ_IncrementKnobMapping(gLastIncrementedKnob, incr);
                ui.redraw = 1;
            }
            else if(i == EN_PRESET)
            {
                /*
                    Change the waveform
                */
                ZZ_IncrementWaveformKnob(incr);
                ui.redraw = 1;
            }
        }
    }
        
    if (lit_until && now >= lit_until) {
        lit_until = 0;
        ui.redraw = 1;
    }
    if (FM1B_BLE_CENTRAL) {                  /* looking: a device found is named at once (REC connects to it) */
        static int found;
        int n = ui.looking ? btdev_count() : 0, ev;
        btdev_page(ui.looking && !set.ble_off);
        if (n > found && btdev_pick() < n)
            ble_device_say();
        found = n;
        while ((ev = btdev_event()) != BTDEV_NONE)   /* a device connected, given up or lost */
            if (ev == BTDEV_CONNECTED || ev == BTDEV_NO_ANSWER || ev == BTDEV_LOST)
                app_say("DEVICE", btdev_word(ev));
    }
    if (midi_count != last_midi) {
        last_midi = midi_count;
        ui.redraw = 1;
    }
    if (pct != last_pct || (uint32_t)(plat_ble_connected() | plat_ble_device() << 1) != last_ble ||
        (ui.msg_until && now >= ui.msg_until)) {
        last_pct = pct;
        last_ble = (uint32_t)(plat_ble_connected() | plat_ble_device() << 1);
        if (now >= ui.msg_until)
            ui.msg_until = 0;
        ui.redraw = 1;
    }

    if (ui.redraw) {
        ui.redraw = 0;
        draw();
    }
    memcpy(&ui.last_frame_turns[0], &ui.turns[0], sizeof(ui.turns));
}

/* ------------------------------------------------------------ companion --- */
/* the computer's side (fm1.toml companion = true: docs/COMPANION.md): the saved settings are a file a page can
 * download and send back (app.h APP_FILE_OBJS); the platform checks a file whole before it saves it */
int app_file_busy(void) { return 0; }   /* (nothing plays on its own here: a file may come at any time) */
void app_file_changed(uint32_t obj)      /* the computer replaced the settings: use them */
{
    if (obj != OBJ_SETTINGS)
        return;
    settings_load();
    set_dirty = 0;
    ui.redraw = 1;
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "octave"))
        *got = set.octave;
    else if (!strcmp(what, "wave"))
        *got = set.wave;
    else if (!strcmp(what, "note"))
        *got = voice_note;
    else if (!strcmp(what, "dirty"))
        *got = set_dirty;
    else if (!strcmp(what, "vel"))           /* the last key's velocity and pressure */
        *got = ui.vel[ui.last_key];
    else if (!strcmp(what, "prs"))
        *got = ui.prs[ui.last_key];
    else if (!strncmp(what, "turns", 5))    /* turnsN: encoder N's count (plat.h EN_*) */
        *got = ui.turns[atoi(what + 5) % NE];
    else
        return 0;
    return 1;
}
#endif
