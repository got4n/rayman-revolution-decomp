#include "common.h"

/* The boot logo movie player of the Japanese build: Sony's MPEG streaming
 * sample (read thread, video decoder, output buffer, audio decoder) with
 * the code that plays "rwlogons.pss". Only SLPS_250.29 has it. */

typedef struct ReadBuf {
    u8 data[0x50000];
    s32 put;
    s32 count;
    s32 size;
} ReadBuf;

typedef struct VideoDec {
    s32 width;
    s32 height;
    s32 frameCount;
    u8 unk0C[0x3C];
    u8 pts[0x60];
    s32 mode;
    s32 unkAC;
    s32 dmacHandler;
    s32 intcHandler;
} VideoDec;

typedef struct Counter {
    u8 unk00[8];
    volatile s32 unk08;
    volatile s32 count;
    volatile s32 limit;
} Counter;

typedef struct MpegCbData {
    s32 type;
    void* mpeg;
    u8* data;
    u32 size;
    u64 pts;
    u64 dts;
} MpegCbData;

typedef struct StrFile {
    s32 isCd;
    s32 size;
    u32 lsn;
    u32 cdSize;
    u8 unk10[0x18];
    void* iopBuffer;
    s32 fd;
} StrFile;

typedef struct VideoOutBuf {
    u8* volatile tags;
    u8* volatile frames;
    volatile s32 put;
    volatile s32 count;
    s32 size;
} VideoOutBuf;

#define VIDEO_FRAME_SIZE 0x4CE40
#define VIDEO_TAGS_SIZE 0x195000

typedef struct MpegSema {
    s32 count;
    s32 max_count;
    s32 init_count;
    s32 wait_threads;
    u32 attr;
    u32 option;
} MpegSema;

typedef struct TimeStamp {
    s64 pts;
    s64 dts;
    s32 position;
    s32 size;
} TimeStamp;

typedef struct AudioDec {
    u8* buffer;
    u8* uncached;
    s32 sectors;
    s32 start;
    s32 used;
    s32 partial;
    s32 bytes;
    u32 toIpuMadr;
    u32 toIpuTadr;
    u32 toIpuQwc;
    u32 toIpuChcr;
    u32 fromIpuMadr;
    u32 fromIpuQwc;
    u32 fromIpuChcr;
    u32 ipuBp;
    u32 ipuCtrl;
    s32 sema;
    s32 unk44;
    u64 unk48;
    TimeStamp* stamps;
    s32 stampCount;
    s32 stampUsed;
    s32 stampPut;
} AudioDec;

#define MPEG_MIN(a, b) ((a) <= (b) ? (a) : (b))
#define MPEG_MAX(a, b) ((a) >= (b) ? (a) : (b))

extern u8 D_003365E8[];
extern Counter D_00336558;

void RotateThreadReadyQueue(s32 priority);
void* memalign(u32 align, u32 size);
void* malloc(u32 size);
void freemem(void* block);
void sceCdStStop(void);
s32 sceSifFreeIopHeap(void* address);
s32 sceClose(s32 fd);
s32 sceCdStRead(u32 sectors, u32* buffer, u32 mode, u32* error);
s32 sceRead(s32 fd, void* buffer, s32 size);
s32 sceGsSyncV(s32 mode);
s32 CreateSema(MpegSema* sema);
s32 DeleteSema(s32 sema);
s32 WaitSema(s32 sema);
s32 SignalSema(s32 sema);
void func_0013DC70(u32 chcr);
void func_0013DC00(u32 chcr);

void func_001CDA78(void* decoder);
void func_001D2090(VideoDec* decoder, s32 type, s32 channel, s32 (*callback)(), void* data);
void func_001CD958(VideoDec* decoder);
s32 func_001CDAC0(VideoDec* decoder);
s32 func_001D1D80(VideoDec* decoder, u8* data, s32 size, ReadBuf* buffer, s32 end);
s32 func_0013E630(AudioDec* audio);
void func_0013DEE0(AudioDec* audio, u8** data0, s32* size0, u8** data1, s32* size1);
void func_0013DFD0(AudioDec* audio, s32 size);
s32 func_0013E6C8(AudioDec* audio);
s32 func_0013E8C0(AudioDec* audio, TimeStamp* stamp);
s32 func_0013E020(AudioDec* audio);
s32 func_0013E210(AudioDec* audio);
s32 func_0013E310(AudioDec* audio);
s32 func_0013E9D0(AudioDec* audio, TimeStamp* stamp);
s32 func_0013E768(AudioDec* audio, TimeStamp* stamp);
s32 func_0013C978(StrFile* file, u8* data, s32 size);
void func_0013C2C8(ReadBuf* buffer, s32 size);
s32 func_0013C310(ReadBuf* buffer, u8** data);
s32 func_0013C360(ReadBuf* buffer, s32 size);
void func_0013DB70(s32 field);
void func_0013DBB0(void);
s32 func_0013CC60(VideoDec* decoder);
s32 func_0013DD80(AudioDec* audio);
void* memcpy(void* destination, const void* source, u32 size);
s32 sceMpegCreate(VideoDec* decoder, void* work, s32 workSize);
s32 sceMpegAddCallback(VideoDec* decoder, s32 type, s32 (*callback)(), void* data);
s32 func_0013CFB8();
s32 func_0013CFE0();
s32 func_0013D010();
s32 func_0013D038();
s32 func_0013D060();
s32 func_0013CDE8(VideoDec* decoder);
s32 printf(const char* format, ...);
void func_0013C248(const char* message);
s32 func_0013DBC0(AudioDec* audio, u32 address);
s32 func_0013C510(u8* dest0, s32 room0, u8* dest1, s32 room1, u8* src0, s32 size0, u8* src1, s32 size1);
extern VideoDec D_003365A0;
extern u8 inv_FMN_pathCharacterFlags[];
extern volatile s32 inv_VLG_00398D04;
extern volatile s32 inv_VLG_00398D08;
extern s32 inv_VLG_00398D0C;
extern volatile s32 inv_VLG_00398D10;
extern volatile s32 inv_VLG_00398D14;
extern u8 D_0037DBA0[];
extern u8 qword_3787B0[];

/* Sony's eekernel.h interrupt macros */
#define MPEG_DI()                                                                                  \
    do {                                                                                           \
        u32 _status;                                                                               \
        do {                                                                                       \
            __asm__ volatile("di");                                                                \
            __asm__ volatile("sync.p");                                                            \
            __asm__ volatile("mfc0 %0, $12" : "=r"(_status));                                      \
        } while (_status & 0x10000);                                                               \
    } while (0)
#define MPEG_EI() __asm__ volatile("ei")
#define MPEG_EXIT_HANDLER() __asm__ volatile("sync.l; ei")

void* sceDmaGetChan(s32 channel);
void sceDmaSend(void* channel, void* tag);
s32 sceGsSyncPath(s32 mode, u16 timeout);
void func_0013C9B8(const char* module);
void sceGsSetHalfOffset(void* draw, s16 x, s16 y, s16 half);
s32 func_001C2DA8(void* buffers, s32 field);

/* newlib's toupper(): reads its argument once */
#define MPEG_TOUPPER(c)                                                                            \
    ({                                                                                             \
        char _c = (c);                                                                             \
        (inv_FMN_pathCharacterFlags[(s32) _c] & 2) ? _c - 'a' + 'A' : _c;                          \
    })

char* index(const char* string, s32 character);
char* strncpy(char* destination, const char* source, u32 size);
s32 strcmp(const char* a, const char* b);
u32 strlen(const char* string);
s32 sprintf(char* buffer, const char* format, ...);
void* sceSifAllocIopHeap(u32 size);
s32 sceCdStInit(u32 sectors, u32 buffers, u32 base);
s32 sceCdSearchFile(void* file, const char* name);
s32 sceCdStStart(u32 lsn, u8* mode);
s32 sceOpen(const char* name, s32 mode);
s32 sceLseek(s32 fd, s32 offset, s32 whence);
s32 sceSifLoadModule(const char* name, s32 argLength, const char* args);
s32 func_0013D0A8(u8* dest0, s32 room0, u8* dest1, s32 room1, u8* src0, s32 size0, u8* src1, s32 size1);
void func_0013E718(AudioDec* audio);
s32 GetThreadId(void);
s32 ChangeThreadPriority(s32 thread, s32 priority);
s32 sceSifInitIopHeap(void);
s32 sceCdDiskReady(s32 mode);
void sceGsResetPath(void);
void sceDmaReset(s32 mode);
void sceGsResetGraph(s32 mode, s32 interlace, s32 videoMode, s32 field);
void FlushCache(s32 mode);
void func_0013D3C0(s32 x, s32 y, s32 z, s32 width, s32 height);
void func_001C2B10(void* buffers, s32 psm, s32 width, s32 height, s32 zTest, s32 zPsm, s32 clear);
void func_0013BEF8(const char* path);
void func_0013C168(void);
typedef struct MpegThreadParam {
    s32 status;
    void (*entry)(void*);
    void* stack;
    s32 stackSize;
    void* gpReg;
    s32 initPriority;
    s32 currentPriority;
    u32 attr;
    u32 option;
    s32 waitType;
    s32 waitId;
    s32 wakeupCount;
} MpegThreadParam;

s32 CreateThread(MpegThreadParam* param);
s32 StartThread(s32 thread, void* argument);
s32 TerminateThread(s32 thread);
s32 DeleteThread(s32 thread);
s32 AddIntcHandler(s32 cause, s32 (*handler)(s32), s32 next);
s32 AddDmacHandler(s32 channel, s32 (*handler)(s32), s32 next);
s32 EnableIntc(s32 cause);
s32 EnableDmac(s32 channel);
s32 DisableIntc(s32 cause);
s32 DisableDmac(s32 channel);
s32 RemoveIntcHandler(s32 cause, s32 id);
s32 RemoveDmacHandler(s32 channel, s32 id);
typedef struct MpegGifPacket {
    u32* current;
    u128* base;
    u128* dmaTag;
    u128* gifTag;
} MpegGifPacket;

typedef struct MpegRect {
    s32 u;
    s32 v;
    s32 width;
    s32 height;
    s32 x;
    s32 y;
    s32 xWidth;
    s32 yHeight;
} MpegRect;

#define MPEG_GS_SET_BITBLTBUF(sbp, sbw, spsm, dbp, dbw, dpsm)                                                   \
    ((u64) (sbp) | ((u64) (sbw) << 16) | ((u64) (spsm) << 24) | ((u64) (dbp) << 32) | ((u64) (dbw) << 48) |       \
     ((u64) (dpsm) << 56))
#define MPEG_GS_SET_TRXPOS(ssax, ssay, dsax, dsay, dir)                                                         \
    ((u64) (ssax) | ((u64) (ssay) << 16) | ((u64) (dsax) << 32) | ((u64) (dsay) << 48) | ((u64) (dir) << 59))
#define MPEG_GS_SET_TRXREG(rrw, rrh) ((u64) (rrw) | ((u64) (rrh) << 32))
#define MPEG_GS_SET_TRXDIR(xdr) ((u64) (xdr))
#define MPEG_GS_SET_UV(u, v) ((u64) (u) | ((u64) (v) << 16))
#define MPEG_GS_SET_XYZ(x, y, z) ((u64) (x) | ((u64) (y) << 16) | ((u64) (z) << 32))
#define MPEG_GIF_SET_TAG(nloop, eop, pre, prim, flg, nreg)                                                      \
    ((u64) (nloop) | ((u64) (eop) << 15) | ((u64) (pre) << 46) | ((u64) (prim) << 47) | ((u64) (flg) << 58) |     \
     ((u64) (nreg) << 60))

/* libpkt */
void sceGifPkInit(MpegGifPacket* packet, u128* base);
void sceGifPkReset(MpegGifPacket* packet);
u128* sceGifPkTerminate(MpegGifPacket* packet);
void sceGifPkCnt(MpegGifPacket* packet, u32 opt1, u32 opt2, u32 flag) __asm__("func_001CCF40");
void sceGifPkRef(MpegGifPacket* packet, u128* ref, u32 size, u32 opt1, u32 opt2, u32 flag) __asm__("func_001CCFB8");
void sceGifPkEnd(MpegGifPacket* packet, u32 opt1, u32 opt2, u32 flag) __asm__("func_001CD050");
u32* sceGifPkReserve(MpegGifPacket* packet, u32 count) __asm__("func_001CD0C8");
void sceGifPkOpenGifTag(MpegGifPacket* packet, u128 tag) __asm__("func_001CD0E0");
void sceGifPkCloseGifTag(MpegGifPacket* packet) __asm__("func_001CD0F8");
void sceGifPkAddGsAD(MpegGifPacket* packet, u32 address, u64 data) __asm__("func_001CD1C0");
/* libgraph: Sony's sceGifTag / sceGsDrawEnv1 / sceGsClear / sceGsDBuff */
typedef struct MpegGifTag {
    u64 NLOOP : 15;
    u64 EOP : 1;
    u64 pad16 : 16;
    u64 id : 14;
    u64 PRE : 1;
    u64 PRIM : 11;
    u64 FLG : 2;
    u64 NREG : 4;
    u64 REGS0 : 4;
    u64 REGS1 : 4;
    u64 REGS2 : 4;
    u64 REGS3 : 4;
    u64 REGS4 : 4;
    u64 REGS5 : 4;
    u64 REGS6 : 4;
    u64 REGS7 : 4;
    u64 REGS8 : 4;
    u64 REGS9 : 4;
    u64 REGS10 : 4;
    u64 REGS11 : 4;
    u64 REGS12 : 4;
    u64 REGS13 : 4;
    u64 REGS14 : 4;
    u64 REGS15 : 4;
} MpegGifTag;

typedef struct MpegDrawEnv1 {
    u64 frame1;
    u64 frame1addr;
    u64 zbuf1;
    u64 zbuf1addr;
    u64 xyoffset1;
    u64 xyoffset1addr;
    u64 scissor1;
    u64 scissor1addr;
    u64 prmodecont;
    u64 prmodecontaddr;
    u64 colclamp;
    u64 colclampaddr;
    u64 dthe;
    u64 dtheaddr;
    u64 test1;
    u64 test1addr;
} MpegDrawEnv1;

typedef struct MpegGsClear {
    u64 testa;
    u64 testaaddr;
    u64 prim;
    u64 primaddr;
    u64 rgbaq;
    u64 rgbaqaddr;
    u64 xyz2a;
    u64 xyz2aaddr;
    u64 xyz2b;
    u64 xyz2baddr;
    u64 testb;
    u64 testbaddr;
} MpegGsClear;

typedef struct MpegDBuff {
    u64 disp[2][5];
    MpegGifTag giftag0;
    MpegDrawEnv1 draw0;
    MpegGsClear clear0;
    MpegGifTag giftag1;
    MpegDrawEnv1 draw1;
    MpegGsClear clear1;
} MpegDBuff;

extern MpegDBuff unk_378750;
s32 sceGsSetDefDrawEnv(MpegDrawEnv1* draw, s16 psm, s16 w, s16 h, s16 ztest, s16 zpsm);
s32 sceGsPutDrawEnv(MpegGifTag* giftag);
#define MPEG_GS_SET_RGBAQ(r, g, b, a, q)                                                                       \
    ((u64) (r) | ((u64) (g) << 8) | ((u64) (b) << 16) | ((u64) (a) << 24) | ((u64) (q) << 32))
s32 sceMpegInit(void);
s32 gu_sceMpegIsEnd(VideoDec* decoder);
s32 sceMpegGetPicture(VideoDec* decoder, u8* picture, s32 count);
s32 sceMpegReset(VideoDec* decoder);
void func_0013D618(u8* packet, u8* image, s32 field, s32 width, s32 height);
s32 func_0013D988(s32 cause);
s32 func_0013DB38(s32 channel);
/* the linker script defines _gp; gas never addresses it through $gp */
extern void* _gp;
s32 func_0013C388(void* mpeg, MpegCbData* packet, ReadBuf* buffer);
void func_0013C230(void);
void func_0013CD78(VideoDec* decoder);
extern StrFile D_00336570;

/* Prototypes of this file */
void func_0013B9F8(void);
void func_0013BAB8(void);
s32 func_0013BD40(VideoDec* decoder, ReadBuf* buffer, StrFile* file);
void func_0013BEE8(void);
s32 func_0013BEF0(void);
void func_0013C230(void);
void func_0013C270(void);
void func_0013C278(ReadBuf* buffer);
void func_0013C290(ReadBuf* buffer);
s32 func_0013C298(ReadBuf* buffer, u8** data);
void func_0013C2C8(ReadBuf* buffer, s32 size);
s32 func_0013C310(ReadBuf* buffer, u8** data);
s32 func_0013C360(ReadBuf* buffer, s32 size);
s32 func_0013C928(StrFile* file);
s32 func_0013C978(StrFile* file, u8* data, s32 size);
void func_0013CB28(void* decoder);
void func_0013CB50(VideoDec* decoder, u8** data0, s32* size0, u8** data1, s32* size1);
void func_0013CB58(VideoDec* decoder, s32 size);
void func_0013CB60(VideoDec* decoder);
s32 func_0013CB68(VideoDec* decoder);
void func_0013CBA0(VideoDec* decoder);
s32 func_0013CBB0(VideoDec* decoder);
s32 func_0013CBB8(VideoDec* decoder, s32 mode);
s32 func_0013CBC8(VideoDec* decoder, u64 header0, u64 header1, u8* end, s32 pts);
s32 func_0013CC08(VideoDec* decoder);
s32 func_0013CC28(VideoDec* decoder);
s32 func_0013CD30(VideoDec* decoder);
s32 func_0013CFE0(void);
s32 func_0013D010(void);
s32 func_0013D038(void);
s32 func_0013D060(void* unused, u8* out);
void func_0013D1E0(VideoOutBuf* buffer, u8* tags, u8* frames, s32 size);
void func_0013D230(VideoOutBuf* buffer);
void func_0013D238(Counter* counter);
s32 func_0013D248(Counter* counter);
u8* func_0013D2E0(VideoOutBuf* buffer);
s32 func_0013D328(Counter* counter);
u8* func_0013D338(VideoOutBuf* buffer);
void func_0013D3A0(Counter* counter);
void func_0013DB70(s32 field);
void func_0013DBB0(void);
s32 func_0013DBC0(AudioDec* audio, u32 address);
void func_0013DCE0(u64* tag, u32 address, u32 id, u32 qwc);
s32 func_0013DD08(AudioDec* audio, u8* buffer, u8* data, s32 sectors, TimeStamp* stamps, s32 stampCount);
void func_0013DEE0(AudioDec* audio, u8** data0, s32* size0, u8** data1, s32* size1);
void func_0013DFD0(AudioDec* audio, s32 size);
s32 func_0013E630(AudioDec* audio);
s32 func_0013E688(AudioDec* audio);
s32 func_0013E6C8(AudioDec* audio);
void func_0013E718(AudioDec* audio);
s32 func_0013C510(u8* dest0, s32 room0, u8* dest1, s32 room1, u8* src0, s32 size0, u8* src1, s32 size1);
s32 func_0013CA28(VideoDec* decoder, void* work, s32 workSize, u8* buffer, u8* data, s32 sectors, TimeStamp* stamps, s32 stampCount);
void func_0013CD78(VideoDec* decoder);
s32 func_0013DD80(AudioDec* audio);
s32 func_0013E210(AudioDec* audio);
void func_0013C248(const char* message);
void func_0013C258(void);
s32 func_0013E020(AudioDec* audio);
s32 func_0013C388(void* mpeg, MpegCbData* packet, ReadBuf* buffer);
s32 func_0013C648(StrFile* file, char* name);
void func_0013C9B8(const char* module);
s32 func_0013CC60(VideoDec* decoder);
s32 func_0013CFB8(void* mpeg, MpegCbData* data);
void func_0013BB90(const char* path);
s32 func_0013BCD8(const char* path);
void func_0013BEF8(const char* path);
void func_0013C168(void);
s32 func_0013E768(AudioDec* audio, TimeStamp* stamp);
s32 func_0013E8C0(AudioDec* audio, TimeStamp* stamp);
s32 func_0013E9D0(AudioDec* audio, TimeStamp* stamp);
void func_0013D260(VideoOutBuf* buffer);
s32 func_0013D988(s32 cause);
s32 func_0013DB38(s32 channel);
void func_0013DC00(u32 chcr);
void func_0013DC70(u32 chcr);
s32 func_0013D0A8(u8* dest0, s32 room0, u8* dest1, s32 room1, u8* src0, s32 size0, u8* src1, s32 size1);

/* .rodata, in retail order: the functions still in assembly use it too. */
const char inv_VLG_0038EF00[] __attribute__((aligned(8))) = "DEBUG INFO -> (jl)loadModule(%s);\n";
const char inv_VLG_0038EF28[] __attribute__((aligned(8))) = "cdrom0:\\MODS\\LIBSD.IRX;1";
const char inv_VLG_0038EF48[] __attribute__((aligned(8))) = "cdrom0:\\MODS\\SDRDRV.IRX;1";
const char inv_VLG_0038EF68[] __attribute__((aligned(8))) = "DEBUG INFO -> GsResetPath.\n";
const char inv_VLG_0038EF88[] __attribute__((aligned(8))) = "DEBUG INFO -> GsResetGraph.\n";
const char inv_VLG_0038EFA8[] __attribute__((aligned(8))) = "DEBUG INFO -> ClearGsMem.\n";
const char inv_VLG_0038EFC8[] __attribute__((aligned(8))) = "DEBUG INFO -> Play Movie.\n";
const char inv_VLG_0038EFE8[] __attribute__((aligned(8))) = "========================== decode MPEG2 ============= %d ===========\n";
const char inv_VLG_0038F030[] __attribute__((aligned(8))) = "DEBUG INFO -> InitAll begins .\n";
const char inv_VLG_0038F050[] __attribute__((aligned(8))) = "DEBUG INFO -> Create read buffer.\n";
const char inv_VLG_0038F078[] __attribute__((aligned(8))) = "DEBUG INFO -> Initialize video decoder.\n";
const char inv_VLG_0038F0A8[] __attribute__((aligned(8))) = "DEBUG INFO -> Choose stream to be played.\n";
const char inv_VLG_0038F0D8[] __attribute__((aligned(8))) = "DEBUG INFO -> Initialize video output buffer.\n";
const char inv_VLG_0038F108[] __attribute__((aligned(8))) = "DEBUG INFO -> Create 'default' thread.\n";
const char inv_VLG_0038F130[] __attribute__((aligned(8))) = "DEBUG INFO -> Create 'decode' thread.\n";
const char inv_VLG_0038F158[] __attribute__((aligned(8))) = "DEBUG INFO -> Open bitstream file.\n";
const char inv_VLG_0038F180[] __attribute__((aligned(8))) = "Can't Open file %s\n";
const char inv_VLG_0038F198[] __attribute__((aligned(8))) = "DEBUG INFO -> Set Interrupt handlers.\n";
const char inv_VLG_0038F1C0[] __attribute__((aligned(8))) = "DEBUG INFO -> InitAll ends .\n";
const char inv_VLG_0038F1E0[] __attribute__((aligned(8))) = "DEBUG INFO -> video Buf deleted.\n";
const char inv_VLG_0038F208[] __attribute__((aligned(8))) = "DEBUG INFO -> Terminate videoDec Thread.\n";
const char inv_VLG_0038F238[] __attribute__((aligned(8))) = "DEBUG INFO -> Terminate Default Thread.\n";
const char inv_VLG_0038F268[] __attribute__((aligned(8))) = "DEBUG INFO -> File closed.\n";
const char inv_VLG_0038F288[] __attribute__((aligned(8))) = "[ Error ] %s\n";
const char inv_VLG_0038F298[] __attribute__((aligned(8))) = "usage: run %s [options] pss_file         (version %s)\n    < options >\n        -noaudio               decode video only\n        -help\n\n    < pss_file >\n\n        = from HD =\n        dir/file.pss           -> host0:dir/file.pss\n        host0:dir/file.pss     -> host0:dir/file.pss\n\n        = from CD/DVD =\n        cdrom0:\\dir\\file.pss;1 -> cdrom0:\\DIR\\FILE.PSS;1\n        cdrom0:/dir/file.pss;1 -> cdrom0:\\DIR\\FILE.PSS;1\n        cdrom0:/dir/file.pss   -> cdrom0:\\DIR\\FILE.PSS;1\n\n    < operations >\n\tcircle:  repeat\n\tcross:   quit\n\tsquare:  pause\n";
const char inv_VLG_0038F4B8[] __attribute__((aligned(8))) = "pts buffer overflow\n";
const char inv_VLG_0038F4D0[] __attribute__((aligned(8))) = "file: %s\n";
const char inv_VLG_0038F4E0[] __attribute__((aligned(8))) = "Cannot open '%s'(sceCdSearchFile)\n";
const char inv_VLG_0038F508[] __attribute__((aligned(8))) = "Cannot open '%s'(sceOpen)\n";
const char inv_VLG_0038F528[] __attribute__((aligned(8))) = "sceLseek() fails (%s): %d\n";
const char inv_VLG_0038F548[] __attribute__((aligned(8))) = "sceLseek() fails (%s)\n";
const char inv_VLG_0038F560[] __attribute__((aligned(8))) = "Cannot load '%s'\n";
const char inv_VLG_0038F578[] __attribute__((aligned(8))) = "load '%s'\n";
const char inv_VLG_0038F588[] __attribute__((aligned(8))) = "decode thread: aborted\n";
const char inv_VLG_0038F5A0[] __attribute__((aligned(8))) = "sceMpegGetPicture() decode error";

/* .sdata, in retail order */
void* inv_VLG_00398C60 = NULL;
void* inv_VLG_00398C64 = NULL;
void* inv_VLG_00398C68 = NULL;
void* inv_VLG_00398C6C = NULL;
void* inv_VLG_00398C70 = NULL;
void* inv_VLG_00398C74 = NULL;
void* inv_VLG_00398C78 = NULL;
void* inv_VLG_00398C7C = NULL;
void* inv_VLG_00398C80 = NULL;
void* inv_VLG_00398C84 = NULL;
s8 inv_VLG_00398C88 = 0;
s32 inv_VLG_00398C8C = 0;
s32 inv_VLG_00398C90 = 0;
s32 inv_VLG_00398C94 = 0;
char inv_VLG_00398C98[] __attribute__((aligned(8))) = "1.2";
char* inv_VLG_00398C9C = inv_VLG_00398C98;
s32 inv_VLG_00398CA0 = 0;
s32 inv_VLG_00398CA4 = 0;
s32 inv_VLG_00398CA8 = 0;
s32 inv_VLG_00398CAC = 0;
s32 inv_VLG_00398CB0 = 0;
s32 inv_VLG_00398CB4 = 0;
s32 inv_VLG_00398CB8 = 0;
s32 inv_VLG_00398CBC = 0;
/* the small strings of the file functions come next, then the decoder flags (after func_0013CFB8) */

void func_0013B9F8(void)
{
    inv_VLG_00398C60 = memalign(0x40, 0x32A000);
    inv_VLG_00398C64 = memalign(0x40, 0x99C80);
    inv_VLG_00398C68 = memalign(0x40, 0x1010);
    inv_VLG_00398C6C = memalign(0x40, 0x1C8200);
    inv_VLG_00398C70 = memalign(0x40, 0x800);
    inv_VLG_00398C84 = memalign(0x40, 0x5000C);
    inv_VLG_00398C74 = memalign(0x40, 0xC000);
    inv_VLG_00398C78 = memalign(0x40, 0x80000);
    inv_VLG_00398C7C = memalign(0x40, 0x4000);
    inv_VLG_00398C80 = malloc(0x3000);
}

void func_0013BAB8(void)
{
    if (inv_VLG_00398C60 != NULL) {
        freemem(inv_VLG_00398C60);
    }
    if (inv_VLG_00398C64 != NULL) {
        freemem(inv_VLG_00398C64);
    }
    if (inv_VLG_00398C68 != NULL) {
        freemem(inv_VLG_00398C68);
    }
    if (inv_VLG_00398C6C != NULL) {
        freemem(inv_VLG_00398C6C);
    }
    if (inv_VLG_00398C70 != NULL) {
        freemem(inv_VLG_00398C70);
    }
    if (inv_VLG_00398C84 != NULL) {
        freemem(inv_VLG_00398C84);
    }
    if (inv_VLG_00398C74 != NULL) {
        freemem(inv_VLG_00398C74);
    }
    if (inv_VLG_00398C78 != NULL) {
        freemem(inv_VLG_00398C78);
    }
    if (inv_VLG_00398C7C != NULL) {
        freemem(inv_VLG_00398C7C);
    }
    if (inv_VLG_00398C80 != NULL) {
        freemem(inv_VLG_00398C80);
    }
}

void func_0013BB90(const char* path)
{
    ChangeThreadPriority(GetThreadId(), 1);
    sceSifInitIopHeap();
    if (!inv_VLG_00398C88) {
        printf(inv_VLG_0038EF00, inv_VLG_0038EF28);
        sceCdDiskReady(0);
        func_0013C9B8(inv_VLG_0038EF28);
        printf(inv_VLG_0038EF00, inv_VLG_0038EF48);
        sceCdDiskReady(0);
        func_0013C9B8(inv_VLG_0038EF48);
        inv_VLG_00398C88 = 1;
    }
    printf(inv_VLG_0038EF68);
    sceGsResetPath();
    sceDmaReset(1);
    printf(inv_VLG_0038EF88);
    sceGsResetGraph(0, 1, 2, 1);
    printf(inv_VLG_0038EFA8);
    func_0013D3C0(0, 0, 0, 640, 480);
    func_001C2B10(&unk_378750, 0, 640, 240, 0, 0, 1);
    FlushCache(0);
    printf(inv_VLG_0038EFC8);
    func_0013BCD8(path);
}

s32 func_0013BCD8(const char* path)
{
    printf(inv_VLG_0038EFE8, inv_VLG_00398CA0++);
    func_0013BEF8(path);
    func_0013BD40(&D_003365A0, (ReadBuf*) inv_VLG_00398C84, &D_00336570);
    func_0013C168();
    return inv_VLG_00398CB0;
}

s32 func_0013BD40(VideoDec* decoder, ReadBuf* buffer, StrFile* file)
{
    u8* put;
    u8* get;
    s32 started = 0;
    s32 remaining = file->size;
    s32 toRead = remaining;
    s32 room;
    s32 available;

    while (remaining > 4 && func_0013CBB0(decoder) != 3) {
        room = func_0013C298(buffer, &put);
        if (toRead > 0 && room > 0xFFFF) {
            s32 read = func_0013C978(file, put, 0x10000);

            func_0013C2C8(buffer, read);
            toRead -= read;
        }
        func_0013BEE8();
        available = func_0013C310(buffer, &get);
        if (available > 0) {
            s32 used = func_001D1D80(decoder, get, available, buffer, buffer->size);

            remaining -= used;
            func_0013C360(buffer, used);
        }
        if (!started && func_0013D248(&D_00336558) && func_0013BEF0()) {
            func_0013DB70(1);
            started = 1;
        }
    }
    while (!func_0013CC60(decoder)) {
        func_0013BEE8();
    }
    while (!func_0013CD30(decoder) && func_0013CBB0(decoder) != 3) {
        func_0013BEE8();
    }
    func_0013DBB0();
    return 1;
}

void func_0013BEE8(void)
{
    RotateThreadReadyQueue(1);
}

s32 func_0013BEF0(void)
{
    return 1;
}

void func_0013BEF8(const char* path)
{
    MpegThreadParam thread;

    printf(inv_VLG_0038F030);
    *(volatile u32*) 0x1000E000 |= 3;
    *(volatile u32*) 0x1000E010 = 4;
    func_0013B9F8();
    printf(inv_VLG_0038F050);
    func_0013C278((ReadBuf*) inv_VLG_00398C84);
    printf(inv_VLG_0038F078);
    sceMpegInit();
    func_0013CA28(&D_003365A0, inv_VLG_00398C6C, 0x1C8200, inv_VLG_00398C78, inv_VLG_00398C68, 0x100,
                  inv_VLG_00398C80, 0x200);
    printf(inv_VLG_0038F0A8);
    func_0013CB30(&D_003365A0, 0, 0, func_0013C388, inv_VLG_00398C84);
    printf(inv_VLG_0038F0D8);
    func_0013D1E0((VideoOutBuf*) &D_00336558, (u8*) (((u32) inv_VLG_00398C60 & 0x0FFFFFFF) | 0x20000000),
                  inv_VLG_00398C64, 2);
    printf(inv_VLG_0038F108);
    thread.entry = (void (*)(void*)) func_0013C230;
    thread.stack = inv_VLG_00398C70;
    thread.stackSize = 0x800;
    thread.initPriority = 1;
    thread.gpReg = &_gp;
    thread.option = 0;
    inv_VLG_00398CA8 = CreateThread(&thread);
    StartThread(inv_VLG_00398CA8, NULL);
    printf(inv_VLG_0038F130);
    thread.entry = (void (*)(void*)) func_0013CD78;
    thread.stack = inv_VLG_00398C7C;
    thread.stackSize = 0x4000;
    thread.initPriority = 1;
    thread.gpReg = &_gp;
    thread.option = 0;
    inv_VLG_00398CA4 = CreateThread(&thread);
    StartThread(inv_VLG_00398CA4, &D_003365A0);
    printf(inv_VLG_0038F158);
    while (!func_0013C648(&D_00336570, (char*) path)) {
        printf(inv_VLG_0038F180, path);
    }
    printf(inv_VLG_0038F198);
    D_003365A0.intcHandler = AddIntcHandler(2, func_0013D988, 0);
    EnableIntc(2);
    D_003365A0.dmacHandler = AddDmacHandler(2, func_0013DB38, 0);
    EnableDmac(2);
    printf(inv_VLG_0038F1C0);
}

void func_0013C168(void)
{
    func_0013C290((ReadBuf*) inv_VLG_00398C84);
    func_0013D230((VideoOutBuf*) &D_00336558);
    printf(inv_VLG_0038F1E0);
    TerminateThread(inv_VLG_00398CA4);
    DeleteThread(inv_VLG_00398CA4);
    printf(inv_VLG_0038F208);
    TerminateThread(inv_VLG_00398CA8);
    DeleteThread(inv_VLG_00398CA8);
    printf(inv_VLG_0038F238);
    DisableDmac(2);
    RemoveDmacHandler(2, D_003365A0.dmacHandler);
    DisableIntc(2);
    RemoveIntcHandler(2, D_003365A0.intcHandler);
    func_0013CB68(&D_003365A0);
    func_0013C928(&D_00336570);
    printf(inv_VLG_0038F268);
    func_0013BAB8();
}

void func_0013C230(void)
{
    while (1) {
        func_0013BEE8();
    }
}

void func_0013C248(const char* message)
{
    printf(inv_VLG_0038F288, message);
}

void func_0013C258(void)
{
    printf(inv_VLG_0038F298, inv_VLG_00398C90, inv_VLG_00398C9C);
}

void func_0013C270(void)
{
}

void func_0013C278(ReadBuf* buffer)
{
    buffer->size = 0x50000;
    buffer->put = 0;
    buffer->count = 0;
}

void func_0013C290(ReadBuf* buffer)
{
}

s32 func_0013C298(ReadBuf* buffer, u8** data)
{
    s32 size = buffer->size - buffer->count;

    if (size != 0) {
        *data = buffer->data + buffer->put;
    }
    return size;
}

void func_0013C2C8(ReadBuf* buffer, s32 size)
{
    s32 room = buffer->size - buffer->count;

    if (size < room) {
        room = size;
    }
    buffer->put = (buffer->put + room) % buffer->size;
    buffer->count += room;
}

s32 func_0013C310(ReadBuf* buffer, u8** data)
{
    if (buffer->count != 0) {
        *data = buffer->data + (buffer->put - buffer->count + buffer->size) % buffer->size;
    }
    return buffer->count;
}

s32 func_0013C360(ReadBuf* buffer, s32 size)
{
    s32 n = buffer->count;

    if (size < n) {
        n = size;
    }
    buffer->count -= n;
    return n;
}

s32 func_0013C388(void* mpeg, MpegCbData* packet, ReadBuf* buffer)
{
    u8* data0;
    s32 size0;
    u8* data1;
    s32 size1;
    u8* data = packet->data;
    u32 size = packet->size;
    u32 first = buffer->data + buffer->size - data;
    u32 second;
    s32 copied;

    if (size < first) {
        first = size;
    }
    second = size - first;
    func_0013CB50(&D_003365A0, &data0, &size0, &data1, &size1);
    copied = func_0013C510((u8*) (((u32) data0 & 0x0FFFFFFF) | 0x20000000), size0,
                           (u8*) (((u32) data1 & 0x0FFFFFFF) | 0x20000000), size1, data, first, buffer->data, second);
    if (copied > 0 && !func_0013CBC8(&D_003365A0, packet->pts, packet->dts, data0, copied)) {
        func_0013C248(inv_VLG_0038F4B8);
    }
    func_0013CB58(&D_003365A0, copied);
    return copied > 0;
}

s32 func_0013C4A8(void* mpeg, MpegCbData* packet, ReadBuf* buffer)
{
    u8* dest0;
    s32 room0;
    u8* dest1;
    s32 room1;
    u8* src0 = packet->data + 4;
    s32 size0;
    s32 size1;
    s32 length;

    if (src0 >= buffer->data + buffer->size) {
        src0 -= buffer->size;
    }
    length = packet->size - 4;
    size0 = MPEG_MIN(buffer->data + buffer->size - src0, length);
    size1 = length - size0;
    return func_0013C510(dest0, room0, dest1, room1, src0, size0, buffer->data, size1) > 0;
}

s32 func_0013C510(u8* dest0, s32 room0, u8* dest1, s32 room1, u8* src0, s32 size0, u8* src1, s32 size1)
{
    s32 rest;

    if (room0 + room1 < size0 + size1) {
        return 0;
    }
    if (size0 >= room0) {
        memcpy(dest0, src0, room0);
        memcpy(dest1, src0 + room0, size0 - room0);
        memcpy(dest1 + size0 - room0, src1, size1);
    } else {
        rest = room0 - size0;
        if (size1 >= rest) {
            memcpy(dest0, src0, size0);
            memcpy(dest0 + size0, src1, rest);
            memcpy(dest1, src1 + room0 - size0, size1 - rest);
        } else {
            memcpy(dest0, src0, size0);
            memcpy(dest0 + size0, src1, size1);
        }
    }
    return size0 + size1;
}

s32 func_0013C648(StrFile* file, char* name)
{
    char path[0x100];
    char device[0x40];
    u8 mode[3];
    char* colon = index(name, ':');
    char* suffix;

    if (colon != NULL) {
        s32 length = colon - name;

        strncpy(device, name, length);
        colon++;
        device[length] = '\0';
        if (strcmp(device, "cdrom0") == 0) {
            s32 count;
            s32 i;

            count = strlen(colon);
            file->isCd = 1;
            for (i = 0; i < count; i++) {
                if (colon[i] == '/') {
                    colon[i] = '\\';
                }
                colon[i] = MPEG_TOUPPER(colon[i]);
            }
            suffix = index(name, ';') ? "" : ";1";
            sprintf(path, "%s%s", colon, suffix);
        } else {
            file->isCd = 0;
            sprintf(path, "%s:%s", device, colon);
        }
    } else {
        strcpy(device, "host0");
        file->isCd = 0;
        sprintf(path, "%s:%s", device, name);
    }
    printf(inv_VLG_0038F4D0, path);
    if (file->isCd) {
        if (!inv_VLG_00398CB8) {
            inv_VLG_00398CB8 = 1;
        }
        file->iopBuffer = sceSifAllocIopHeap(0x28010);
        sceCdStInit(0x50, 5, ((u32) file->iopBuffer + 0xF) / 16 * 16);
        if (!sceCdSearchFile(&file->lsn, path)) {
            printf(inv_VLG_0038F4E0, path);
            return 0;
        }
        file->size = file->cdSize;
        mode[0] = 0;
        mode[1] = 0;
        mode[2] = 0;
        sceCdStStart(file->lsn, mode);
        return 1;
    } else {
        file->fd = sceOpen(path, 1);
        if (file->fd < 0) {
            printf(inv_VLG_0038F508, path);
            return 0;
        }
        file->size = sceLseek(file->fd, 0, 2);
        if (file->size < 0) {
            printf(inv_VLG_0038F528, path, file->size);
            sceClose(file->fd);
            return 0;
        }
        if (sceLseek(file->fd, 0, 0) < 0) {
            printf(inv_VLG_0038F548, path);
            sceClose(file->fd);
            return 0;
        }
        return 1;
    }
}

s32 func_0013C928(StrFile* file)
{
    if (file->isCd) {
        sceCdStStop();
        sceSifFreeIopHeap(file->iopBuffer);
    } else {
        sceClose(file->fd);
    }
    return 1;
}

s32 func_0013C978(StrFile* file, u8* data, s32 size)
{
    u32 error;

    if (file->isCd) {
        return sceCdStRead(size >> 11, (u32*) data, 1, &error) << 11;
    }
    return sceRead(file->fd, data, size);
}

void func_0013C9B8(const char* module)
{
    /* "\0" keeps it apart from the "" above (they came from two files) */
    while (sceSifLoadModule(module, 0, "\0") < 0) {
        printf(inv_VLG_0038F560, module);
    }
    printf(inv_VLG_0038F578, module);
}

s32 func_0013CA28(VideoDec* decoder, void* work, s32 workSize, u8* buffer, u8* data, s32 sectors, TimeStamp* stamps, s32 stampCount)
{
    sceMpegCreate(decoder, work, workSize);
    sceMpegAddCallback(decoder, 0, func_0013CFB8, NULL);
    sceMpegAddCallback(decoder, 1, func_0013CFE0, NULL);
    sceMpegAddCallback(decoder, 2, func_0013D010, NULL);
    sceMpegAddCallback(decoder, 3, func_0013D038, NULL);
    sceMpegAddCallback(decoder, 5, func_0013D060, NULL);
    func_0013CB60(decoder);
    func_0013DD08((AudioDec*) decoder->pts, buffer, data, sectors, stamps, stampCount);
    return 1;
}

void func_0013CB28(void* decoder)
{
    func_001CDA78(decoder);
}

s32 func_0013CB30(VideoDec* decoder, s32 type, s32 channel, s32 (*callback)(), void* data)
{
    func_001D2090(decoder, type, channel, callback, data);
    return 1;
}

void func_0013CB50(VideoDec* decoder, u8** data0, s32* size0, u8** data1, s32* size1)
{
    func_0013DEE0((AudioDec*) decoder->pts, data0, size0, data1, size1);
}

void func_0013CB58(VideoDec* decoder, s32 size)
{
    func_0013DFD0((AudioDec*) decoder->pts, size);
}

void func_0013CB60(VideoDec* decoder)
{
    decoder->mode = 0;
}

s32 func_0013CB68(VideoDec* decoder)
{
    func_0013E630((AudioDec*) decoder->pts);
    func_001CD958(decoder);
    return 1;
}

void func_0013CBA0(VideoDec* decoder)
{
    decoder->mode = 1;
}

s32 func_0013CBB0(VideoDec* decoder)
{
    return decoder->mode;
}

s32 func_0013CBB8(VideoDec* decoder, s32 mode)
{
    s32 old = decoder->mode;

    decoder->mode = mode;
    return old;
}

s32 func_0013CBC8(VideoDec* decoder, u64 header0, u64 header1, u8* end, s32 pts)
{
    TimeStamp stamp;

    stamp.pts = header0;
    stamp.dts = header1;
    stamp.position = end - *(u8**) decoder->pts;
    stamp.size = pts;
    return func_0013E8C0((AudioDec*) D_003365E8, &stamp);
}

s32 func_0013CC08(VideoDec* decoder)
{
    return func_0013E6C8((AudioDec*) decoder->pts);
}

s32 func_0013CC28(VideoDec* decoder)
{
    u8* data0;
    s32 size0;
    u8* data1;
    s32 size1;

    func_0013CB50(decoder, &data0, &size0, &data1, &size1);
    return size0 + size1;
}

s32 func_0013CC60(VideoDec* decoder)
{
    u8 sequenceEnd[4] = { 0x00, 0x00, 0x01, 0xB7 };
    u8* data0;
    s32 size0;
    u8* data1;
    s32 size1;
    s32 copied;

    func_0013CB50(decoder, &data0, &size0, &data1, &size1);
    if (size0 + size1 < 4) {
        return 0;
    }
    copied = func_0013D0A8((u8*) (((u32) data0 & 0x0FFFFFFF) | 0x20000000), size0,
                           (u8*) (((u32) data1 & 0x0FFFFFFF) | 0x20000000), size1, sequenceEnd, 4, NULL, 0);
    func_0013CB58(&D_003365A0, copied);
    func_0013E718((AudioDec*) decoder->pts);
    if (decoder->mode == 0) {
        decoder->mode = 2;
    }
    return 1;
}

s32 func_0013CD30(VideoDec* decoder)
{
    s32 result = 0;

    if (func_0013CC08(decoder) == 0) {
        result = func_001CDAC0(decoder) != 0;
    }
    return result;
}

void func_0013CD78(VideoDec* decoder)
{
    func_0013DD80((AudioDec*) decoder->pts);
    func_0013D238(&D_00336558);
    func_0013CDE8(decoder);
    while (D_00336558.count != 0) {
    }
    func_0013CBB8(decoder, 3);
}

s32 func_0013CDE8(VideoDec* decoder)
{
    s32 result = 1;
    u8* picture;
    s32 width;
    s32 height;
    s32 i;

    while (!gu_sceMpegIsEnd(decoder)) {
        if (func_0013CBB0(decoder) == 1) {
            result = -1;
            printf(inv_VLG_0038F588);
            break;
        }
        while ((picture = func_0013D2E0((VideoOutBuf*) &D_00336558)) == NULL) {
            func_0013BEE8();
        }
        if (sceMpegGetPicture(decoder, picture, 0x654) < 0) {
            func_0013C248(inv_VLG_0038F5A0);
        }
        if (decoder->frameCount == 0) {
            width = decoder->width;
            height = decoder->height;
            for (i = 0; i < ((VideoOutBuf*) &D_00336558)->size; i++) {
                func_0013D618(((VideoOutBuf*) &D_00336558)->frames + i * VIDEO_FRAME_SIZE + 0x40,
                              ((VideoOutBuf*) &D_00336558)->tags + i * 0x195000, 0, width, height);
                func_0013D618(((VideoOutBuf*) &D_00336558)->frames + i * VIDEO_FRAME_SIZE + 0x26740,
                              ((VideoOutBuf*) &D_00336558)->tags + i * 0x195000, 1, width, height);
            }
        }
        func_0013D260((VideoOutBuf*) &D_00336558);
        func_0013BEE8();
    }
    sceMpegReset(decoder);
    return result;
}

s32 func_0013CFB8(void* mpeg, MpegCbData* data)
{
    printf("%s\n", data->mpeg);
    return 1;
}

volatile s32 inv_VLG_00398D04 = 0;
volatile s32 inv_VLG_00398D08 = 0;
s32 inv_VLG_00398D0C = 0;
volatile s32 inv_VLG_00398D10 = 0;
volatile s32 inv_VLG_00398D14 = 0;

s32 func_0013CFE0(void)
{
    func_0013BEE8();
    func_0013E020((AudioDec*) D_003365E8);
    return 1;
}

s32 func_0013D010(void)
{
    func_0013E210((AudioDec*) D_003365E8);
    return 1;
}

s32 func_0013D038(void)
{
    func_0013E310((AudioDec*) D_003365E8);
    return 1;
}

s32 func_0013D060(void* unused, u8* out)
{
    TimeStamp stamp;

    func_0013E9D0((AudioDec*) D_003365E8, &stamp);
    ((u64*) (out + 8))[0] = stamp.pts;
    ((u64*) (out + 8))[1] = stamp.dts;
    return 1;
}

/* the same copy as func_0013C510: the sample has it in two files */
s32 func_0013D0A8(u8* dest0, s32 room0, u8* dest1, s32 room1, u8* src0, s32 size0, u8* src1, s32 size1)
{
    s32 rest;

    if (room0 + room1 < size0 + size1) {
        return 0;
    }
    if (size0 >= room0) {
        memcpy(dest0, src0, room0);
        memcpy(dest1, src0 + room0, size0 - room0);
        memcpy(dest1 + size0 - room0, src1, size1);
    } else {
        rest = room0 - size0;
        if (size1 >= rest) {
            memcpy(dest0, src0, size0);
            memcpy(dest0 + size0, src1, rest);
            memcpy(dest1, src1 + room0 - size0, size1 - rest);
        } else {
            memcpy(dest0, src0, size0);
            memcpy(dest0 + size0, src1, size1);
        }
    }
    return size0 + size1;
}

void func_0013D1E0(VideoOutBuf* buffer, u8* tags, u8* frames, s32 size)
{
    s32 i;

    buffer->count = 0;
    buffer->tags = tags;
    buffer->frames = frames;
    buffer->size = size;
    buffer->put = 0;
    for (i = 0; i < size; i++) {
        *(s32*) (buffer->frames + i * VIDEO_FRAME_SIZE) = 0;
    }
}

void func_0013D230(VideoOutBuf* buffer)
{
}

void func_0013D238(Counter* counter)
{
    counter->count = 0;
    counter->unk08 = 0;
}

s32 func_0013D248(Counter* counter)
{
    s32 limit = counter->limit;

    return counter->count == limit;
}

void func_0013D260(VideoOutBuf* buffer)
{
    u32 mask = 0x10000;
    u8* frames = buffer->frames;
    u32 status;

    do {
        __asm__ volatile("di");
        __asm__ volatile("sync.p");
        __asm__ volatile("mfc0 %0, $12" : "=r"(status));
    } while (status & mask);
    *(s32*) (frames + buffer->put * VIDEO_FRAME_SIZE) = 2;
    buffer->count++;
    buffer->put = (buffer->put + 1) % buffer->size;
    MPEG_EI();
}

u8* func_0013D2E0(VideoOutBuf* buffer)
{
    return func_0013D248((Counter*) buffer) ? NULL : buffer->put * VIDEO_TAGS_SIZE + buffer->tags;
}

s32 func_0013D328(Counter* counter)
{
    return counter->count == 0;
}

u8* func_0013D338(VideoOutBuf* buffer)
{
    return func_0013D328((Counter*) buffer)
               ? NULL
               : ((buffer->put - buffer->count + buffer->size) % buffer->size) * VIDEO_FRAME_SIZE + buffer->frames;
}

void func_0013D3A0(Counter* counter)
{
    if (counter->count > 0) {
        counter->count--;
    }
}

void func_0013D3C0(s32 red, s32 green, s32 blue, s32 width, s32 height)
{
    u64 spriteTag[2] = { 0x1000000000008000, 0xE };
    MpegGifPacket packet;
    u128* buffer;
    void* channel;

    buffer = memalign(0x60, 0x10);
    channel = sceDmaGetChan(2);
    *(u128*) &unk_378750.giftag0 = 0;
    unk_378750.giftag0.NLOOP = 8;
    unk_378750.giftag0.EOP = 1;
    unk_378750.giftag0.NREG = 1;
    unk_378750.giftag0.REGS0 = 0xE;
    sceGsSetDefDrawEnv(&unk_378750.draw0, 0, width, ((height / 2 + 31) / 32 + (height + 31) / 32) * 64, 0, 0);
    unk_378750.draw0.xyoffset1 = 0;
    FlushCache(0);
    sceGsSyncPath(0, 0);
    sceGsPutDrawEnv(&unk_378750.giftag0);
    sceGifPkInit(&packet, buffer);
    sceGifPkReset(&packet);
    sceGifPkEnd(&packet, 0, 0, 0);
    sceGifPkOpenGifTag(&packet, *(u128*) spriteTag);
    sceGifPkAddGsAD(&packet, 0x00, 6);
    sceGifPkAddGsAD(&packet, 0x01, MPEG_GS_SET_RGBAQ(red, green, blue, 0, 0));
    sceGifPkAddGsAD(&packet, 0x05, MPEG_GS_SET_XYZ(0, 0, 0));
    sceGifPkAddGsAD(&packet, 0x05, MPEG_GS_SET_XYZ(0x2D00, 0xB400, 0));
    sceGifPkCloseGifTag(&packet);
    sceGifPkTerminate(&packet);
    FlushCache(0);
    sceGsSyncPath(0, 0);
    sceDmaSend(channel, packet.base);
    sceGsSyncPath(0, 0);
    freemem(buffer);
}

void func_0013D618(u8* tags, u8* image, s32 field, s32 width, s32 height)
{
    MpegRect rect;
    MpegGifPacket packet;
    u64 imageTag[2] = { 0x1000000000000000, 0xE };
    u64 spriteTag[2] = { 0x1000000000008000, 0xE };
    s32 columns = width >> 4;
    s32 rows = height >> 4;
    s32 i;
    s32 j;
    u64* tag;
    u32 direction = 0;

    sceGifPkInit(&packet, (u128*) (((u32) tags & 0x0FFFFFFF) | 0x20000000));
    sceGifPkReset(&packet);
    if (field == 0) {
        sceGifPkCnt(&packet, 0, 0, 0);
        sceGifPkOpenGifTag(&packet, *(u128*) imageTag);
        sceGifPkAddGsAD(&packet, 0x50, MPEG_GS_SET_BITBLTBUF(0, 0, 0, 0x1B00, 12, 0));
        sceGifPkAddGsAD(&packet, 0x52, MPEG_GS_SET_TRXREG(16, 16));
        sceGifPkCloseGifTag(&packet);
        for (i = 0; i < columns; i++) {
            for (j = 0; j < rows; j++) {
                sceGifPkCnt(&packet, 0, 0, 0);
                sceGifPkOpenGifTag(&packet, *(u128*) imageTag);
                sceGifPkAddGsAD(&packet, 0x51, MPEG_GS_SET_TRXPOS(0, 0, i * 16, j * 16, direction));
                sceGifPkAddGsAD(&packet, 0x53, MPEG_GS_SET_TRXDIR(0));
                sceGifPkCloseGifTag(&packet);
                tag = (u64*) sceGifPkReserve(&packet, 4);
                tag[0] = MPEG_GIF_SET_TAG(0x40, 0, 0, 0, 2, 0);
                tag[1] = 0;
                sceGifPkRef(&packet, (u128*) ((u32) image & 0x0FFFFFFF), 0x40, 0, 0, 0);
                image += 0x400;
            }
        }
    }
    rect.u = 8;
    rect.v = 8;
    rect.width = width << 4;
    rect.height = height << 4;
    rect.x = 0x6C00;
    rect.y = 0x7880;
    rect.xWidth = 0x2800;
    rect.yHeight = 0xF00;
    sceGifPkEnd(&packet, 0, 0, 0);
    sceGifPkOpenGifTag(&packet, *(u128*) spriteTag);
    sceGifPkAddGsAD(&packet, 0x3F, 0);
    sceGifPkAddGsAD(&packet, 0x14, 0x60);
    sceGifPkAddGsAD(&packet, 0x06, 0xAA8031B00);
    sceGifPkAddGsAD(&packet, 0x00, 0x116);
    sceGifPkAddGsAD(&packet, 0x03, MPEG_GS_SET_UV(rect.u, rect.v));
    sceGifPkAddGsAD(&packet, 0x05, MPEG_GS_SET_XYZ(rect.x, rect.y, 0));
    sceGifPkAddGsAD(&packet, 0x03, MPEG_GS_SET_UV(rect.u + rect.width, rect.v + rect.height));
    sceGifPkAddGsAD(&packet, 0x05, MPEG_GS_SET_XYZ(rect.x + rect.xWidth, rect.y + rect.yHeight, 0));
    sceGifPkCloseGifTag(&packet);
    sceGifPkTerminate(&packet);
}

s32 func_0013D988(s32 cause)
{
    void* gif = sceDmaGetChan(2);
    u8* frame;

    inv_VLG_00398D10 = (*(volatile u64*) 0x12001000 >> 13) & 1;
    if (inv_VLG_00398D04) {
        inv_VLG_00398D08++;
        inv_VLG_00398D14 = sceGsSyncPath(1, 0);
        if (inv_VLG_00398D14 == 0) {
            frame = func_0013D338((VideoOutBuf*) &D_00336558);
            if (frame == NULL) {
                inv_VLG_00398CAC++;
                MPEG_EI();
                return 0;
            }
            sceGsSetHalfOffset((void*) (((u32) ((inv_VLG_00398D10 & 1) ? D_0037DBA0 : qword_3787B0) & 0x0FFFFFFF) |
                                        0x20000000),
                               0x800, 0x800, inv_VLG_00398D10 ^ 1);
            if (inv_VLG_00398D10 == 0 && *(s32*) frame == 2) {
                func_001C2DA8(&unk_378750, 0);
                sceGsSyncPath(0, 0);
                sceDmaSend(gif, frame + 0x40);
                *(s32*) frame = 1;
            } else if (inv_VLG_00398D10 == 1 && *(s32*) frame == 1) {
                func_001C2DA8(&unk_378750, 1);
                sceGsSyncPath(0, 0);
                sceDmaSend(gif, frame + 0x26740);
                *(s32*) frame = 0;
                inv_VLG_00398D0C = 1;
            }
        }
    }
    MPEG_EXIT_HANDLER();
    return 0;
}

s32 func_0013DB38(s32 channel)
{
    if (inv_VLG_00398D0C) {
        func_0013D3A0(&D_00336558);
        inv_VLG_00398D0C = 0;
    }
    MPEG_EXIT_HANDLER();
    return 0;
}

void func_0013DB70(s32 field)
{
    while (sceGsSyncV(0) == field) {
    }
    inv_VLG_00398D04 = 1;
    inv_VLG_00398CAC = 0;
    inv_VLG_00398D08 = 0;
}

void func_0013DBB0(void)
{
    inv_VLG_00398D04 = 0;
    inv_VLG_00398CAC = 0;
}

s32 func_0013DBC0(AudioDec* audio, u32 address)
{
    if (address == (((audio->sectors << 4) + (u32) audio->uncached + 0x10) & 0x0FFFFFFF)) {
        return 0;
    }
    return (address - (u32) audio->buffer) >> 11;
}

void func_0013DC00(u32 chcr)
{
    MPEG_DI();
    *(volatile u32*) 0x1000F590 = *(volatile u32*) 0x1000F520 | 0x10000;
    *(volatile u32*) 0x1000B000 = chcr;
    *(volatile u32*) 0x1000F590 = *(volatile u32*) 0x1000F520 & ~0x10000;
    MPEG_EI();
}

void func_0013DC70(u32 chcr)
{
    MPEG_DI();
    *(volatile u32*) 0x1000F590 = *(volatile u32*) 0x1000F520 | 0x10000;
    *(volatile u32*) 0x1000B400 = chcr;
    *(volatile u32*) 0x1000F590 = *(volatile u32*) 0x1000F520 & ~0x10000;
    MPEG_EI();
}

void func_0013DCE0(u64* tag, u32 address, u32 id, u32 qwc)
{
    *tag = ((u64) address << 32) | ((u64) id << 28) | qwc;
}

s32 func_0013DD08(AudioDec* audio, u8* buffer, u8* data, s32 sectors, TimeStamp* stamps, s32 stampCount)
{
    MpegSema sema;

    audio->buffer = buffer;
    audio->uncached = (u8*) (((u32) data & 0x0FFFFFFF) | 0x20000000);
    audio->bytes = sectors << 11;
    audio->stamps = stamps;
    audio->stampCount = stampCount;
    sema.init_count = 1;
    sema.max_count = 1;
    audio->sectors = sectors;
    audio->sema = CreateSema(&sema);
    func_0013DD80(audio);
    audio->unk48 = 0;
    return 1;
}

s32 func_0013DD80(AudioDec* audio)
{
    s32 i;

    audio->unk44 = 1;
    audio->start = 0;
    audio->used = 0;
    audio->partial = 0;
    audio->stampUsed = 0;
    audio->stampPut = 0;
    for (i = 0; i < audio->stampCount; i++) {
        audio->stamps[i].pts = -1;
        audio->stamps[i].dts = -1;
        audio->stamps[i].position = 0;
        audio->stamps[i].size = 0;
    }
    for (i = 0; i < audio->sectors; i++) {
        func_0013DCE0((u64*) (audio->uncached + i * 16), (i * 0x800 + (u32) audio->buffer) & 0x0FFFFFFF, 3, 0x80);
    }
    func_0013DCE0((u64*) (audio->uncached + i * 16), (u32) audio->uncached & 0x0FFFFFFF, 2, 0);
    *(volatile u32*) 0x1000B420 = 0;
    *(volatile u32*) 0x1000B410 = (u32) audio->buffer & 0x0FFFFFFF;
    *(volatile u32*) 0x1000B430 = (u32) audio->uncached & 0x0FFFFFFF;
    func_0013DC70(5);
    return 1;
}

void func_0013DEE0(AudioDec* audio, u8** data0, s32* size0, u8** data1, s32* size1)
{
    s32 position;
    s32 free;
    s32 reserved;

    WaitSema(audio->sema);
    reserved = audio->used + 2;
    free = (audio->sectors - reserved) * 0x800 - audio->partial;
    position = ((audio->start + audio->used) * 0x800 + audio->partial) % audio->bytes;
    if (audio->bytes - position >= free) {
        *data0 = audio->buffer + position;
        *size0 = free;
        *data1 = NULL;
        *size1 = 0;
    } else {
        *data0 = audio->buffer + position;
        *size0 = audio->bytes - position;
        *data1 = audio->buffer;
        *size1 = free - (audio->bytes - position);
    }
    SignalSema(audio->sema);
}

void func_0013DFD0(AudioDec* audio, s32 size)
{
    WaitSema(audio->sema);
    audio->partial += size;
    audio->unk48 += size;
    SignalSema(audio->sema);
}

s32 func_0013E020(AudioDec* audio)
{
    s32 restart = 0;
    u32 chcr;
    s32 consumed;
    s32 end;
    s32 last;
    s32 back;
    s32 first;
    s32 tag;
    s32 count;
    s32 i;

    WaitSema(audio->sema);
    if (audio->unk44 == 0) {
        func_0013C248("DMA ADD not active\n");
        return 0;
    }
    func_0013DC70(5);
    chcr = *(volatile u32*) 0x1000B400;
    consumed = (func_0013DBC0(audio, *(volatile u32*) 0x1000B410) + audio->sectors - audio->start) % audio->sectors;
    audio->start = (audio->start + consumed) % audio->sectors;
    audio->used -= consumed;
    end = audio->start + audio->used;
    first = end % audio->sectors;
    count = audio->partial / 0x800;
    audio->partial -= count * 0x800;
    if (count > 0) {
        s32 previous;

        back = audio->sectors - 1;
        previous = (end + back) % audio->sectors;

        func_0013DCE0((u64*) (audio->uncached + previous * 16), (u32) (audio->buffer + previous * 0x800), 3, 0x80);
        restart = 1;
    }
    last = first;
    for (i = 0; i < count; i++) {
        /* the last tag ends the chain */
        tag = (i == count - 1) ? 0 : 3;
        func_0013DCE0((u64*) (audio->uncached + last * 16), (u32) (audio->buffer + last * 0x800), tag, 0x80);
        last = (last + 1) % audio->sectors;
    }
    audio->used += count;
    if (audio->used != 0) {
        if (restart) {
            chcr = (chcr & 0x0FFFFFFF) | 0x30000000;
        }
        func_0013DC70(chcr | 0x100);
    }
    SignalSema(audio->sema);
    return 1;
}

s32 func_0013E210(AudioDec* audio)
{
    WaitSema(audio->sema);
    audio->unk44 = 0;
    func_0013DC70(5);
    audio->toIpuMadr = *(volatile u32*) 0x1000B410;
    audio->toIpuTadr = *(volatile u32*) 0x1000B430;
    audio->toIpuQwc = *(volatile u32*) 0x1000B420;
    audio->toIpuChcr = *(volatile u32*) 0x1000B400;
    while (*(volatile u32*) 0x10002010 & 0xF0) {
    }
    func_0013DC00(0);
    audio->fromIpuMadr = *(volatile u32*) 0x1000B010;
    audio->fromIpuQwc = *(volatile u32*) 0x1000B020;
    audio->fromIpuChcr = *(volatile u32*) 0x1000B000;
    audio->ipuBp = *(volatile u32*) 0x10002020;
    audio->ipuCtrl = *(volatile u32*) 0x10002010;
    SignalSema(audio->sema);
    return 1;
}

s32 func_0013E310(AudioDec* audio)
{
    u32 bp = audio->ipuBp;
    s32 offset = bp & 0x7F;
    s32 fifo = ((bp >> 16) & 3) + ((bp >> 8) & 0xF);
    u32 madr = audio->toIpuMadr - fifo * 16;
    u32 qwc = audio->toIpuQwc + fifo;
    u32 chcr = audio->toIpuChcr | 0x100;
    u32 tadr;
    s32 id;
    s32 cur;
    s32 back;

    tadr = audio->toIpuTadr;
    WaitSema(audio->sema);
    if (madr < (u32) audio->buffer) {
        s32 bytes = audio->sectors << 11;

        qwc = ((u32) audio->buffer - madr) >> 4;
        tadr = (u32) audio->uncached & 0x0FFFFFFF;
        madr += bytes;
        id = 0;
        if (audio->toIpuMadr != (u32) audio->buffer) {
            id = (audio->toIpuMadr == (u32) audio->buffer + bytes) ? 0 : 3;
        }
        chcr = (audio->toIpuChcr & 0x0FFFFFFF) | (id << 28) | 0x100;
        if ((audio->sectors - audio->start) % audio->sectors < 0 ||
            (audio->sectors - audio->start) % audio->sectors >= audio->used) {
            audio->start = audio->sectors - 1;
            audio->used++;
        }
    } else {
        cur = func_0013DBC0(audio, audio->toIpuMadr);
        back = func_0013DBC0(audio, madr);
        if (cur != back) {
            qwc = ((u32) audio->buffer + (cur << 11) - madr) >> 4;
            tadr = ((cur << 4) + (u32) audio->uncached) & 0x0FFFFFFF;
            id = ((u32) audio->buffer + (audio->toIpuMadr - (u32) audio->buffer) % (u32) (audio->sectors << 11) ==
                  (u32) audio->buffer + ((audio->start + audio->used) % audio->sectors) * 0x800)
                     ? 0
                     : 3;
            chcr = (audio->toIpuChcr & 0x0FFFFFFF) | (id << 28) | 0x100;
            if ((back + audio->sectors - audio->start) % audio->sectors < 0 ||
                (back + audio->sectors - audio->start) % audio->sectors >= audio->used) {
                audio->start = back;
                audio->used++;
            }
        }
    }
    if (audio->fromIpuMadr != 0 && audio->fromIpuQwc != 0) {
        *(volatile u32*) 0x1000B010 = audio->fromIpuMadr;
        *(volatile u32*) 0x1000B020 = audio->fromIpuQwc;
        func_0013DC00(audio->fromIpuChcr | 0x100);
    }
    if (audio->used != 0) {
        while (*(volatile s32*) 0x10002010 < 0) {
        }
        *(volatile u32*) 0x10002000 = offset;
        while (*(volatile s32*) 0x10002010 < 0) {
        }
    }
    *(volatile u32*) 0x1000B410 = madr;
    *(volatile u32*) 0x1000B430 = tadr;
    *(volatile u32*) 0x1000B420 = qwc;
    if (audio->used != 0) {
        func_0013DC70(chcr);
    }
    *(volatile u32*) 0x10002010 = audio->ipuCtrl;
    audio->unk44 = 1;
    SignalSema(audio->sema);
    return 1;
}

s32 func_0013E630(AudioDec* audio)
{
    func_0013DC70(5);
    *(volatile u32*) 0x1000B420 = 0;
    *(volatile u32*) 0x1000B410 = 0;
    *(volatile u32*) 0x1000B430 = 0;
    DeleteSema(audio->sema);
    return 1;
}

s32 func_0013E688(AudioDec* audio)
{
    s32 value;

    WaitSema(audio->sema);
    value = audio->unk44;
    SignalSema(audio->sema);
    return value;
}

s32 func_0013E6C8(AudioDec* audio)
{
    s32 size;

    WaitSema(audio->sema);
    size = (audio->used << 11) + audio->partial;
    SignalSema(audio->sema);
    return size;
}

void func_0013E718(AudioDec* audio)
{
    WaitSema(audio->sema);
    audio->partial = (audio->partial + 0x7FF) / 0x800 * 0x800;
    SignalSema(audio->sema);
}

static inline s32 MPEG_Distance(s32 a, s32 b, s32 size)
{
    return (a + size - b) % size;
}

s32 func_0013E768(AudioDec* audio, TimeStamp* stamp)
{
    s32 overlap = 1;
    s32 index = (audio->stampPut - audio->stampUsed + audio->stampCount) % audio->stampCount;
    s32 bytes = audio->sectors << 11;
    TimeStamp* old;

    if (audio->stampUsed > 0) {
        while (overlap) {
            old = &audio->stamps[index];
            if (old->size == 0) {
                break;
            }
            if (stamp->size == 0) {
                break;
            }
            if (MPEG_Distance(old->position, stamp->position, bytes) < stamp->size) {
                s32 cut = MPEG_MIN(stamp->position + stamp->size - old->position, old->size);

                old->position = (old->position + cut) % bytes;
                old->size -= cut;
                if (old->size == 0) {
                    if (old->pts >= 0) {
                        old->pts = -1;
                        old->dts = -1;
                        old->position = 0;
                        old->size = 0;
                    }
                    audio->stampUsed = MPEG_MAX(audio->stampUsed - 1, 0);
                }
            } else {
                overlap = 0;
            }
            index = (index + 1) % audio->stampCount;
        }
    }
    return 0;
}

s32 func_0013E8C0(AudioDec* audio, TimeStamp* stamp)
{
    s32 added = 0;

    WaitSema(audio->sema);
    if (audio->stampUsed < audio->stampCount) {
        func_0013E768(audio, stamp);
        if (stamp->pts >= 0 || stamp->dts >= 0) {
            audio->stamps[audio->stampPut].pts = stamp->pts;
            audio->stamps[audio->stampPut].dts = stamp->dts;
            audio->stamps[audio->stampPut].position = stamp->position;
            audio->stamps[audio->stampPut].size = stamp->size;
            audio->stampUsed++;
            audio->stampPut = (audio->stampPut + 1) % audio->stampCount;
        }
        added = 1;
    }
    SignalSema(audio->sema);
    return added;
}

s32 func_0013E9D0(AudioDec* audio, TimeStamp* stamp)
{
    s32 found = 0;
    u32 address = *(volatile u32*) 0x1000B410;
    u32 bp = *(volatile u32*) 0x10002020;
    s32 offset = audio->ipuBp & 0x7F;
    s32 bytes = audio->sectors << 11;
    s32 count;
    s32 index;
    s32 i;
    s32 position;
    s32 put;

    address -= (((bp >> 16) & 3) + ((bp >> 8) & 0xF)) * 16;
    WaitSema(audio->sema);
    stamp->pts = -1;
    stamp->dts = -1;
    address += offset >> 3;
    address += bytes;
    position = (address - (u32) audio->buffer) % bytes;
    count = audio->stampUsed;
    put = audio->stampPut;
    for (i = 0; i < count && !found; i++) {
        index = (put - count + audio->stampCount + i) % audio->stampCount;
        if ((position + bytes - audio->stamps[index].position) % bytes < audio->stamps[index].size) {
            found = 1;
            stamp->pts = audio->stamps[index].pts;
            stamp->dts = audio->stamps[index].dts;
            audio->stamps[index].pts = -1;
            audio->stamps[index].dts = -1;
            audio->stampUsed -= MPEG_MIN(audio->stampUsed, 1);
        }
    }
    SignalSema(audio->sema);
    return 1;
}
