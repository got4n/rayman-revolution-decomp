#include "common.h"

#include "ps2/r5900.h"
#include "snd/snd.h"

/* The SampleADPCM driver. The USA build links it right after sndxdapm; the
 * Japanese one after sndremote, so it is a unit of its own. */

#define ADPCM_INVALID_VOICE 0xFFFFFFFFu
#define ADPCM_RESOURCE_LOADED 1
#define ADPCM_STEREO_PAIR 2
#define ADPCM_NUMBER_OF_VOICES 0x10
#define ADPCM_FADE_BLOCK 0x60000

typedef union SND_AdpcmFlagBits {
    u32 word;

    struct {
        unsigned bParamPitch : 1;
        unsigned bParamVolume : 1;
        unsigned bParamPan : 1;
        unsigned b3 : 1;
        unsigned b4 : 1;
        unsigned bStream : 1;
        unsigned bFromCD : 1;
        unsigned bLooping : 1;
        unsigned bInterleaved : 1;
        unsigned rest : 23;
    } unsignedBits;

    struct {
        signed bParamPitch : 1;
        signed bParamVolume : 1;
        signed bParamPan : 1;
        signed b3 : 1;
        signed b4 : 1;
        signed bStream : 1;
        signed bFromCD : 1;
        signed bLooping : 1;
        signed bInterleaved : 1;
        unsigned rest : 23;
    } signedBits;
} SND_AdpcmFlagBits;


s32 fn_iTestStatusAdpcmEnv(void)
{
    return 1;
}

s32 SND_fn_lPlaySampleADPCM(s32 resource, SndParam2D* param, s32 extra0, SndEndCallback_inv callback,
                            s32 argument)
{
    u32 voice = fn_u32AllocateVoiceAdpcmEnv(resource, 0, param);

    if (voice != 0) {
        fn_iStartVoiceAdpcmEnv(voice, resource, 0, argument, callback);
    } else {
        voice = ADPCM_INVALID_VOICE;
    }
    return voice;
}

void SND_fn_vRemoveCallbackSampleADPCM(void)
{
}

s32 SND_fn_bSetParamSampleADPCM(s32 voice, SndParam2D* param)
{
    return fn_bSetParamAdpcmEnv(voice, param);
}

s32 SND_fn_bTestIsPlayingSampleADPCM(s32 voice)
{
    return fn_bIsPlayingVoiceAdpcmEnv(voice);
}

void SND_fn_vStopSampleADPCM(s32 voice)
{
    fn_u32DesallocateVoiceAdpcmEnv(voice);
}

void SND_fn_vPauseSampleADPCM(s32 voice)
{
    fn_vPauseAdpcmEnv(voice);
}

void SND_fn_vResumeSampleADPCM(s32 voice)
{
    fn_vResumeAdpcmEnv(voice);
}

s32 SND_fn_bIsResourceLoopingSampleADPCM(SND_tdstAdpcmBinRes* resource)
{
    u64 flags = (u8) resource->flags;
    u32 looping;

    R5900_MMI_SHIFT("dsrl", looping, flags, 7);
    return -looping;
}

s32 SND_fn_rGetPosSampleADPCM(s32 voice)
{
    return fn_rGetPosAdpcmEnv(voice);
}

s32 SND_fn_rGetLengthSampleADPCM(void)
{
    return -1;
}

void SND_fn_vSetSoundVolumeSampleADPCM(u8 volume)
{
}

s32 SND_fn_ucGetSoundVolumeSampleADPCM(void)
{
    return 0;
}

void SND_fn_vSetReverseStereoSampleADPCM(void)
{
}

s32 SND_fn_bGetReverseStereoSampleADPCM(void)
{
    return 0;
}

s32 SND_fn_iInitSampleADPCM(void)
{
    s32 result = -1;

    if (fn_iConstructAdpcmEnv() >= 0) {
        result = 3;
    }
    return result;
}

s32 SND_fn_bTestInitSampleADPCM(void)
{
    return fn_iTestStatusAdpcmEnv() != -1;
}

void SND_fn_vDesInitSampleADPCM(void)
{
    fn_iDestructAdpcmEnv();
}

void SND_fn_vSetEffectSampleADPCM(void)
{
}

void SND_fn_vCreateMicroSampleADPCM(void)
{
}

void SND_fn_vSetMicroParamSampleADPCM(void)
{
}

void SND_fn_vDestroyMicroSampleADPCM(void)
{
}

s32 SND_fn_lCreateNewBufferSampleADPCM(s32 voice, u16 extra0, u16 extra1, s32 extra2, SndParam2D* param,
                                 s32 extra3, s32 extra4)
{
    return -1;
}

void SND_fn_vSetParamBufferSampleADPCM(void* micro, SndParam2D* param)
{
}

void SND_fn_vDeleteBufferSampleADPCM(void)
{
}

void SND_fn_vPauseBufferSampleADPCM(void)
{
}

void SND_fn_vResumeBufferSampleADPCM(void)
{
}

s32 SND_fn_pvGetPtrBufferSampleADPCM(void)
{
    return 0;
}

s32 SND_fn_rGetPosBufferSampleADPCM(void)
{
    return -1;
}

s32 SND_fn_bLoadResScriptSampleADPCM(void)
{
    return 0;
}

static __inline__ u32 inv_SND_fn_ulCopyFlag8(u32 destination, u32 source)
{
    SND_AdpcmFlagBits destinationBits;
    SND_AdpcmFlagBits sourceBits;

    destinationBits.word = destination;
    sourceBits.word = source;
    destinationBits.unsignedBits.bInterleaved = sourceBits.signedBits.bInterleaved;
    return destinationBits.word;
}

static __inline__ void inv_SND_fn_vCopyHeader(SND_tdstAdpcmBinRes* destination,
                                  const SndAdpcmDiskHeader* header)
{
    destination->lFormat = header->lFormat;
    destination->cNbChannels = header->cNbChannels;
    destination->ucBitsPerSample = header->ucBitsPerSample;
    destination->uwRate = header->uwRate;
    destination->lVolume = header->lVolume;
    destination->lStartPos = header->lStartPos;
}

s32 SND_fn_bLoadResBinarySampleADPCM(const SndAdpcmDiskResource* source,
                                     SND_tdstAdpcmBinRes* resource, s32 base)
{
    s32 loaded;
    s32 kind;
    s32 relocatedWord;
    SND_AdpcmFlagBits sourceFlags;
    SND_AdpcmFlagBits destinationFlags;
    const s32* block;
    const s32* pair;
    s32* outputBlock;
    s32* outputPair;
    SND_tdstAdpcmBinRes converted;

    sourceFlags.word = source->header.flags;
    loaded = 0;
    if (sourceFlags.signedBits.bStream < 0) {
        if (sourceFlags.signedBits.bFromCD < 0) {
            block = source->block;
            outputBlock = converted.block;
            if (base != 0) {
                converted.block[0] = block[0];
                outputBlock[1] = block[1] + base;
                outputBlock[2] = block[2];
                outputBlock[3] = block[3];
            } else {
                converted.block[0] = 0;
                outputBlock[1] = 0;
                outputBlock[2] = 0;
                outputBlock[3] = 0;
            }
            loaded = ADPCM_RESOURCE_LOADED;
        } else {
            pair = source->block;
            outputPair = converted.block;
            kind = (s8) source->header.cNbChannels;
            if (base != 0) {
                relocatedWord = pair[1] + base;
                converted.block[0] = source->block[0];
                outputPair[1] = relocatedWord;
                if (kind == ADPCM_STEREO_PAIR) {
                    converted.block[2] = source->block[2];
                    converted.block[3] = source->block[3] + base;
                } else {
                    converted.block[2] = 0;
                    converted.block[3] = 0;
                }
            } else {
                converted.block[0] = 0;
                outputPair[1] = 0;
                converted.block[2] = 0;
                converted.block[3] = 0;
            }
            loaded = ADPCM_RESOURCE_LOADED;
        }
    } else if (sourceFlags.signedBits.bFromCD >= 0) {
        pair = source->block;
        outputPair = converted.block;
        kind = (s8) source->header.cNbChannels;
        if (base != 0) {
            relocatedWord = pair[1] + base;
            converted.block[0] = source->block[0];
            outputPair[1] = relocatedWord;
            if (kind == ADPCM_STEREO_PAIR) {
                converted.block[2] = source->block[2];
                converted.block[3] = source->block[3] + base;
            } else {
                converted.block[2] = 0;
                converted.block[3] = 0;
            }
        } else {
            converted.block[0] = 0;
            outputPair[1] = 0;
            converted.block[2] = 0;
            converted.block[3] = 0;
        }
        loaded = ADPCM_RESOURCE_LOADED;
    }
    if (loaded == ADPCM_RESOURCE_LOADED) {
        destinationFlags.word = converted.flags;
        destinationFlags.unsignedBits.bParamPitch = sourceFlags.unsignedBits.bParamPitch;
        destinationFlags.unsignedBits.bParamVolume = sourceFlags.unsignedBits.bParamVolume;
        destinationFlags.unsignedBits.bParamPan = sourceFlags.unsignedBits.bParamPan;
        destinationFlags.unsignedBits.b3 = sourceFlags.unsignedBits.b3;
        destinationFlags.unsignedBits.b4 = sourceFlags.unsignedBits.b4;
        destinationFlags.unsignedBits.bStream = sourceFlags.unsignedBits.bStream;
        destinationFlags.unsignedBits.bFromCD = sourceFlags.unsignedBits.bFromCD;
        destinationFlags.unsignedBits.bLooping = sourceFlags.unsignedBits.bLooping;
        destinationFlags.word = inv_SND_fn_ulCopyFlag8(destinationFlags.word, sourceFlags.word);
        converted.kind = loaded;
        converted.flags = destinationFlags.word;
        inv_SND_fn_vCopyHeader(&converted, &source->header);
        *resource = converted;
    }
    return loaded;
}

s32 SND_fn_bLoadResScriptAndConvertToWAVSampleADPCM(void)
{
    return 0;
}

s32 SND_fn_bLoadResBinaryAndConvertToWAVSampleADPCM(void)
{
    return 0;
}

void SND_fn_vUnLoadResSampleADPCM(void)
{
}

s32 SND_fn_bIsResLoadedSampleADPCM(void)
{
    return 0;
}

s32 SND_fn_lPlayTransitionSampleADPCM(s32 resource, s32 extra0, AdpcmDataCallback callback, s32 argument,
                                      SndParam2D* param)
{
    u32 voice = fn_u32AllocateVoiceAdpcmEnv(resource, extra0, param);

    if (voice != 0) {
        fn_iStartVoiceAdpcmEnv(voice, resource, extra0, argument, callback);
    } else {
        voice = ADPCM_INVALID_VOICE;
    }
    return voice;
}

s32 SND_fn_bSetParamTransitionSampleADPCM(s32 voice, SndParam2D* param)
{
    return fn_bSetParamAdpcmEnv(voice, param);
}

s32 SND_fn_bSetNextTransitionSampleADPCM(s32 voice, s32 size)
{
    return fn_u32PushNextBlockResourceMemAdpcmEnv(voice, 0, size) != 0;
}

s32 SND_fn_bDoTransitionWithFadeSampleADPCM(s32 voice, s32 size, s32 duration)
{
    return fn_u32PushNextBlockResourceMemAdpcmEnv(voice, ADPCM_FADE_BLOCK, size) != 0;
}

void SND_fn_vStopTransitionSampleADPCM(s32 voice)
{
    fn_u32DesallocateVoiceAdpcmEnv(voice);
}

void SND_fn_vPauseTransitionSampleADPCM(s32 voice)
{
    fn_vPauseAdpcmEnv(voice);
}

void SND_fn_vResumeTransitionSampleADPCM(s32 voice)
{
    fn_vResumeAdpcmEnv(voice);
}

void SND_fn_vSetStereoSampleADPCM(s32 stereo)
{
    fn_vSetStereoAdpcmEnv(stereo);
}

s32 SND_fn_bGetStereoSampleADPCM(void)
{
    return fn_vGetStereoAdpcmEnv();
}

void SND_fn_vSynchroSampleADPCM(void)
{
    fn_vSynchroSoundAdpcmEnv();
}

s32 SND_fn_bCanFreeDataSampleADPCM(void)
{
    return 0;
}

void SND_fn_vReleaseDriverSampleADPCM(void)
{
}

void SND_fn_vRestoreDriverSampleADPCM(void)
{
}

void func_00168038(void)
{
}

void func_00168040(void)
{
}

s32 SND_fn_vGetTargetLabelSampleADPCM(void)
{
    return 0;
}

s32 SND_fn_vSetupTargetSampleADPCM(void)
{
    return -1;
}

s32 SND_fn_bCanSetupTargetSampleADPCM(void)
{
    return -1;
}

s32 SND_fn_lCreateNewBufferExSampleADPCM(void)
{
    return -1;
}

s32 SND_fn_lGetPosBufferExSampleADPCM(void)
{
    return 0;
}

s32 SND_fn_lGetNbVoiceWishedSampleADPCM(void)
{
    return ADPCM_NUMBER_OF_VOICES;
}

s32 SND_fn_bSetResourceStaticVolumeSampleADPCM(s32 resource, u8 volume)
{
    return 0;
}
