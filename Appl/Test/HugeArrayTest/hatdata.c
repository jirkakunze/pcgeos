/* Test T7: change a HugeArray and compare each element with a list of ids. */
#include "hatint.h"

#define HAT_MAX_ELEMS   300
#define HAT_FIXED_LEN   100
#define HAT_VAR_MIN     20
#define HAT_VAR_RANGE   180
#define HAT_MAX_LEN     (HAT_VAR_MIN + HAT_VAR_RANGE)

/* Expected content: the id of an element defines its size and its bytes. */
typedef struct {
    VMFileHandle    HM_file;
    VMBlockHandle   HM_arr;
    Boolean         HM_fixed;
    word            HM_count;
    word            HM_nextId;
    word            HM_ids[HAT_MAX_ELEMS];
    byte            HM_elem[HAT_MAX_LEN];
} HATModel;

static word
HATElemLen(const HATModel *mP, word id)
{
    return mP->HM_fixed ? HAT_FIXED_LEN : HAT_VAR_MIN + (id * 37) % HAT_VAR_RANGE;
}

/* Fill the buffer of the model with the bytes of an element. */
static word
HATMakeElem(HATModel *mP, word id)
{
    word    len = HATElemLen(mP, id);
    word    n;

    for (n = 0; n < len; n++) mP->HM_elem[n] = (byte)(id * 7 + n);
    return len;
}

static Boolean
HATElemOk(HATModel *mP, word pos, const void *elemP, word size)
{
    word    len = HATMakeElem(mP, mP->HM_ids[pos]);

    /* The size is defined for elements of variable size only. */
    if ((!mP->HM_fixed && size != len) || memcmp(elemP, mP->HM_elem, len) != 0) {
        HATLogF("      element %u: wrong content or size %u", pos, size);
        return FALSE;
    }
    return TRUE;
}

/* Insert a new element before pos; pos == HM_count appends it. */
static void
HATInsert(HATModel *mP, word pos)
{
    word    id = mP->HM_nextId++;
    word    len = HATMakeElem(mP, id);
    word    num = mP->HM_fixed ? 1 : len;

    EC_ERROR_IF(mP->HM_count >= HAT_MAX_ELEMS || pos > mP->HM_count, -1);
    if (pos == mP->HM_count) {
        HugeArrayAppend(mP->HM_file, mP->HM_arr, num, mP->HM_elem);
    } else {
        HugeArrayInsert(mP->HM_file, mP->HM_arr, num, pos, mP->HM_elem);
        memmove(&mP->HM_ids[pos + 1], &mP->HM_ids[pos],
                (mP->HM_count - pos) * sizeof(word));
    }
    mP->HM_ids[pos] = id;
    mP->HM_count++;
}

static void
HATDelete(HATModel *mP, word pos, word num)
{
    EC_ERROR_IF(pos + num > mP->HM_count, -1);
    HugeArrayDelete(mP->HM_file, mP->HM_arr, num, pos);
    mP->HM_count -= num;
    memmove(&mP->HM_ids[pos], &mP->HM_ids[pos + num],
            (mP->HM_count - pos) * sizeof(word));
}

/* Read all elements with HugeArrayLock, HugeArrayNext and HugeArrayPrev. */
static void
HATVerify(HATModel *mP, const char *stepP)
{
    char    name[60];
    void    *elemP, *firstP;
    word    size, pos, left;
    Boolean ok;

    ok = (HugeArrayGetCount(mP->HM_file, mP->HM_arr) == mP->HM_count);
    for (pos = 0; ok && pos < mP->HM_count; pos++) {
        if (HAL_COUNT(HugeArrayLock(mP->HM_file, mP->HM_arr, pos,
                                    &elemP, &size)) == 0) {
            HATLogF("      element %u: not found", pos);
            ok = FALSE;
        } else {
            ok = HATElemOk(mP, pos, elemP, size);
            HugeArrayUnlock(elemP);
        }
    }
    sprintf(name, "T7 %s: lock", stepP);
    HATCheck(name, ok);

    left = HAL_COUNT(HugeArrayLock(mP->HM_file, mP->HM_arr, 0, &elemP, &size));
    ok = TRUE;
    for (pos = 0; ok && left != 0; pos++) {
        ok = (pos < mP->HM_count && HATElemOk(mP, pos, elemP, size));
        left = HugeArrayNext(&elemP, &size);
    }
    HugeArrayUnlock(elemP);
    sprintf(name, "T7 %s: next", stepP);
    HATCheck(name, ok && pos == mP->HM_count);

    left = HAL_COUNT(HugeArrayLock(mP->HM_file, mP->HM_arr, mP->HM_count - 1,
                                   &elemP, &size));
    ok = TRUE;
    for (pos = mP->HM_count; ok && left != 0; ) {
        ok = (pos > 0 && HATElemOk(mP, pos - 1, elemP, size));
        pos--;
        left = HugeArrayPrev(&elemP, &firstP, &size);
    }
    HugeArrayUnlock(elemP);
    sprintf(name, "T7 %s: prev", stepP);
    HATCheck(name, ok && pos == 0);

    EC(ECCheckHugeArray(mP->HM_file, mP->HM_arr));
}

void
HATDoDataTests(VMFileHandle file, Boolean fixedSize)
{
    MemHandle           modelH;
    HATModel            *mP;
    VMHeaderInfoStruct  before, after;
    word                n;

    modelH = MemAlloc(sizeof(HATModel), HF_SWAPABLE, HAF_ZERO_INIT | HAF_LOCK);
    if (modelH == NullHandle) {
        HATCheck("T7 memory for the model", FALSE);
        return;
    }
    mP = (HATModel *)MemDeref(modelH);
    VMGetHeaderInfo(file, &before);
    mP->HM_file = file;
    mP->HM_fixed = fixedSize;
    mP->HM_arr = HugeArrayCreate(file, fixedSize ? HAT_FIXED_LEN : 0, 0);

    for (n = 0; n < 200; n++) HATInsert(mP, mP->HM_count);
    HATVerify(mP, "append");

    /* Start, end of the first block and middle of the array */
    for (n = 0; n < 10; n++) HATInsert(mP, 0);
    for (n = 0; n < 30; n++) HATInsert(mP, 40);
    for (n = 0; n < 30; n++) HATInsert(mP, 125 + n);
    HATVerify(mP, "insert");

    /* Parts of blocks, more than one block, first and last elements */
    HATDelete(mP, 150, 5);
    HATDelete(mP, 60, 90);
    HATDelete(mP, 0, 3);
    HATDelete(mP, mP->HM_count - 4, 4);
    HATVerify(mP, "delete");

    HugeArrayDestroy(file, mP->HM_arr);
    VMGetHeaderInfo(file, &after);
    HATCheck("T7 destroy frees all blocks", before.usedBlocks == after.usedBlocks);
    MemFree(modelH);
}
