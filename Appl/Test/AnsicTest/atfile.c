/* Tests for the stream functions. The current directory is DOCUMENT. */
#include "atint.h"

/* More than two stream buffers of 4096 bytes. */
#define AT_FILE_LEN     10000
/* Largest part; parts of 2048 bytes and more bypass the stream buffer. */
#define AT_PART_MAX     3000

/* Byte of the test file at pos; 251 is prime, so buffer errors do not hide. */
#define ATFileByte(pos) ((byte)((pos) % 251))

static const word atParts[5] = { 1, 7, 100, AT_PART_MAX, 700 };

static Boolean
ATWriteFile(const char *nameP, const char *textP)
{
    FILE    *fP;
    word    len = strlen(textP);
    Boolean ok;

    fP = fopen(nameP, "wV");
    if (fP == NULL) return FALSE;
    ok = (fwrite(textP, 1, len, fP) == len);
    return (fclose(fP) == 0 && ok);
}

static dword
ATFileLen(const char *nameP)
{
    FILE    *fP;
    dword   len;

    fP = fopen(nameP, "rV");
    if (fP == NULL) return 0xFFFFFFFFUL;
    fseek(fP, 0, SEEK_END);
    len = ftell(fP);
    fclose(fP);
    return len;
}

/* Write AT_FILE_LEN bytes in parts of different size. */
static Boolean
ATWriteParts(byte *bufP)
{
    FILE    *fP;
    word    pos = 0, part = 0, len, i;
    Boolean ok = TRUE;

    fP = fopen(AT_FILE1, "wV");
    if (fP == NULL) return FALSE;
    while (pos < AT_FILE_LEN) {
        len = atParts[part];
        part = (part + 1) % 5;
        if (len > AT_FILE_LEN - pos) len = AT_FILE_LEN - pos;
        for (i = 0; i < len; i++) bufP[i] = ATFileByte(pos + i);
        if (fwrite(bufP, 1, len, fP) != len) ok = FALSE;
        pos += len;
        if (ftell(fP) != pos) ok = FALSE;
    }
    if (fclose(fP) != 0) ok = FALSE;
    return ok;
}

/* Read the file with another order of the parts. */
static Boolean
ATReadParts(byte *bufP)
{
    FILE    *fP;
    word    pos = 0, part = 3, len, i;
    Boolean ok = TRUE;

    fP = fopen(AT_FILE1, "rV");
    if (fP == NULL) return FALSE;
    while (ok && pos < AT_FILE_LEN) {
        len = atParts[part];
        part = (part + 2) % 5;
        if (len > AT_FILE_LEN - pos) len = AT_FILE_LEN - pos;
        if (fread(bufP, 1, len, fP) != len) ok = FALSE;
        for (i = 0; ok && i < len; i++) {
            if (bufP[i] != ATFileByte(pos + i)) ok = FALSE;
        }
        pos += len;
        if (ftell(fP) != pos) ok = FALSE;
        if (!ok) ATLogF("  error in the part of %u bytes before %u", len, pos);
    }
    if (fgetc(fP) != EOF) ok = FALSE;
    fclose(fP);
    return ok;
}

/* Seek with all modes, within the buffer and far away, and check the next byte. */
static Boolean
ATSeekAll(void)
{
    static const word targets[8] = { 0, 5, 4, 4095, 4096, 9999, 100, 5000 };
    FILE    *fP;
    word    i, pos = 0, mode;
    dword   ofs;
    Boolean ok = TRUE;

    fP = fopen(AT_FILE1, "rV");
    if (fP == NULL) return FALSE;
    for (mode = 0; mode < 3; mode++) {
        for (i = 0; i < 8; i++) {
            if (mode == 0) {
                ofs = targets[i];
                fseek(fP, ofs, SEEK_SET);
            } else if (mode == 1) {
                ofs = (dword)targets[i] - pos;
                fseek(fP, ofs, SEEK_CUR);
            } else {
                ofs = (dword)targets[i] - AT_FILE_LEN;
                fseek(fP, ofs, SEEK_END);
            }
            if (ftell(fP) != targets[i] || fgetc(fP) != ATFileByte(targets[i])) {
                ATLogF("  mode %u target %u", mode, targets[i]);
                ok = FALSE;
            }
            pos = targets[i] + 1;
        }
    }
    fclose(fP);
    return ok;
}

static void
ATLargeFileTests(void)
{
    byte    *bufP;

    bufP = malloc(AT_PART_MAX);
    if (bufP == NULL) {
        ATCheck("memory for the file tests", FALSE);
        return;
    }
    ATCheck("fwrite and ftell, 10000 bytes", ATWriteParts(bufP));
    ATCheck("file length", ATFileLen(AT_FILE1) == AT_FILE_LEN);
    ATCheck("fread and ftell, 10000 bytes", ATReadParts(bufP));
    ATCheck("fseek, all modes", ATSeekAll());
    free(bufP);
}

static void
ATReadTests(void)
{
    char    buf[20];
    FILE    *fP;

    ATCheck("fopen, missing file", fopen("ATNOFILE.TMP", "rV") == NULL);
    ATCheck("write a text file", ATWriteFile(AT_FILE2, "ab\ncdef\nxy"));
    fP = fopen(AT_FILE2, "rV");
    ATCheck("fopen for reading", fP != NULL);
    if (fP == NULL) return;

    ATCheck("fgetc", fgetc(fP) == 'a' && fgetc(fP) == 'b' && fgetc(fP) == '\n');
    ATCheck("fgets reads one line", fgets(buf, sizeof(buf), fP) == buf &&
            strcmp(buf, "cdef\n") == 0);
    fseek(fP, 3, SEEK_SET);
    ATCheck("fgets stops at the buffer size", fgets(buf, 4, fP) == buf &&
            strcmp(buf, "cde") == 0);
    fgets(buf, sizeof(buf), fP);
    fgets(buf, sizeof(buf), fP);
    ATKnown("B6", "fgets, last line without line end", strcmp(buf, "xy") == 0);
    ATKnown("B6", "fgets gives NULL at the end", fgets(buf, sizeof(buf), fP) == NULL);
    ATCheck("feof after reading past the end", feof(fP) != 0);

    fseek(fP, 0, SEEK_SET);
    ATCheck("fseek clears feof", feof(fP) == 0);
    ATCheck("fread counts full items", fread(buf, 4, 5, fP) == 2 &&
            memcmp(buf, "ab\ncdef\nxy", 10) == 0);
    ATCheck("fread at the end", fread(buf, 1, 5, fP) == 0);
    fseek(fP, 3, SEEK_SET);
    buf[0] = 'z';
    ATCheck("fread, item size 0", fread(buf, 0, 5, fP) == 0 && buf[0] == 'z');
    ATCheck("fread, 0 items", fread(buf, 5, 0, fP) == 0 && buf[0] == 'z');
    ATCheck("fread of nothing keeps the position", ftell(fP) == 3 && fgetc(fP) == 'c');
    ATCheck("fwrite on a stream for reading", fwrite("x", 1, 1, fP) == 0);
    fseek(fP, 0, SEEK_SET);
    fread(buf, 1, 10, fP);
    ATKnown("B19", "feof before reading past the end", feof(fP) == 0);
    ATCheck("fclose", fclose(fP) == 0);
    ATCheck("fclose keeps the file", ATFileLen(AT_FILE2) == 10);
}

static void
ATUpdateTests(void)
{
    char    buf[20];
    FILE    *fP;
    Boolean ok;

    fP = fopen(AT_FILE2, "w+V");
    ok = (fP != NULL);
    if (ok) {
        ok = (fwrite("0123456789", 5, 2, fP) == 2);
        fseek(fP, 2, SEEK_SET);
        ATCheck("fwrite, item size 0", fwrite("ab", 0, 5, fP) == 0);
        ATCheck("fwrite, 0 items", fwrite("ab", 5, 0, fP) == 0);
        ATCheck("fwrite of nothing keeps the position", ftell(fP) == 2);
        /* reading is still possible, because nothing was written */
        if (fread(buf, 1, 3, fP) != 3 || memcmp(buf, "234", 3) != 0) ok = FALSE;
        fseek(fP, 5, SEEK_SET);
        if (fwrite("ab", 1, 2, fP) != 2) ok = FALSE;
        fseek(fP, 0, SEEK_SET);
        if (fread(buf, 1, 10, fP) != 10 || memcmp(buf, "01234ab789", 10) != 0) {
            ok = FALSE;
        }
        /* write directly after the end of the file was read */
        fgetc(fP);
        fwrite("XYZ", 1, 3, fP);
        fclose(fP);
    }
    ATCheck("w+, write, seek, read", ok);
    ATKnown("B14", "write after reading to the end", ATFileLen(AT_FILE2) == 13);

    fP = fopen(AT_FILE2, "wV");
    ok = (fP != NULL);
    if (ok) {
        fwrite("abc", 1, 3, fP);
        ok = (fflush(fP) == 0 && ftell(fP) == 3);
        fwrite("de", 1, 2, fP);
        if (fflush(NULL) != 0 || ftell(fP) != 5) ok = FALSE;
        if (fread(buf, 1, 1, fP) != 0) ok = FALSE;
        fclose(fP);
    }
    ATCheck("fflush, one stream and all streams", ok);
    ATCheck("w empties the old file", ATFileLen(AT_FILE2) == 5);

    ok = FALSE;
    fP = fopen(AT_FILE2, "r+V");
    if (fP != NULL) {
        ok = (fread(buf, 1, 5, fP) == 5 && memcmp(buf, "abcde", 5) == 0);
        fclose(fP);
    }
    ATKnown("B12", "r+ keeps the content", ok);
    fP = fopen("ATNOFILE.TMP", "r+V");
    ATKnown("B12", "r+ does not create a file", fP == NULL);
    if (fP != NULL) {
        fclose(fP);
        FileDelete("ATNOFILE.TMP");
    }
}

static Boolean
ATOpenFails(const char *modeP)
{
    FILE    *fP;

    fP = fopen(AT_FILE2, modeP);
    if (fP != NULL) {
        /* do not close the file, because its handle may be wrong */
        fdclose(fP);
        return FALSE;
    }
    return TRUE;
}

static void
ATOpenErrorTests(void)
{
    ATWriteFile(AT_FILE2, "abcde");
    /* without V fopen creates GEOS files, but this is a DOS file */
    ATCheck("fopen w, wrong file format", ATOpenFails("w"));
    ATCheck("fopen r+, wrong file format", ATOpenFails("r+"));
    ATCheck("failed fopen keeps the content", ATFileLen(AT_FILE2) == 5);
}

static void
ATHandleTests(void)
{
    FileHandle  fh;
    FILE        *fP;
    Boolean     ok = FALSE;

    fh = FileCreate(AT_FILE2, FILE_CREATE_TRUNCATE | FCF_NATIVE | FILE_ACCESS_RW |
                    FILE_DENY_RW, FILE_ATTR_NORMAL);
    if (fh != NullHandle) {
        fP = fdopen(fh, "w");
        if (fP != NULL) {
            ok = (fwrite("abcd", 1, 4, fP) == 4);
            if (fdclose(fP) != fh) ok = FALSE;
        }
        /* fdclose writes the buffer and leaves the file open */
        if (FileSize(fh) != 4) ok = FALSE;
        FileClose(fh, FALSE);
    }
    ATCheck("fdopen and fdclose", ok);

    FileDelete(AT_FILE1);
    ATCheck("rename", rename(AT_FILE2, AT_FILE1) == 0 && ATFileLen(AT_FILE1) == 4);
    ATCheck("rename, missing file", rename("ATNOFILE.TMP", AT_FILE2) != 0);
}

static void
ATFileScanTests(void)
{
    FILE    *fP;
    int     n1 = 0, n2 = 0;

    ATWriteFile(AT_FILE2, "12 34\n56 78\n");
    fP = fopen(AT_FILE2, "rV");
    if (fP == NULL) {
        ATCheck("fscanf, open the file", FALSE);
        return;
    }
    ATCheck("fscanf, first line", fscanf(fP, "%d %d", &n1, &n2) == 2 &&
            n1 == 12 && n2 == 34);
    ATKnown("B5", "fscanf, second line", fscanf(fP, "%d %d", &n1, &n2) == 2 &&
            n1 == 56 && n2 == 78);
    fclose(fP);
}

void
ATDoFileTests(void)
{
    ATGroup("streams");
    ATCheck("fflush(NULL) without open streams", fflush(NULL) == 0);
    ATLargeFileTests();
    ATReadTests();
    ATUpdateTests();
    ATOpenErrorTests();
    ATHandleTests();
    ATFileScanTests();
    ATCheck("fflush(NULL) after all streams were closed", fflush(NULL) == 0);
    ATSkip("B13", "modes a and b stop an EC system");
    ATSkip("B20", "fseek to an invalid position");
    FileDelete(AT_FILE1);
    FileDelete(AT_FILE2);
}
