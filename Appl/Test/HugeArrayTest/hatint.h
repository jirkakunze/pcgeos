/* Private interfaces shared by the test application modules. */
#ifndef HAT_INTERNAL_H
#define HAT_INTERNAL_H

#include <geos.h>
#include <heap.h>
#include <file.h>
#include <geode.h>
#include <resource.h>
#include <library.h>
#include <lmem.h>
#include <vm.h>
#include <hugearr.h>
#include <ec.h>
#include <stdarg.h>
#include <Ansi/stdio.h>
#include <Ansi/string.h>

/* vsprintf has no limit: keep log lines well below HAT_LINE_BUF. */
#define HAT_LINE_BUF    160
#define HAT_LOG_NAME    "HATEST.TXT"

/* Start of each data block; the kernel does not export this structure to C. */
typedef struct {
    LMemBlockHeader     HAB_header;
    VMBlockHandle       HAB_next;
    VMBlockHandle       HAB_prev;
    VMBlockHandle       HAB_dir;
} HATBlock;

/* Processor flags */
#define HAT_FLAG_CARRY  0x0001
#define HAT_FLAG_ZERO   0x0040
#define HAT_FLAG_SIGN   0x0080
#define HAT_FLAG_INT    0x0200
#define HAT_FLAG_OVER   0x0800
/* Carry, parity, aux, zero, sign, interrupt, direction and overflow */
#define HAT_FLAG_MASK   0x0ED5

/* Values that HATUnlockProbe loads before the call, see hatprobe.asm. */
#define HAT_REG_AX      0x1A2B
#define HAT_REG_BX      0x2B3C
#define HAT_REG_CX      0x3C4D
#define HAT_REG_DX      0x4D5E
#define HAT_REG_SI      0x5E6F
#define HAT_REG_DI      0x6F70
#define HAT_REG_BP      0x7081

/* Registers after the call; hatprobe.asm uses the same order. */
typedef struct {
    word        HR_es;
    word        HR_ds;
    word        HR_bp;
    word        HR_di;
    word        HR_si;
    word        HR_dx;
    word        HR_cx;
    word        HR_bx;
    word        HR_ax;
    word        HR_flags;
} HATRegs;

/* Call HugeArrayUnlock with known registers and return the registers after it. */
extern void _far _pascal
HATUnlockProbe(word blockSeg, word esSeg, word flagsIn, HATRegs *regsP);

void HATLogF(const char *fmt, ...);
void HATCheck(const char *nameP, Boolean ok);

void HATDoUnlockTests(VMFileHandle file);
void HATDoDataTests(VMFileHandle file, Boolean fixedSize);

#endif
