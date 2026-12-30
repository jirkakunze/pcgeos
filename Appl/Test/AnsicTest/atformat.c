/* Tests for sprintf and sscanf without floats. */
#include "atint.h"

/* Compare the output, the return value and the byte after the terminator. */
static Boolean
ATFormatIs(const char *wantP, const char *fmt, ...)
{
    char    buf[60];
    va_list args;
    int     len;

    memset(buf, AT_GUARD, sizeof(buf));
    va_start(args, fmt);
    len = vsprintf(buf, fmt, args);
    va_end(args);
    if (strcmp(buf, wantP) == 0 && len == (int)strlen(wantP) &&
        buf[len + 1] == AT_GUARD) {
        return TRUE;
    }
    ATLogF("  got \"%s\", want \"%s\"", buf, wantP);
    return FALSE;
}

void
ATDoFormatTests(void)
{
    static const char alphabet[] = "abcdefghijklmnopqrstuvwxyz";
    char    buf[240];
    word    i;

    ATGroup("sprintf");
    ATCheck("text and %%", ATFormatIs("a%b", "a%%b") && ATFormatIs("", ""));
    ATCheck("%d", ATFormatIs("0 1 -32768", "%d %d %d", 0, 1, -32767 - 1));
    ATCheck("%ld", ATFormatIs("2147483647 -2147483648", "%ld %ld",
            2147483647L, -2147483647L - 1));
    ATCheck("%u and %lu", ATFormatIs("65535 4294967295", "%u %lu", 65535U,
            4294967295UL));
    ATCheck("%x and %X", ATFormatIs("0 abcd ABCD", "%x %x %X", 0, 0xABCD, 0xABCD));
    ATCheck("%lx", ATFormatIs("12345678 10000", "%lx %lx", 0x12345678UL, 0x10000UL));
    ATCheck("%#x", ATFormatIs("0x1f", "%#x", 0x1F));
    ATCheck("%c", ATFormatIs("[A]", "[%c]", 'A'));
    ATCheck("%s", ATFormatIs("[abc][]", "[%s][%s]", "abc", ""));
    ATCheck("sign flags", ATFormatIs("+5 -5  5", "%+d %+d % d", 5, -5, 5));
    ATCheck("width", ATFormatIs("[   42][  abc][  -42]", "[%5d][%5s][%5d]",
            42, "abc", -42));
    ATCheck("width, left", ATFormatIs("[42   ][abc  ]", "[%-5d][%-5s]", 42, "abc"));
    ATCheck("width with zeros", ATFormatIs("00042 00ff", "%05d %04x", 42, 0xFF));
    ATCheck("width from argument", ATFormatIs("[   42]", "[%*d]", 5, 42));
    ATCheck("width too small", ATFormatIs("12345 abc", "%2d %1s", 12345, "abc"));

    for (i = 0; i < 208; i++) buf[i] = alphabet[i % 26];
    buf[208] = '\0';
    /* %s must not use the 200 byte field buffer */
    {
        char    out[240];

        ATCheck("%s, 208 characters", sprintf(out, "%s!", buf) == 209 &&
                memcmp(out, buf, 208) == 0 && strcmp(out + 208, "!") == 0);
    }

    ATKnown("B9", "%.3s cuts the string", ATFormatIs("abc", "%.3s", "abcdef"));
    ATKnown("B9", "%5.3d", ATFormatIs("  007", "%5.3d", 7));
    ATKnown("B17", "%05d puts the sign first", ATFormatIs("-0042", "%05d", -42));
    ATKnown("B17", "negative width from argument", ATFormatIs("[42   ]", "[%*d]", -5, 42));
    ATKnown("B17", "%i", ATFormatIs("42", "%i", 42));
    ATKnown("B17", "%o", ATFormatIs("52", "%o", 42));
    ATKnown("B17", "%hd", ATFormatIs("42", "%hd", 42));
}

static void
ATScanIntTests(void)
{
    int     n1, n2;
    long    l1;
    unsigned u1;

    n1 = n2 = 0;
    ATCheck("%d", sscanf("12 -34", "%d %d", &n1, &n2) == 2 && n1 == 12 && n2 == -34);
    ATCheck("%d, no space in format", sscanf(" 5\n\t+6", "%d%d", &n1, &n2) == 2 &&
            n1 == 5 && n2 == 6);
    ATCheck("%ld", sscanf("-2147483647", "%ld", &l1) == 1 && l1 == -2147483647L);
    ATCheck("%u", sscanf("65535", "%u", &u1) == 1 && u1 == 65535U);
    ATCheck("%x", sscanf("ff 0x1F", "%x %x", &n1, &n2) == 2 && n1 == 0xFF && n2 == 0x1F);
    ATCheck("%lx", sscanf("12345678", "%lx", &l1) == 1 && l1 == 0x12345678L);
    ATCheck("%i", sscanf("010 0x10", "%i %i", &n1, &n2) == 2 && n1 == 8 && n2 == 16);
    ATCheck("%o", sscanf("17", "%o", &n1) == 1 && n1 == 15);
    ATCheck("width", sscanf("12345", "%2d%3d", &n1, &n2) == 2 && n1 == 12 && n2 == 345);
    ATCheck("literal text", sscanf("12:34", "%d:%d", &n1, &n2) == 2 && n2 == 34);
    n2 = -1;
    ATCheck("%*d", sscanf("1 2", "%*d %d", &n1) == 1 && n1 == 2);
    ATCheck("%n", sscanf("12 ab", "%d%n", &n1, &n2) == 1 && n2 == 2);

    n1 = n2 = -1;
    ATCheck("result 1 of 2", sscanf("7 x", "%d %d", &n1, &n2) == 1 && n1 == 7 && n2 == -1);
    ATCheck("result 0 without match", sscanf("x", "%d", &n1) == 0);
    ATCheck("result EOF for empty input", sscanf("", "%d", &n1) == EOF);
    ATKnown("B18", "\"0x\" without digits is no number", sscanf("0x", "%i", &n1) == 0);
}

static void
ATScanTextTests(void)
{
    char    s1[12], s2[12];
    int     n1;

    ATCheck("%s", sscanf("  abc def", "%s%s", s1, s2) == 2 &&
            strcmp(s1, "abc") == 0 && strcmp(s2, "def") == 0);
    ATCheck("%s with width", sscanf("abcdef", "%3s%s", s1, s2) == 2 &&
            strcmp(s1, "abc") == 0 && strcmp(s2, "def") == 0);
    ATCheck("%[a-z]", sscanf("abc123", "%[a-z]%d", s1, &n1) == 2 &&
            strcmp(s1, "abc") == 0 && n1 == 123);
    ATCheck("%[^,]", sscanf("a b,c", "%[^,],%s", s1, s2) == 2 &&
            strcmp(s1, "a b") == 0 && strcmp(s2, "c") == 0);
    ATCheck("%[ without match", sscanf("123", "%[a-z]", s1) == 0);
}

static void
ATScanCharTests(void)
{
    char    buf[12], src[12];
    int     n1 = -1;

    /* the sources are local, because %c wrote into them before B8 was fixed */
    memset(buf, AT_GUARD, sizeof(buf));
    strcpy(src, "Q");
    ATCheck("%c", sscanf(src, "%c", buf) == 1 && buf[0] == 'Q' &&
            buf[1] == AT_GUARD && src[0] == 'Q');
    strcpy(src, " x");
    ATCheck("%c does not skip spaces", sscanf(src, "%c%c", buf, buf + 1) == 2 &&
            buf[0] == ' ' && buf[1] == 'x');
    memset(buf, AT_GUARD, sizeof(buf));
    strcpy(src, "abc7");
    ATCheck("%3c", sscanf(src, "%3c%d", buf, &n1) == 2 && n1 == 7 &&
            memcmp(buf, "abc", 3) == 0 && buf[3] == AT_GUARD);
    memset(buf, AT_GUARD, sizeof(buf));
    strcpy(src, "ab");
    ATCheck("%5c, short input", sscanf(src, "%5c%c", buf, buf + 6) == 1 &&
            memcmp(buf, "ab", 2) == 0 && buf[2] == AT_GUARD && buf[6] == AT_GUARD);
    ATCheck("%*2c", sscanf("ab8", "%*2c%d", &n1) == 1 && n1 == 8);
    ATCheck("%*5c, short input", sscanf("ab", "%*5c%d", &n1) == EOF);
}

void
ATDoScanTests(void)
{
    ATGroup("sscanf");
    ATScanIntTests();
    ATScanTextTests();
    ATScanCharTests();
}
