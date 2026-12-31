/* Tests of HugeArrayUnlock and HugeArrayUnlockDir: block state, registers and flags. */
#include "hatint.h"

#define HAT_ELEM_LEN    100
#define HAT_ELEM_COUNT  200

/* Array under test; one test run at a time. */
static VMFileHandle hatFile;
static VMBlockHandle hatArr;

/* A locked data block */
typedef struct {
    HATBlock    *HL_blockP;
    word        HL_seg;
    MemHandle   HL_mem;
    word        HL_count;
} HATLocked;

static void
HATLock(dword elemNum, HATLocked *lockedP)
{
    void    *elemP;
    word    size;

    lockedP->HL_count = HAL_COUNT(HugeArrayLock(hatFile, hatArr, elemNum,
                                                &elemP, &size));
    lockedP->HL_seg = PtrToSegment(elemP);
    lockedP->HL_blockP = (HATBlock *)((dword)lockedP->HL_seg << 16);
    lockedP->HL_mem = lockedP->HL_blockP->HAB_header.LMBH_handle;
}

/* Compare the lock count and the LMem flag of a block. */
static Boolean
HATBlockState(MemHandle mem, word lockCount, Boolean isLMem)
{
    word    info = MemGetInfo(mem, MGIT_FLAGS_AND_LOCK_COUNT);

    if (MGI_LOCK_COUNT(info) != lockCount ||
        ((MGI_TYPE_FLAGS(info) & HF_LMEM) != 0) != (isLMem != 0)) {
        HATLogF("      lock count %u, expected %u; LMem flag %s, expected %s",
                MGI_LOCK_COUNT(info), lockCount,
                (MGI_TYPE_FLAGS(info) & HF_LMEM) ? "set" : "clear",
                isLMem ? "set" : "clear");
        return FALSE;
    }
    return TRUE;
}

/* After the last unlock the first word of the block must be the VM chain link. */
static Boolean
HATCheckLink(VMBlockHandle block, MemHandle mem, VMBlockHandle next)
{
    MemHandle   lockedMem;
    word        link = *(word *)VMLock(hatFile, block, &lockedMem);

    VMUnlock(lockedMem);
    if (link != next || lockedMem != mem) {
        HATLogF("      block %04x: link %04x, expected %04x", block, link, next);
        return FALSE;
    }
    return TRUE;
}

/* All data blocks: last unlock (T1), unlock with two locks (T2), last block (T3). */
static void
HATTestBlocks(VMBlockHandle block)
{
    HATLocked       locked, second;
    HATRegs         regs;
    VMBlockHandle   next;
    dword           elemNum = 0;
    word            blocks = 0;
    Boolean         okOnce = TRUE, okTwice = TRUE, okEnd = FALSE;

    while (elemNum < HAT_ELEM_COUNT && block != 0) {
        /* One lock */
        HATLock(elemNum, &locked);
        next = locked.HL_blockP->HAB_next;
        if (!HATBlockState(locked.HL_mem, 1, TRUE)) okOnce = FALSE;
        HATUnlockProbe(locked.HL_seg, locked.HL_seg, HAT_FLAG_INT, &regs);
        if (!HATBlockState(locked.HL_mem, 0, FALSE)) okOnce = FALSE;
        if (!HATCheckLink(block, locked.HL_mem, next)) okOnce = FALSE;

        /* Two locks: the first unlock must not change the block */
        HATLock(elemNum, &locked);
        HATLock(elemNum, &second);
        HATUnlockProbe(locked.HL_seg, locked.HL_seg, HAT_FLAG_INT, &regs);
        if (!HATBlockState(locked.HL_mem, 1, TRUE)) okTwice = FALSE;
        if (second.HL_blockP->HAB_header.LMBH_handle != locked.HL_mem ||
            second.HL_blockP->HAB_next != next) okTwice = FALSE;
        HATUnlockProbe(second.HL_seg, second.HL_seg, HAT_FLAG_INT, &regs);
        if (!HATBlockState(locked.HL_mem, 0, FALSE)) okTwice = FALSE;
        if (!HATCheckLink(block, locked.HL_mem, next)) okTwice = FALSE;

        elemNum += locked.HL_count;
        blocks++;
        if (next == 0) okEnd = (elemNum == HAT_ELEM_COUNT);
        block = next;
    }
    HATCheck("T1 last unlock of a data block", okOnce && blocks > 1);
    HATCheck("T2 unlock of a block with two locks", okTwice && blocks > 1);
    HATCheck("T3 link of the last block is 0", okEnd);
}

/* The directory block uses the same unlock code; its link is the first data block. */
static VMBlockHandle
HATTestDirectory(void)
{
    void            *dirP;
    MemHandle       mem;
    VMBlockHandle   first;
    Boolean         ok;

    HugeArrayLockDir(hatFile, hatArr, &dirP);
    mem = ((HugeArrayDirectory *)dirP)->HAD_header.LMBH_handle;
    first = ((HugeArrayDirectory *)dirP)->HAD_data;
    ok = HATBlockState(mem, 1, TRUE);
    HugeArrayUnlockDir(dirP);
    if (!HATBlockState(mem, 0, FALSE)) ok = FALSE;
    if (!HATCheckLink(hatArr, mem, first)) ok = FALSE;
    HATCheck("T1 last unlock of the directory block", ok);
    return first;
}

static Boolean
HATRegsOk(const HATRegs *regsP, word dsSeg, word esSeg, word flags)
{
    if (regsP->HR_ax == HAT_REG_AX && regsP->HR_bx == HAT_REG_BX &&
        regsP->HR_cx == HAT_REG_CX && regsP->HR_dx == HAT_REG_DX &&
        regsP->HR_si == HAT_REG_SI && regsP->HR_di == HAT_REG_DI &&
        regsP->HR_bp == HAT_REG_BP && regsP->HR_ds == dsSeg &&
        regsP->HR_es == esSeg) {
        return TRUE;
    }
    HATLogF("      flags %04x: ax %04x bx %04x cx %04x dx %04x si %04x di %04x",
            flags, regsP->HR_ax, regsP->HR_bx, regsP->HR_cx, regsP->HR_dx,
            regsP->HR_si, regsP->HR_di);
    HATLogF("      bp %04x ds %04x (%04x) es %04x (%04x)", regsP->HR_bp,
            regsP->HR_ds, dsSeg, regsP->HR_es, esSeg);
    return FALSE;
}

/* Registers (T4) and flags (T5), for the last unlock and with a second lock. */
static void
HATTestRegisters(void)
{
    static const word flagsIn[6] = {
        HAT_FLAG_INT,
        HAT_FLAG_INT | HAT_FLAG_CARRY,
        HAT_FLAG_INT | HAT_FLAG_ZERO,
        HAT_FLAG_INT | HAT_FLAG_CARRY | HAT_FLAG_ZERO,
        HAT_FLAG_INT | HAT_FLAG_SIGN | HAT_FLAG_OVER,
        HAT_FLAG_INT | HAT_FLAG_CARRY | HAT_FLAG_SIGN
    };
    HATLocked   locked;
    HATRegs     regs;
    word        dgroupSeg = PtrToSegment(&hatFile);
    word        locks, n, k;
    Boolean     okRegs = TRUE, okFlags = TRUE;

    for (locks = 1; locks <= 2; locks++) {
        for (n = 0; n < 6; n++) {
            for (k = 0; k < locks; k++) HATLock(0, &locked);
            for (k = 0; k < locks; k++) {
                HATUnlockProbe(locked.HL_seg, dgroupSeg, flagsIn[n], &regs);
                if (!HATRegsOk(&regs, locked.HL_seg, dgroupSeg, flagsIn[n])) {
                    okRegs = FALSE;
                }
                if (((regs.HR_flags ^ flagsIn[n]) & HAT_FLAG_MASK) != 0) {
                    HATLogF("      flags %04x, expected %04x",
                            regs.HR_flags, flagsIn[n]);
                    okFlags = FALSE;
                }
            }
        }
    }
    HATCheck("T4 registers", okRegs);
    HATCheck("T5 flags", okFlags);
}

#if ERROR_CHECK
/* With segment checks the last unlock must clear ds and es that point to the block. */
static void
HATTestNullSegment(ErrorCheckingFlags ecFlags, MemHandle checksumH)
{
    HATLocked   locked;
    HATRegs     first, last;

    HATLock(0, &locked);
    HATLock(0, &locked);
    SysSetECLevel(ecFlags | ECF_SEGMENT, checksumH);
    HATUnlockProbe(locked.HL_seg, locked.HL_seg, HAT_FLAG_INT, &first);
    HATUnlockProbe(locked.HL_seg, locked.HL_seg, HAT_FLAG_INT, &last);
    SysSetECLevel(ecFlags & ~ECF_SEGMENT, checksumH);
    HATCheck("T6 EC: ds and es stay while the block is locked",
             first.HR_ds == locked.HL_seg && first.HR_es == locked.HL_seg);
    HATCheck("T6 EC: last unlock clears ds and es",
             last.HR_ds != locked.HL_seg && last.HR_es != locked.HL_seg);
}
#endif

void
HATDoUnlockTests(VMFileHandle file)
{
#if ERROR_CHECK
    ErrorCheckingFlags  ecFlags;
    MemHandle           checksumH;
#endif
    VMBlockHandle       first;

    hatFile = file;
    hatArr = HugeArrayCreate(file, HAT_ELEM_LEN, 0);
    HugeArrayAppend(file, hatArr, HAT_ELEM_COUNT, NULL);

#if ERROR_CHECK
    /* The segment checks change ds and es: only T6 needs them. */
    ecFlags = SysGetECLevel(&checksumH);
    SysSetECLevel(ecFlags & ~ECF_SEGMENT, checksumH);
#endif
    first = HATTestDirectory();
    HATTestBlocks(first);
    HATTestRegisters();
#if ERROR_CHECK
    HATTestNullSegment(ecFlags, checksumH);
    SysSetECLevel(ecFlags, checksumH);
#endif
    HugeArrayDestroy(file, hatArr);
}
