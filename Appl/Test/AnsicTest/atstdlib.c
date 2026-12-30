/* Tests for malloc, qsort, bsearch, atoi, itoa and the 32-bit integer runtime. */
#include "atint.h"

#define AT_BLOCKS       40
#define AT_SORT_COUNT   100
#define AT_SEARCH_COUNT 20

typedef struct {
    word    SR_key;
    dword   SR_value;
} ATSortRec;

static void
ATFill(byte *blockP, word len, word seed)
{
    word    i;

    for (i = 0; i < len; i++) blockP[i] = (byte)(i + seed);
}

static Boolean
ATIsPattern(const byte *blockP, word len, word seed)
{
    word    i;

    for (i = 0; i < len; i++) {
        if (blockP[i] != (byte)(i + seed)) return FALSE;
    }
    return TRUE;
}

/* 511 bytes is the largest size for the small blocks. */
static void
ATMallocSizes(void)
{
    static const word sizes[6] = { 1, 2, 511, 512, 513, 5000 };
    byte    *blockP[6];
    word    i;
    Boolean ok = TRUE;

    for (i = 0; i < 6; i++) {
        blockP[i] = malloc(sizes[i]);
        if (blockP[i] == NULL) {
            ok = FALSE;
        } else {
            ATFill(blockP[i], sizes[i], i);
        }
    }
    for (i = 0; i < 6; i++) {
        if (blockP[i] != NULL) {
            if (!ATIsPattern(blockP[i], sizes[i], i)) ok = FALSE;
            free(blockP[i]);
        }
    }
    ATCheck("malloc and free, 1 to 5000 bytes", ok);
}

/* Many small blocks; free the even ones first, then allocate them again. */
static void
ATMallocMany(void)
{
    byte    *blockP[AT_BLOCKS];
    word    i;
    Boolean ok = TRUE;

    for (i = 0; i < AT_BLOCKS; i++) {
        blockP[i] = malloc(60 + i);
        if (blockP[i] != NULL) ATFill(blockP[i], 60 + i, i);
    }
    for (i = 0; i < AT_BLOCKS; i += 2) {
        if (blockP[i] != NULL) {
            if (!ATIsPattern(blockP[i], 60 + i, i)) ok = FALSE;
            free(blockP[i]);
        }
        blockP[i] = malloc(100);
        if (blockP[i] != NULL) ATFill(blockP[i], 100, i);
    }
    for (i = 0; i < AT_BLOCKS; i++) {
        if (blockP[i] == NULL) {
            ok = FALSE;
        } else {
            if (!ATIsPattern(blockP[i], (i & 1) ? 60 + i : 100, i)) ok = FALSE;
            free(blockP[i]);
        }
    }
    ATCheck("malloc and free, 40 blocks", ok);
}

/* Fill and free a block first, so that calloc can get memory with old data. */
static Boolean
ATCallocOne(word size)
{
    byte    *blockP;
    word    i;
    Boolean ok = TRUE;

    blockP = malloc(size);
    if (blockP == NULL) return FALSE;
    memset(blockP, AT_GUARD, size);
    free(blockP);
    blockP = calloc(size, 1);
    if (blockP == NULL) return FALSE;
    for (i = 0; i < size; i++) {
        if (blockP[i] != 0) ok = FALSE;
    }
    free(blockP);
    return ok;
}

/* Grow or shrink a block and compare the first bytes. */
static Boolean
ATReallocOne(word oldSize, word newSize)
{
    byte    *blockP;
    byte    *newP;
    Boolean ok;

    blockP = malloc(oldSize);
    if (blockP == NULL) return FALSE;
    ATFill(blockP, oldSize, 3);
    newP = realloc(blockP, newSize);
    if (newP == NULL) {
        free(blockP);
        return FALSE;
    }
    ok = ATIsPattern(newP, (oldSize < newSize) ? oldSize : newSize, 3);
    ATFill(newP, newSize, 5);
    free(newP);
    return ok;
}

/* realloc must fail and leave the block as it was. */
static Boolean
ATReallocFails(word oldSize, word newSize)
{
    byte    *blockP;
    byte    *newP;
    Boolean ok;

    blockP = malloc(oldSize);
    if (blockP == NULL) return FALSE;
    ATFill(blockP, oldSize, 7);
    newP = realloc(blockP, newSize);
    ok = (newP == NULL && ATIsPattern(blockP, oldSize, 7));
    free((newP != NULL) ? newP : blockP);
    return ok;
}

/* 65518 bytes is the largest size; without a check larger sizes wrap to a tiny block. */
static void
ATHugeTests(void)
{
    byte    *blockP;
    Boolean ok = TRUE;

    blockP = malloc(65535U);
    ATCheck("malloc(65535) gives NULL", blockP == NULL);
    if (blockP != NULL) free(blockP);
    ATCheck("realloc to 65535, small block", ATReallocFails(100, 65535U));
    ATCheck("realloc to 65535, large block", ATReallocFails(1000, 65535U));
    ATCheck("malloc above the limit", malloc(65519U) == NULL && malloc(65534U) == NULL);
    ATCheck("realloc above the limit", ATReallocFails(100, 65519U) &&
            ATReallocFails(1000, 65519U) && ATReallocFails(1000, 65534U));

    /* the largest size may fail, but a block must be complete */
    blockP = malloc(65518U);
    if (blockP != NULL) {
        blockP[0] = 1;
        blockP[65517U] = 2;
        ok = (blockP[0] == 1 && blockP[65517U] == 2);
        free(blockP);
    }
    ATLogF("  malloc(65518) %s", (blockP != NULL) ? "gives a block" : "gives NULL");
    ATCheck("malloc(65518)", ok);
}

static void
ATMallocTests(void)
{
    byte    *blockP;

    ATMallocSizes();
    ATMallocMany();
    ATCheck("calloc, small block", ATCallocOne(100));
    ATCheck("calloc, large block", ATCallocOne(1001));
    ATCheck("realloc, small to small", ATReallocOne(50, 200) && ATReallocOne(200, 50));
    ATCheck("realloc, small to large", ATReallocOne(300, 2000));
    ATCheck("realloc, large to large", ATReallocOne(1000, 3000) &&
            ATReallocOne(3000, 1000));
    blockP = realloc(NULL, 20);
    ATCheck("realloc(NULL) allocates", blockP != NULL);
    if (blockP != NULL) {
        ATCheck("realloc to size 0 frees", realloc(blockP, 0) == NULL);
    }
    ATHugeTests();
    free(NULL);
    ATCheck("free(NULL) does nothing", ATCallocOne(100) && ATCallocOne(1001));
}

static int _pascal
ATCompareInt(const void *p1, const void *p2)
{
    int     n1 = *(const int *)p1;
    int     n2 = *(const int *)p2;

    return (n1 > n2) - (n1 < n2);
}

static int _pascal
ATCompareRec(const void *p1, const void *p2)
{
    word    n1 = ((const ATSortRec *)p1)->SR_key;
    word    n2 = ((const ATSortRec *)p2)->SR_key;

    return (n1 > n2) - (n1 < n2);
}

static void
ATSortTests(void)
{
    int         nums[AT_SORT_COUNT];
    ATSortRec   recs[30];
    word        i;
    int         sum = 0;
    Boolean     ok = TRUE;

    /* 37 has no common factor with 100, so each number occurs once. */
    for (i = 0; i < AT_SORT_COUNT; i++) nums[i] = (int)(i * 37 % AT_SORT_COUNT) - 50;
    qsort(nums, AT_SORT_COUNT, sizeof(nums[0]), ATCompareInt);
    for (i = 0; i < AT_SORT_COUNT; i++) {
        if (nums[i] != (int)i - 50) ok = FALSE;
    }
    ATCheck("qsort, 100 numbers", ok);

    ok = TRUE;
    for (i = 0; i < 30; i++) {
        recs[i].SR_key = i * 7 % 10;
        recs[i].SR_value = recs[i].SR_key * 100000UL;
    }
    qsort(recs, 30, sizeof(recs[0]), ATCompareRec);
    for (i = 0; i < 30; i++) {
        if (recs[i].SR_key != i / 3 || recs[i].SR_value != (i / 3) * 100000UL) {
            ok = FALSE;
        }
        sum += recs[i].SR_key;
    }
    ATCheck("qsort, records with equal keys", ok && sum == 135);

    nums[0] = 5;
    nums[1] = 4;
    qsort(nums, 1, sizeof(nums[0]), ATCompareInt);
    qsort(nums, 0, sizeof(nums[0]), ATCompareInt);
    ATCheck("qsort, 1 and 0 elements", nums[0] == 5 && nums[1] == 4);
}

/*
 * The first parameter is always the key, the second one an array element.
 * The key is read last, so that ES has its segment on return.
 */
static int _pascal
ATCompareKey(const void *keyP, const void *recP)
{
    word    n2 = ((const volatile ATSortRec *)recP)->SR_key;
    word    n1 = *(const volatile word *)keyP;

    return (n1 > n2) - (n1 < n2);
}

/* Search all numbers in and around the even numbers 0, 2, 4, ... */
static Boolean
ATSearchCount(const int *nums, word count)
{
    int     key;
    int     *foundP;

    for (key = -1; key <= (int)(2 * count); key++) {
        foundP = bsearch(&key, nums, count, sizeof(nums[0]), ATCompareInt);
        if ((key & 1) || key == (int)(2 * count)) {
            if (foundP != NULL) return FALSE;
        } else if (foundP != &nums[key / 2]) {
            return FALSE;
        }
    }
    return TRUE;
}

/* The callbacks are in a movable resource. */
static void
ATSearchTests(void)
{
    int         nums[AT_SEARCH_COUNT];
    ATSortRec   recs[10];
    ATSortRec   *recP;
    word        *keyP;
    word        i;
    Boolean     ok = TRUE;

    for (i = 0; i < AT_SEARCH_COUNT; i++) nums[i] = 2 * i;
    ATCheck("bsearch, 0 and 1 elements", ATSearchCount(nums, 0) && ATSearchCount(nums, 1));
    for (i = 2; i <= AT_SEARCH_COUNT; i++) {
        if (!ATSearchCount(nums, i)) ok = FALSE;
    }
    ATCheck("bsearch, 2 to 20 numbers", ok);

    for (i = 0; i < 10; i++) {
        recs[i].SR_key = i * 3;
        recs[i].SR_value = i * 100000UL;
    }
    /* the key is in another segment than the array */
    keyP = malloc(sizeof(word));
    ok = (keyP != NULL);
    for (i = 0; ok && i < 10; i++) {
        *keyP = i * 3;
        recP = bsearch(keyP, recs, 10, sizeof(recs[0]), ATCompareKey);
        if (recP != &recs[i] || recP->SR_value != i * 100000UL) ok = FALSE;
    }
    free(keyP);
    ATCheck("bsearch, records and key in another segment", ok);
}

static Boolean
ATItoaIs(int n, const char *strP)
{
    char    buf[8];

    itoa(n, buf);
    return strcmp(buf, strP) == 0;
}

void
ATDoStdlibTests(void)
{
    ATGroup("stdlib");
    ATMallocTests();
    ATSortTests();
    ATSearchTests();

    ATCheck("atoi", atoi("0") == 0 && atoi("123") == 123 && atoi("32767") == 32767 &&
            atoi("12ab") == 12 && atoi("ab") == 0);
    ATKnown("B16", "atoi skips spaces", atoi(" \t42") == 42);
    ATKnown("B16", "atoi reads the sign", atoi("-42") == -42 && atoi("+7") == 7);
    ATCheck("itoa", ATItoaIs(0, "0") && ATItoaIs(7, "7") && ATItoaIs(-123, "-123") &&
            ATItoaIs(32767, "32767"));
    ATKnown("B31", "itoa(-32768)", ATItoaIs(-32767 - 1, "-32768"));
}

void
ATDoLongTests(void)
{
    /* volatile keeps the compiler from folding the operations */
    volatile dword  u1, u2;
    volatile sdword s1, s2;
    dword           seed = 1;
    dword           a, b, q, r;
    word            i;
    Boolean         ok = TRUE;

    ATGroup("32-bit integers");
    u1 = 0x12345678UL;
    u2 = 0x9ABCDEF0UL;
    ATCheck("unsigned multiply", (dword)(u1 * u2) == 0x242D2080UL);
    u1 = 65535UL;
    ATCheck("unsigned multiply, 16-bit values", (dword)(u1 * u1) == 0xFFFE0001UL);
    s1 = -100000L;
    s2 = 20000L;
    ATCheck("signed multiply", s1 * s2 == -2000000000L && s1 * -20000L == 2000000000L);

    u1 = 0xFFFFFFFFUL;
    u2 = 3;
    ATCheck("unsigned divide, 16-bit divisor", u1 / u2 == 0x55555555UL && u1 % u2 == 0);
    u2 = 0x10001UL;
    ATCheck("unsigned divide, 32-bit divisor", u1 / u2 == 0xFFFFUL && u1 % u2 == 0);
    u2 = 0xFFFFFFFEUL;
    ATCheck("unsigned divide, large divisor", u1 / u2 == 1 && u1 % u2 == 1);
    u1 = 5;
    ATCheck("unsigned divide, quotient 0", u1 / u2 == 0 && u1 % u2 == 5);

    s1 = -100007L;
    s2 = 10L;
    ATCheck("signed divide, -/+", s1 / s2 == -10000L && s1 % s2 == -7L);
    s2 = -10L;
    ATCheck("signed divide, -/-", s1 / s2 == 10000L && s1 % s2 == -7L);
    s1 = 100007L;
    ATCheck("signed divide, +/-", s1 / s2 == -10000L && s1 % s2 == 7L);
    s1 = -2147483647L - 1;
    s2 = 65536L;
    ATCheck("signed divide, -2147483648", s1 / s2 == -32768L && s1 % s2 == 0);

    /* a == q * b + r and r < b, with divisors of all sizes */
    for (i = 0; i < 500; i++) {
        seed = seed * 1103515245UL + 12345UL;
        a = seed;
        seed = seed * 1103515245UL + 12345UL;
        b = seed >> (i & 31);
        if (b == 0) b = 1;
        q = a / b;
        r = a % b;
        if (r >= b || (dword)(q * b + r) != a) ok = FALSE;
    }
    ATCheck("divide and multiply back, 500 pairs", ok);
    ATSkip("B1", "__CHP rounding mode, needs a program with floats");
}
