/* Private interfaces shared by the test application modules. */
#ifndef AT_INTERNAL_H
#define AT_INTERNAL_H

#include <geos.h>
#include <heap.h>
#include <file.h>
#include <geode.h>
#include <resource.h>
#include <library.h>
#include <system.h>
#include <ec.h>
#include <stdarg.h>
#include <Ansi/stdio.h>
#include <Ansi/stdlib.h>
#include <Ansi/string.h>

/* vsprintf has no limit: keep log lines well below AT_LINE_BUF. */
#define AT_LINE_BUF     160
#define AT_LOG_NAME     "ANSICTES.TXT"

/* Work files in DOCUMENT; the mode V makes native files. */
#define AT_FILE1        "ATFILE1.TMP"
#define AT_FILE2        "ATFILE2.TMP"

/* Guard byte around buffers. */
#define AT_GUARD        0x5A

void ATLogF(const char *fmt, ...);
void ATGroup(const char *nameP);
/* A result that must be correct. */
void ATCheck(const char *nameP, Boolean ok);
/* A result that is wrong because of a known bug; ok means that the bug is fixed. */
void ATKnown(const char *bugP, const char *nameP, Boolean ok);
/* A test that can crash or hang because of a known bug and does not run. */
void ATSkip(const char *bugP, const char *nameP);

void ATDoStringTests(void);
void ATDoMemoryTests(void);
void ATDoStdlibTests(void);
void ATDoLongTests(void);
void ATDoFormatTests(void);
void ATDoScanTests(void);
void ATDoFileTests(void);
void ATDoMathTests(void);

#endif
