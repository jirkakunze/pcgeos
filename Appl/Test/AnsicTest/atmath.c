/* Tests for %f in sscanf, which loads the math library on demand. */
/* This program has no float operations: they would import math, which hides the load. */
/* Float values are handled as their IEEE bits. */
#include "atint.h"

#define AT_MATH_MAJOR       7
/* Positions in math.gp */
#define AT_MATH_IEEE32TOG80 129     /* FLOATIEEE32TOGEOS80 */
#define AT_MATH_G80TOIEEE32 127     /* FLOATGEOS80TOIEEE32 */

/* More numbers than the 8 registers of a coprocessor. */
#define AT_PUSH_COUNT       12

/* Bits of 1.0f; adding AT_FLOAT_STEP gives the next test value without rounding. */
#define AT_FLOAT_ONE        0x3F800000UL
#define AT_FLOAT_STEP       0x00080000UL

typedef struct {
    dword   DB_low;
    dword   DB_high;
} ATDoubleBits;

typedef void _pascal pcfm_ATFloatConv(dword *numP, void *pf);

/* math cuts the last bit, a coprocessor rounds it: allow a difference of 1. */
static Boolean
ATIsFloat(dword bits, dword want)
{
    return (bits - want + 1 <= 2);
}

static Boolean
ATIsDouble(const ATDoubleBits *numP, dword wantHigh)
{
    if (numP->DB_high == wantHigh) return (numP->DB_low <= 2);
    return (numP->DB_high == wantHigh - 1 && numP->DB_low >= 0xFFFFFFFEUL);
}

static Boolean
ATIsMathLoaded(void)
{
    return (GeodeFind("math    ", GEODE_NAME_SIZE, 0, 0) != NullHandle);
}

static void
ATFloatScanTests(void)
{
    dword           f1, f2;
    ATDoubleBits    d1;
    char            str[8];
    int             n1;
    word            i;
    Boolean         ok = TRUE;

    f1 = f2 = 0;
    ATCheck("%f", sscanf("1.5", "%f", &f1) == 1 && ATIsFloat(f1, 0x3FC00000UL));
    ATCheck("%f, zero", sscanf("0", "%f", &f1) == 1 && f1 == 0);
    ATCheck("%f, exponent", sscanf("-2.25e3 .125", "%f %f", &f1, &f2) == 2 &&
            ATIsFloat(f1, 0xC50CA000UL) && ATIsFloat(f2, 0x3E000000UL));
    ATCheck("%e and %g", sscanf("1000 0.5", "%e %g", &f1, &f2) == 2 &&
            ATIsFloat(f1, 0x447A0000UL) && ATIsFloat(f2, 0x3F000000UL));
    ATCheck("%lf", sscanf("1.5", "%lf", &d1) == 1 && ATIsDouble(&d1, 0x3FF80000UL));
    ATCheck("%lf, negative", sscanf("-1000", "%lf", &d1) == 1 &&
            ATIsDouble(&d1, 0xC08F4000UL));
    ATCheck("%d %f %s", sscanf("7 1.5 abc", "%d %f %s", &n1, &f1, str) == 3 &&
            n1 == 7 && ATIsFloat(f1, 0x3FC00000UL) && strcmp(str, "abc") == 0);
    ATCheck("%*f", sscanf("1.5 8", "%*f %d", &n1) == 1 && n1 == 8);

    f2 = 0x11111111UL;
    ATCheck("1 of 2 numbers", sscanf("1.5 x", "%f %f", &f1, &f2) == 1 &&
            f2 == 0x11111111UL);
    /* These inputs caused an endless loop (B28). */
    ATCheck("sign or point without digits", sscanf("-abc", "%f", &f1) == 0 &&
            sscanf("+", "%f", &f1) == 0 && sscanf(".", "%f", &f1) == 0);
    strcpy(str, "-");
    sscanf("1.5e", "%f%s", &f1, str);
    ATKnown("B30", "exponent without digits goes back", strcmp(str, "e") == 0);

    /* A lost float stack per call stops an EC system after a few calls. */
    for (i = 0; i < 20; i++) {
        f1 = 0;
        if (sscanf("1.5", "%f", &f1) != 1 || !ATIsFloat(f1, 0x3FC00000UL)) ok = FALSE;
    }
    ATCheck("20 calls", ok);
}

/* Numbers on the float stack of this thread must survive a sscanf (B29). */
static void
ATNestedStackTest(word count, const char *nameP)
{
    GeodeHandle     mathLib;
    GeodeLoadError  err;
    dword           num;
    word            i;
    Boolean         ok;

    FilePushDir();
    FileSetStandardPath(SP_SYSTEM);
#if ERROR_CHECK
    mathLib = GeodeUseLibrary("mathec.geo", AT_MATH_MAJOR, 0, &err);
#else
    mathLib = GeodeUseLibrary("math.geo", AT_MATH_MAJOR, 0, &err);
#endif
    FilePopDir();
    if (mathLib == NullHandle) {
        ATCheck("load math", FALSE);
        return;
    }
    for (i = 0; i < count; i++) {
        num = AT_FLOAT_ONE + i * AT_FLOAT_STEP;
        ((pcfm_ATFloatConv *)ProcCallFixedOrMovable_pascal)(&num,
            ProcGetLibraryEntry(mathLib, AT_MATH_IEEE32TOG80));
    }
    num = 0;
    ok = (sscanf("1.5", "%f", &num) == 1 && ATIsFloat(num, 0x3FC00000UL));
    for (i = count; i-- > 0; ) {
        num = 0;
        ((pcfm_ATFloatConv *)ProcCallFixedOrMovable_pascal)(&num,
            ProcGetLibraryEntry(mathLib, AT_MATH_G80TOIEEE32));
        if (num != AT_FLOAT_ONE + i * AT_FLOAT_STEP) {
            ATLogF("  number %u is %lx", i, num);
            ok = FALSE;
        }
    }
    GeodeFreeLibrary(mathLib);
    ATCheck(nameP, ok);
}

void
ATDoMathTests(void)
{
    Boolean wasLoaded = ATIsMathLoaded();

    ATGroup("floats in sscanf");
    ATLogF("coprocessor: %s, math: %s",
           (SysGetConfig() & SCF_COPROC) ? "yes" : "no",
           wasLoaded ? "already in memory" : "not in memory");
    ATFloatScanTests();
    if (wasLoaded) {
        ATLogF("skip  another program uses math: load and unload not tested");
    } else {
        ATCheck("math is not in memory after sscanf", !ATIsMathLoaded());
    }
    ATNestedStackTest(3, "3 numbers on the float stack stay");
    ATNestedStackTest(AT_PUSH_COUNT, "12 numbers on the float stack stay");
    if (!wasLoaded) {
        ATCheck("math is not in memory at the end", !ATIsMathLoaded());
    }
}
