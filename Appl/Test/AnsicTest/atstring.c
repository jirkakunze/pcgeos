/* Tests for the str* and mem* functions. */
#include "atint.h"

/* Longest block and largest offset of the alignment tests. */
#define AT_MAX_LEN      40
#define AT_MAX_OFS      4
#define AT_BUF_LEN      (AT_MAX_LEN + 2 * AT_MAX_OFS)

/* TRUE if all len bytes have the value c. */
static Boolean
ATIsFilled(const char *bufP, int c, word len)
{
    while (len-- != 0) {
        if (*bufP++ != (char)c) return FALSE;
    }
    return TRUE;
}

static void
ATCopyTests(void)
{
    char    buf[24];
    char    *retP;

    memset(buf, AT_GUARD, sizeof(buf));
    retP = strcpy(buf + 1, "abcd");
    ATCheck("strcpy, even length", retP == buf + 1 && buf[0] == AT_GUARD &&
            memcmp(buf + 1, "abcd", 5) == 0 && buf[6] == AT_GUARD);
    memset(buf, AT_GUARD, sizeof(buf));
    strcpy(buf, "abc");
    ATCheck("strcpy, odd length", memcmp(buf, "abc", 4) == 0 && buf[4] == AT_GUARD);
    strcpy(buf, "");
    ATCheck("strcpy, empty string", buf[0] == '\0' && buf[1] == 'b');

    memset(buf, AT_GUARD, sizeof(buf));
    retP = strncpy(buf, "abc", 6);
    ATCheck("strncpy pads with zeros", memcmp(buf, "abc\0\0\0", 6) == 0 &&
            buf[6] == AT_GUARD);
    ATCheck("strncpy returns the destination", retP == buf);
    memset(buf, AT_GUARD, sizeof(buf));
    retP = strncpy(buf + 1, "abcdef", 3);
    ATCheck("strncpy cuts without terminator", retP == buf + 1 &&
            memcmp(buf + 1, "abc", 3) == 0 && buf[4] == AT_GUARD);
    retP = strncpy(buf + 1, "xyz", 0);
    ATCheck("strncpy, length 0", retP == buf + 1 && buf[1] == 'a');

    memset(buf, AT_GUARD, sizeof(buf));
    strcpy(buf, "ab");
    retP = strcat(buf, "cde");
    ATCheck("strcat", retP == buf && memcmp(buf, "abcde", 6) == 0 &&
            buf[6] == AT_GUARD);
    strcat(buf, "");
    ATCheck("strcat, empty string", strcmp(buf, "abcde") == 0);

    memset(buf, AT_GUARD, sizeof(buf));
    strcpy(buf, "ab");
    retP = strncat(buf, "cdef", 2);
    ATCheck("strncat cuts and terminates", retP == buf &&
            memcmp(buf, "abcd", 5) == 0 && buf[5] == AT_GUARD);
    strncat(buf, "ef", 10);
    ATCheck("strncat, short source", memcmp(buf, "abcdef", 7) == 0 &&
            buf[7] == AT_GUARD);
    strncat(buf, "xyz", 0);
    ATCheck("strncat, length 0", strcmp(buf, "abcdef") == 0);
}

static void
ATCompareTests(void)
{
    ATCheck("strcmp, equal", strcmp("abc", "abc") == 0 && strcmp("", "") == 0);
    ATCheck("strcmp, less and greater", strcmp("abc", "abd") < 0 &&
            strcmp("b", "abc") > 0);
    ATCheck("strcmp, prefix", strcmp("ab", "abc") < 0 && strcmp("abc", "ab") > 0 &&
            strcmp("", "a") < 0);
    ATKnown("B2", "strcmp compares unsigned characters", strcmp("\xFF", "\x01") > 0);

    ATCheck("strncmp, equal start", strncmp("abcd", "abxy", 2) == 0 &&
            strncmp("abc", "xyz", 0) == 0);
    ATCheck("strncmp, difference", strncmp("abcd", "abxy", 3) < 0 &&
            strncmp("abc", "ab", 5) > 0);
    ATCheck("strncmp stops at the terminator", strncmp("ab\0x", "ab\0y", 4) == 0);
    ATKnown("B2", "strncmp compares unsigned characters",
            strncmp("\xFF", "\x01", 1) > 0);

    ATCheck("memcmp", memcmp("ab\0c", "ab\0c", 4) == 0 &&
            memcmp("ab\0c", "ab\0d", 4) < 0 && memcmp("b", "a", 1) > 0);
    ATCheck("memcmp, length 0", memcmp("a", "b", 0) == 0);
    ATKnown("B2", "memcmp compares unsigned characters", memcmp("\xFF", "\x01", 1) > 0);
}

static void
ATSearchTests(void)
{
    char    str[12];

    strcpy(str, "abcabc");
    ATCheck("strlen", strlen(str) == 6 && strlen("") == 0);
    ATCheck("strchr finds the first", strchr(str, 'b') == str + 1);
    ATCheck("strchr, not found", strchr(str, 'x') == NULL);
    ATCheck("strchr finds the terminator", strchr(str, '\0') == str + 6);
    ATCheck("strrchr finds the last", strrchr(str, 'b') == str + 4 &&
            strrchr(str, 'a') == str + 3);
    ATCheck("strrchr, first character", strrchr("xbc", 'x') != NULL);
    ATCheck("strrchr, not found", strrchr(str, 'x') == NULL);
    ATCheck("strrchr finds the terminator", strrchr(str, '\0') == str + 6);

    ATCheck("strspn", strspn(str, "ba") == 2 && strspn(str, "x") == 0 &&
            strspn(str, "cba") == 6 && strspn(str, "") == 0);
    ATCheck("strcspn", strcspn(str, "cx") == 2 && strcspn(str, "x") == 6 &&
            strcspn(str, "") == 6);
    ATCheck("strpbrk", strpbrk(str, "xc") == str + 2);
    ATCheck("strpbrk, not found", strpbrk(str, "xy") == NULL &&
            strpbrk(str, "") == NULL);

    ATCheck("strstr", strstr(str, "bc") == str + 1 && strstr(str, "ca") == str + 2);
    ATCheck("strstr, not found", strstr(str, "cb") == NULL &&
            strstr("ab", "abc") == NULL);
    ATCheck("strstr, empty string", strstr(str, "") == str);
    strcpy(str, "aaab");
    ATCheck("strstr, repeated start", strstr(str, "aab") == str + 1);

    ATCheck("memchr", memchr(str, 'b', 4) == str + 3 && memchr(str, 'a', 4) == str);
    ATCheck("memchr, not in range", memchr(str, 'b', 3) == NULL &&
            memchr(str, 'a', 0) == NULL);
    str[2] = '\xFE';
    ATCheck("memchr uses the low byte", memchr(str, 0x01FE, 4) == str + 2);
}

void
ATDoStringTests(void)
{
    ATGroup("string");
    ATCopyTests();
    ATCompareTests();
    ATSearchTests();
}

/* All lengths up to AT_MAX_LEN with all source and destination alignments. */
static Boolean
ATMemcpyAll(const char *srcP)
{
    char    buf[AT_BUF_LEN];
    word    len, src, dst;

    for (len = 0; len <= AT_MAX_LEN; len++) {
        for (src = 0; src < AT_MAX_OFS; src++) {
            for (dst = 0; dst < AT_MAX_OFS; dst++) {
                memset(buf, AT_GUARD, sizeof(buf));
                if (memcpy(buf + dst, srcP + src, len) != buf + dst ||
                    memcmp(buf + dst, srcP + src, len) != 0 ||
                    !ATIsFilled(buf, AT_GUARD, dst) ||
                    !ATIsFilled(buf + dst + len, AT_GUARD, sizeof(buf) - dst - len)) {
                    ATLogF("memcpy len %u src %u dst %u", len, src, dst);
                    return FALSE;
                }
            }
        }
    }
    return TRUE;
}

static Boolean
ATMemsetAll(void)
{
    char    buf[AT_BUF_LEN];
    word    len, dst, i;

    for (len = 0; len <= AT_MAX_LEN; len++) {
        for (dst = 0; dst < AT_MAX_OFS; dst++) {
            for (i = 0; i < sizeof(buf); i++) buf[i] = AT_GUARD;
            /* only the low byte of the value counts */
            if (memset(buf + dst, 0x1234, len) != buf + dst ||
                !ATIsFilled(buf + dst, 0x34, len) ||
                !ATIsFilled(buf, AT_GUARD, dst) ||
                !ATIsFilled(buf + dst + len, AT_GUARD, sizeof(buf) - dst - len)) {
                ATLogF("memset len %u dst %u", len, dst);
                return FALSE;
            }
        }
    }
    return TRUE;
}

/* Move by -AT_MAX_OFS..AT_MAX_OFS bytes, so source and destination overlap. */
static Boolean
ATMemmoveAll(const char *srcP)
{
    char    buf[AT_BUF_LEN];
    word    len, dst;

    for (len = 0; len <= AT_MAX_LEN; len++) {
        for (dst = 0; dst <= 2 * AT_MAX_OFS; dst++) {
            memset(buf, AT_GUARD, sizeof(buf));
            memcpy(buf + AT_MAX_OFS, srcP, len);
            if (memmove(buf + dst, buf + AT_MAX_OFS, len) != buf + dst ||
                memcmp(buf + dst, srcP, len) != 0) {
                ATLogF("memmove len %u src %u dst %u", len, AT_MAX_OFS, dst);
                return FALSE;
            }
        }
    }
    return TRUE;
}

void
ATDoMemoryTests(void)
{
    char    src[AT_BUF_LEN];
    word    i;

    ATGroup("memory");
    for (i = 0; i < sizeof(src); i++) src[i] = (char)(i * 7 + 1);
    ATCheck("memset, lengths and alignments", ATMemsetAll());
    ATCheck("memcpy, lengths and alignments", ATMemcpyAll(src));
    ATCheck("memmove, overlapping", ATMemmoveAll(src));
}
