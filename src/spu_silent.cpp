// A silent sound device behind PsyCross's libspu, in place of its OpenAL
// backend (audio/PsyX_SPUAL.cpp) on native builds: OpenAL Soft is LGPL, and
// Alphaville's dependencies stay permissive (docs/architecture.md). Sound
// memory is kept, so uploads and reads behave; voices play nothing. Step 7 of
// the roadmap replaces this with a mixer on SDL's audio.

#include <string.h>

#include "audio/PsyX_SPUAL.h"

#define SPU_MEMSIZE (512 * 1024)
#define SPU_VOICES 24

static u_char s_spuMemory[SPU_MEMSIZE];
static u_int s_spuTransfer;
static int s_spuMallocVal;
static short s_voiceVolume[SPU_VOICES][2];
static u_short s_voicePitch[SPU_VOICES];
static int s_reverb;
static u_int s_reverbVoices;

extern "C" {

int PsyX_SPUAL_InitSound() { return 1; }
void PsyX_SPUAL_ShutdownSound() {}

int PsyX_SPUAL_Alloc(int size)
{
    int addr = s_spuMallocVal;

    if (size < 0 || s_spuMallocVal + size > SPU_MEMSIZE)
        return -1;

    s_spuMallocVal += size;
    return addr;
}

int PsyX_SPUAL_InitAlloc(int num, char *top)
{
    (void)num;
    (void)top;
    s_spuMallocVal = 0;
    return 0;
}

void PsyX_SPUAL_Free(u_int addr)
{
    (void)addr;
    s_spuMallocVal = 0;
}

u_int PsyX_SPUAL_SetTransferStartAddr(u_int addr)
{
    if (addr < 0x1010 || addr >= SPU_MEMSIZE)
        return 0;

    s_spuTransfer = addr;
    return 1;
}

u_int PsyX_SPUAL_Write(u_char *addr, u_int size)
{
    if (s_spuTransfer + size > SPU_MEMSIZE)
        size = SPU_MEMSIZE - s_spuTransfer;

    memcpy(s_spuMemory + s_spuTransfer, addr, size);
    return size;
}

u_int PsyX_SPUAL_Read(u_char *addr, u_int size)
{
    if (s_spuTransfer + size > SPU_MEMSIZE)
        size = SPU_MEMSIZE - s_spuTransfer;

    memcpy(addr, s_spuMemory + s_spuTransfer, size);
    return size;
}

void PsyX_SPUAL_GetVoiceVolume(int vNum, short *volL, short *volR)
{
    *volL = s_voiceVolume[vNum % SPU_VOICES][0];
    *volR = s_voiceVolume[vNum % SPU_VOICES][1];
}

void PsyX_SPUAL_GetVoicePitch(int vNum, u_short *pitch)
{
    *pitch = s_voicePitch[vNum % SPU_VOICES];
}

void PsyX_SPUAL_SetVoiceAttr(SpuVoiceAttr *attr)
{
    for (int i = 0; i < SPU_VOICES; i++)
    {
        if (!(attr->voice & (1u << i)))
            continue;

        if (attr->mask & SPU_VOICE_VOLL)
            s_voiceVolume[i][0] = attr->volume.left;
        if (attr->mask & SPU_VOICE_VOLR)
            s_voiceVolume[i][1] = attr->volume.right;
        if (attr->mask & SPU_VOICE_PITCH)
            s_voicePitch[i] = attr->pitch;
    }
}

void PsyX_SPUAL_SetKey(int on_off, u_int voice_bit)
{
    (void)on_off;
    (void)voice_bit;
}

// No voice ever sounds: every key reads as off.
int PsyX_SPUAL_GetKeyStatus(u_int voice_bit)
{
    (void)voice_bit;
    return SPU_OFF;
}

void PsyX_SPUAL_GetAllKeysStatus(char *status)
{
    memset(status, SPU_OFF, SPU_VOICES);
}

int PsyX_SPUAL_SetMute(int on_off)
{
    (void)on_off;
    return 0;
}

int PsyX_SPUAL_SetReverb(int on_off)
{
    s_reverb = on_off;
    return on_off;
}

int PsyX_SPUAL_GetReverbState() { return s_reverb; }

u_int PsyX_SPUAL_SetReverbVoice(int on_off, u_int voice_bit)
{
    if (on_off)
        s_reverbVoices |= voice_bit;
    else
        s_reverbVoices &= ~voice_bit;
    return s_reverbVoices;
}

u_int PsyX_SPUAL_GetReverbVoice() { return s_reverbVoices; }

} // extern "C"
