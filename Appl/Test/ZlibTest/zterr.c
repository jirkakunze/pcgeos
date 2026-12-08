/********************************************************************
 *
 * PROJECT:     ZlibTest
 * FILE:        zterr.c
 *
 * AUTHOR:      Claude/jkunze, 12/2026
 *
 * REVISION HISTORY:
 *      Date        Name            Description
 *      ----        ----            -----------
 *      12/08/26    Claude/jkunze   Initial version
 *
 * DESCRIPTION:
 *   Error reference of the zlib library. Each case calls zlib with a
 *   bad parameter or a bad stream and logs the return code, z->msg and
 *   the counters of the stream. The log of zlib 1.1.3 is the reference:
 *   a later zlib must give the same log, because old programs depend
 *   on these codes.
 *
 *   The bad streams are made by hand. Each one makes exactly one error
 *   in the host zlib (checked with Python zlib, 12/2026):
 *     - raw 07:             invalid block type
 *     - raw 01 00 00 00 00: invalid stored block lengths
 *     - raw F5 00 00:       too many length or distance symbols
 *     - raw 1B 03:          invalid literal/length code (fixed 286)
 *     - raw 03 3E 00:       invalid distance code (fixed 30)
 *     - raw 03 02 00:       invalid distance too far back (length 3,
 *                           distance 1, no output before)
 *     - zlib 79 18 03 00:   unknown compression method
 *     - zlib 88 1C 03 00:   invalid window size
 *
 *   The code and its constant data are in their own code resource
 *   (local.mk: -zc). Pointers to the constant data go to zlib and to
 *   ZTLogF only while the routines of this file run, thus the resource
 *   is locked.
 *
 *******************************************************************/

/********************************************************************
 *      Include files
 *******************************************************************/
#include <geos.h>
#include <heap.h>
#include <ec.h>
#include <Ansi/string.h>
#include <zlib.h>
#include "zlibtest.h"

/********************************************************************
 *      Constants and types
 *******************************************************************/

/* Size of the buffers. The plain text must fit in ZTE_plain. */
#define ZTE_BUF         1024
#define ZTE_OUT         2048

/* Upper limit of inflate calls for one case (no endless loop). */
#define ZTE_MAX_CALLS   64

/*
 * Work buffers, in one block that is locked while the cases run.
 */
typedef struct {
    byte    ZTE_plain[ZTE_BUF];     /* plain text */
    byte    ZTE_comp[ZTE_BUF];      /* good zlib stream of the text */
    byte    ZTE_in[ZTE_BUF];        /* input of the current case */
    byte    ZTE_out[ZTE_OUT];       /* output of the current case */
    word    ZTE_plainLen;
    word    ZTE_compLen;
} ZTErrBuf;

/*
 * One bad stream for inflate. The name is an array and not a pointer:
 * with -zc the table is in the movable code resource, and a pointer in
 * constant data would need a relocation to this resource.
 */
typedef struct {
    char        ZTB_name[28];
    sword       ZTB_wbits;          /* for inflateInit2 */
    word        ZTB_len;
    byte        ZTB_data[5];
} ZTBadStream;

/********************************************************************
 *      Data
 *******************************************************************/

static const char zteText[] =
    "the geos window stream block data of inflate deflate memory ";

static const char zteDict[] = "window stream block deflate";
static const char zteBadDict[] = "not the dictionary";

static const ZTBadStream zteBad[] = {
    { "raw invalid block type",    -15, 1, { 0x07 } },
    { "raw stored lengths",        -15, 5, { 0x01, 0x00, 0x00, 0x00, 0x00 } },
    { "raw too many symbols",      -15, 3, { 0xF5, 0x00, 0x00 } },
    { "raw invalid literal code",  -15, 2, { 0x1B, 0x03 } },
    { "raw invalid distance code", -15, 3, { 0x03, 0x3E, 0x00 } },
    { "raw distance too far back", -15, 3, { 0x03, 0x02, 0x00 } },
    { "zlib unknown method",        15, 4, { 0x79, 0x18, 0x03, 0x00 } },
    { "zlib invalid window size",   15, 4, { 0x88, 0x1C, 0x03, 0x00 } }
};

#define ZTE_NUM_BAD     (sizeof(zteBad) / sizeof(zteBad[0]))

/********************************************************************
 *      Helpers
 *******************************************************************/

/*
 * Log one result: return code, z->msg and the stream counters.
 */
static void
ZTErrLog(const char *nameP, int ret, const z_stream *zP)
{
    ZTLogF("%s: %d, msg \"%s\", in %lu, out %lu", nameP, ret,
           (zP->msg != (char *)0) ? zP->msg : "-", zP->total_in,
           zP->total_out);
}

/*
 * Log only a return code.
 */
static void
ZTErrCode(const char *nameP, int ret)
{
    ZTLogF("%s: %d", nameP, ret);
}

/*%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%
 *
 * FUNCTION:    ZTErrInflate
 *
 * DESCRIPTION: Inflate ZTE_in with one inflateInit2 stream. Log the
 *              code of the last inflate call, and the code of one more
 *              call without new input.
 *
 * PARAMETERS:  bP      - locked work buffers, input in ZTE_in
 *              nameP   - name of the case
 *              wbits   - windowBits for inflateInit2
 *              len     - length of the input
 *              outMax  - output space for each call (<= ZTE_OUT)
 *              flush   - flush value for each call
 *
 * STRATEGY:    Call inflate while it returns Z_OK and fills the
 *              output. The second call shows if an error stays.
 *
 *%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%*/
static void
ZTErrInflate(ZTErrBuf *bP, const char *nameP, int wbits, word len,
             word outMax, int flush)
{
    z_stream    zs;
    int         ret;
    int         ret2;
    word        calls;

    EC_BOUNDS(bP);
    EC_ERROR_IF(len > ZTE_BUF || outMax > ZTE_OUT, -1);

    memset(&zs, 0, sizeof(zs));
    ret = inflateInit2(&zs, wbits);
    if (ret != Z_OK) {
        ZTErrLog(nameP, ret, &zs);
        return;
    }

    zs.next_in = bP->ZTE_in;
    zs.avail_in = len;
    calls = 0;
    do {
        zs.next_out = bP->ZTE_out;
        zs.avail_out = outMax;
        ret = inflate(&zs, flush);
    } while (ret == Z_OK && zs.avail_out == 0 && ++calls < ZTE_MAX_CALLS);

    zs.next_out = bP->ZTE_out;
    zs.avail_out = outMax;
    ret2 = inflate(&zs, flush);

    ZTLogF("%s: %d then %d, msg \"%s\", in %lu, out %lu", nameP, ret, ret2,
           (zs.msg != (char *)0) ? zs.msg : "-", zs.total_in, zs.total_out);
    inflateEnd(&zs);
}

/*
 * Copy the good stream to ZTE_in and change one byte. A negative
 * index counts from the end.
 */
static void
ZTErrPatch(ZTErrBuf *bP, sword idx, byte xorVal)
{
    EC_BOUNDS(bP);

    memcpy(bP->ZTE_in, bP->ZTE_comp, bP->ZTE_compLen);
    if (idx < 0) {
        idx += bP->ZTE_compLen;
    }
    bP->ZTE_in[idx] ^= xorVal;
}

/********************************************************************
 *      Groups of cases
 *******************************************************************/

/*
 * Bad parameters of the init routines.
 */
static void
ZTErrInit(void)
{
    z_stream    zs;
    int         ret;

    /* deflateInit2: level, method, windowBits, memLevel, strategy. */
    memset(&zs, 0, sizeof(zs));
    ret = deflateInit2(&zs, 6, Z_DEFLATED, 15, 7, Z_DEFAULT_STRATEGY);
    ZTErrLog("deflateInit2 wbits 15", ret, &zs);
    if (ret == Z_OK) deflateEnd(&zs);

    memset(&zs, 0, sizeof(zs));
    ret = deflateInit2(&zs, 6, Z_DEFLATED, 14, 8, Z_DEFAULT_STRATEGY);
    ZTErrLog("deflateInit2 memLevel 8", ret, &zs);
    if (ret == Z_OK) deflateEnd(&zs);

    memset(&zs, 0, sizeof(zs));
    ret = deflateInit2(&zs, 6, Z_DEFLATED, 7, 7, Z_DEFAULT_STRATEGY);
    ZTErrLog("deflateInit2 wbits 7", ret, &zs);
    if (ret == Z_OK) deflateEnd(&zs);

    memset(&zs, 0, sizeof(zs));
    ret = deflateInit2(&zs, 6, Z_DEFLATED, 8, 1, Z_DEFAULT_STRATEGY);
    ZTErrLog("deflateInit2 wbits 8 mem 1", ret, &zs);
    if (ret == Z_OK) deflateEnd(&zs);

    memset(&zs, 0, sizeof(zs));
    ret = deflateInit2(&zs, 6, Z_DEFLATED, 14, 0, Z_DEFAULT_STRATEGY);
    ZTErrLog("deflateInit2 memLevel 0", ret, &zs);
    if (ret == Z_OK) deflateEnd(&zs);

    memset(&zs, 0, sizeof(zs));
    ret = deflateInit2(&zs, 10, Z_DEFLATED, 14, 7, Z_DEFAULT_STRATEGY);
    ZTErrLog("deflateInit2 level 10", ret, &zs);
    if (ret == Z_OK) deflateEnd(&zs);

    memset(&zs, 0, sizeof(zs));
    ret = deflateInit2(&zs, -1, Z_DEFLATED, 14, 7, Z_DEFAULT_STRATEGY);
    ZTErrLog("deflateInit2 level -1", ret, &zs);
    if (ret == Z_OK) deflateEnd(&zs);

    memset(&zs, 0, sizeof(zs));
    ret = deflateInit2(&zs, -2, Z_DEFLATED, 14, 7, Z_DEFAULT_STRATEGY);
    ZTErrLog("deflateInit2 level -2", ret, &zs);
    if (ret == Z_OK) deflateEnd(&zs);

    memset(&zs, 0, sizeof(zs));
    ret = deflateInit2(&zs, 6, 7, 14, 7, Z_DEFAULT_STRATEGY);
    ZTErrLog("deflateInit2 method 7", ret, &zs);
    if (ret == Z_OK) deflateEnd(&zs);

    memset(&zs, 0, sizeof(zs));
    ret = deflateInit2(&zs, 6, Z_DEFLATED, 14, 7, 3);
    ZTErrLog("deflateInit2 strategy 3", ret, &zs);
    if (ret == Z_OK) deflateEnd(&zs);

    /* Version and structure size checks. */
    memset(&zs, 0, sizeof(zs));
    ret = deflateInit_(&zs, 6, "2.0.0", sizeof(z_stream));
    ZTErrLog("deflateInit_ version 2.0.0", ret, &zs);
    if (ret == Z_OK) deflateEnd(&zs);

    memset(&zs, 0, sizeof(zs));
    ret = deflateInit_(&zs, 6, "1.0", sizeof(z_stream));
    ZTErrLog("deflateInit_ version 1.0", ret, &zs);
    if (ret == Z_OK) deflateEnd(&zs);

    memset(&zs, 0, sizeof(zs));
    ret = deflateInit_(&zs, 6, ZLIB_VERSION, sizeof(z_stream) + 2);
    ZTErrLog("deflateInit_ wrong size", ret, &zs);
    if (ret == Z_OK) deflateEnd(&zs);

    memset(&zs, 0, sizeof(zs));
    ret = deflateInit_(&zs, 6, (const char *)0, sizeof(z_stream));
    ZTErrLog("deflateInit_ version NULL", ret, &zs);
    if (ret == Z_OK) deflateEnd(&zs);

    ret = deflateInit_((z_streamp)0, 6, ZLIB_VERSION, sizeof(z_stream));
    ZTErrCode("deflateInit_ stream NULL", ret);

    /* inflateInit2: windowBits. */
    memset(&zs, 0, sizeof(zs));
    ret = inflateInit2(&zs, 7);
    ZTErrLog("inflateInit2 7", ret, &zs);
    if (ret == Z_OK) inflateEnd(&zs);

    memset(&zs, 0, sizeof(zs));
    ret = inflateInit2(&zs, 16);
    ZTErrLog("inflateInit2 16", ret, &zs);
    if (ret == Z_OK) inflateEnd(&zs);

    memset(&zs, 0, sizeof(zs));
    ret = inflateInit2(&zs, -7);
    ZTErrLog("inflateInit2 -7", ret, &zs);
    if (ret == Z_OK) inflateEnd(&zs);

    memset(&zs, 0, sizeof(zs));
    ret = inflateInit2(&zs, -16);
    ZTErrLog("inflateInit2 -16", ret, &zs);
    if (ret == Z_OK) inflateEnd(&zs);

    memset(&zs, 0, sizeof(zs));
    ret = inflateInit2(&zs, 8);
    ZTErrLog("inflateInit2 8", ret, &zs);
    if (ret == Z_OK) inflateEnd(&zs);

    memset(&zs, 0, sizeof(zs));
    ret = inflateInit_(&zs, "2.0.0", sizeof(z_stream));
    ZTErrLog("inflateInit_ version 2.0.0", ret, &zs);
    if (ret == Z_OK) inflateEnd(&zs);

    memset(&zs, 0, sizeof(zs));
    ret = inflateInit_(&zs, ZLIB_VERSION, sizeof(z_stream) + 2);
    ZTErrLog("inflateInit_ wrong size", ret, &zs);
    if (ret == Z_OK) inflateEnd(&zs);

    ret = inflateInit_((z_streamp)0, ZLIB_VERSION, sizeof(z_stream));
    ZTErrCode("inflateInit_ stream NULL", ret);
}

/*
 * Bad use of deflate and of the other deflate routines.
 */
static void
ZTErrDeflate(ZTErrBuf *bP)
{
    z_stream    zs;
    int         ret;

    EC_BOUNDS(bP);

    ZTErrCode("deflate stream NULL", deflate((z_streamp)0, Z_NO_FLUSH));
    ZTErrCode("deflateEnd stream NULL", deflateEnd((z_streamp)0));
    ZTErrCode("deflateReset stream NULL", deflateReset((z_streamp)0));
    ZTErrCode("deflateParams stream NULL", deflateParams((z_streamp)0, 6, 0));

    memset(&zs, 0, sizeof(zs));
    ret = deflateInit(&zs, 6);
    if (ret != Z_OK) {
        ZTErrLog("deflateInit", ret, &zs);
        return;
    }

    /* Parameter errors on an open stream. */
    zs.next_in = bP->ZTE_plain;
    zs.avail_in = bP->ZTE_plainLen;
    zs.next_out = (Bytef *)0;
    zs.avail_out = ZTE_OUT;
    ZTErrLog("deflate next_out NULL", deflate(&zs, Z_NO_FLUSH), &zs);

    zs.next_out = bP->ZTE_out;
    zs.avail_out = 0;
    ZTErrLog("deflate avail_out 0", deflate(&zs, Z_NO_FLUSH), &zs);

    zs.avail_out = ZTE_OUT;
    ZTErrLog("deflate flush 5", deflate(&zs, 5), &zs);

    zs.next_in = (Bytef *)0;
    ZTErrLog("deflate next_in NULL", deflate(&zs, Z_NO_FLUSH), &zs);

    zs.next_in = bP->ZTE_plain;
    ZTErrLog("deflateParams level 10", deflateParams(&zs, 10, 0), &zs);
    ZTErrLog("deflateParams strategy 3", deflateParams(&zs, 6, 3), &zs);

    /* Take part of the input, then end the stream while it is busy. */
    zs.avail_in = 100;
    ZTErrLog("deflate 100 bytes", deflate(&zs, Z_NO_FLUSH), &zs);
    ZTErrLog("deflateSetDictionary busy",
             deflateSetDictionary(&zs, (const Bytef *)zteDict,
                                  sizeof(zteDict) - 1), &zs);
    ZTErrLog("deflateEnd busy", deflateEnd(&zs), &zs);
    ZTErrLog("deflateEnd twice", deflateEnd(&zs), &zs);

    /* Calls after Z_FINISH. */
    memset(&zs, 0, sizeof(zs));
    ret = deflateInit(&zs, 6);
    if (ret != Z_OK) {
        ZTErrLog("deflateInit", ret, &zs);
        return;
    }
    zs.next_in = bP->ZTE_plain;
    zs.avail_in = bP->ZTE_plainLen;
    zs.next_out = bP->ZTE_out;
    zs.avail_out = ZTE_OUT;
    ZTErrLog("deflate Z_FINISH", deflate(&zs, Z_FINISH), &zs);
    ZTErrLog("deflate Z_FINISH again", deflate(&zs, Z_FINISH), &zs);
    ZTErrLog("deflate Z_NO_FLUSH after end", deflate(&zs, Z_NO_FLUSH), &zs);
    zs.next_in = bP->ZTE_plain;
    zs.avail_in = 10;
    ZTErrLog("deflate Z_FINISH new input", deflate(&zs, Z_FINISH), &zs);
    ZTErrLog("deflateEnd after end", deflateEnd(&zs), &zs);

    /* Small output buffer with Z_FINISH. */
    memset(&zs, 0, sizeof(zs));
    ret = deflateInit(&zs, 6);
    if (ret != Z_OK) {
        ZTErrLog("deflateInit", ret, &zs);
        return;
    }
    zs.next_in = bP->ZTE_plain;
    zs.avail_in = bP->ZTE_plainLen;
    zs.next_out = bP->ZTE_out;
    zs.avail_out = 8;
    ZTErrLog("deflate Z_FINISH out 8", deflate(&zs, Z_FINISH), &zs);
    zs.avail_out = 0;
    ZTErrLog("deflate Z_FINISH out 0", deflate(&zs, Z_FINISH), &zs);
    ZTErrLog("deflateEnd not done", deflateEnd(&zs), &zs);
}

/*
 * Bad streams and bad use of inflate.
 */
static void
ZTErrInflateCases(ZTErrBuf *bP)
{
    z_stream    zs;
    word        i;
    int         ret;

    EC_BOUNDS(bP);

    ZTErrCode("inflate stream NULL", inflate((z_streamp)0, Z_NO_FLUSH));
    ZTErrCode("inflateEnd stream NULL", inflateEnd((z_streamp)0));
    ZTErrCode("inflateReset stream NULL", inflateReset((z_streamp)0));
    ZTErrCode("inflateSync stream NULL", inflateSync((z_streamp)0));

    /* The good stream, then changed copies of it. */
    memcpy(bP->ZTE_in, bP->ZTE_comp, bP->ZTE_compLen);
    ZTErrInflate(bP, "good stream", 15, bP->ZTE_compLen, ZTE_OUT, Z_NO_FLUSH);
    ZTErrInflate(bP, "good stream Z_FINISH", 15, bP->ZTE_compLen, ZTE_OUT,
                 Z_FINISH);
    ZTErrInflate(bP, "good stream out 16", 15, bP->ZTE_compLen, 16,
                 Z_NO_FLUSH);
    ZTErrInflate(bP, "good stream Z_FINISH out 16", 15, bP->ZTE_compLen, 16,
                 Z_FINISH);
    ZTErrInflate(bP, "good stream window 8", 8, bP->ZTE_compLen, ZTE_OUT,
                 Z_NO_FLUSH);
    ZTErrInflate(bP, "good stream as raw", -15, bP->ZTE_compLen, ZTE_OUT,
                 Z_NO_FLUSH);
    ZTErrInflate(bP, "truncated (no check)", 15, bP->ZTE_compLen - 4,
                 ZTE_OUT, Z_NO_FLUSH);
    ZTErrInflate(bP, "truncated (no check) Z_FINISH", 15,
                 bP->ZTE_compLen - 4, ZTE_OUT, Z_FINISH);
    ZTErrInflate(bP, "truncated (half)", 15, bP->ZTE_compLen / 2, ZTE_OUT,
                 Z_NO_FLUSH);
    ZTErrInflate(bP, "empty input", 15, 0, ZTE_OUT, Z_NO_FLUSH);

    ZTErrPatch(bP, 1, 0x01);
    ZTErrInflate(bP, "header check", 15, bP->ZTE_compLen, ZTE_OUT, Z_NO_FLUSH);
    ZTErrPatch(bP, -1, 0xFF);
    ZTErrInflate(bP, "data check", 15, bP->ZTE_compLen, ZTE_OUT, Z_NO_FLUSH);
    /* Bits 1 and 2 of byte 2 are BTYPE of the first block: make it 3. */
    ZTErrPatch(bP, 2, (byte)(~bP->ZTE_comp[2] & 0x06));
    ZTErrInflate(bP, "first block type 3", 15, bP->ZTE_compLen, ZTE_OUT,
                 Z_NO_FLUSH);

    /* Hand-made bad streams. */
    for (i = 0; i < ZTE_NUM_BAD; i++) {
        memcpy(bP->ZTE_in, zteBad[i].ZTB_data, zteBad[i].ZTB_len);
        ZTErrInflate(bP, zteBad[i].ZTB_name, zteBad[i].ZTB_wbits,
                     zteBad[i].ZTB_len, ZTE_OUT, Z_NO_FLUSH);
    }

    /* Parameter errors on an open stream. */
    memset(&zs, 0, sizeof(zs));
    ret = inflateInit(&zs);
    if (ret != Z_OK) {
        ZTErrLog("inflateInit", ret, &zs);
        return;
    }
    zs.next_in = (Bytef *)0;
    zs.avail_in = 0;
    zs.next_out = bP->ZTE_out;
    zs.avail_out = ZTE_OUT;
    ZTErrLog("inflate next_in NULL", inflate(&zs, Z_NO_FLUSH), &zs);
    ZTErrLog("inflateSyncPoint new stream", inflateSyncPoint(&zs), &zs);
    ZTErrLog("inflateSetDictionary not needed",
             inflateSetDictionary(&zs, (const Bytef *)zteDict,
                                  sizeof(zteDict) - 1), &zs);
    zs.next_in = bP->ZTE_in;
    zs.avail_in = 0;
    ZTErrLog("inflateSync no input", inflateSync(&zs), &zs);
    memset(bP->ZTE_in, 0x55, 16);
    zs.avail_in = 16;
    ZTErrLog("inflateSync garbage", inflateSync(&zs), &zs);
    ZTErrLog("inflateEnd", inflateEnd(&zs), &zs);
    ZTErrLog("inflateEnd twice", inflateEnd(&zs), &zs);
}

/*
 * Stream with a preset dictionary: Z_NEED_DICT, a wrong dictionary,
 * then the correct dictionary.
 */
static void
ZTErrDict(ZTErrBuf *bP)
{
    z_stream    zs;
    word        len;
    int         ret;

    EC_BOUNDS(bP);

    memset(&zs, 0, sizeof(zs));
    ret = deflateInit(&zs, 6);
    if (ret != Z_OK) {
        ZTErrLog("deflateInit", ret, &zs);
        return;
    }
    ZTErrLog("deflateSetDictionary",
             deflateSetDictionary(&zs, (const Bytef *)zteDict,
                                  sizeof(zteDict) - 1), &zs);
    zs.next_in = bP->ZTE_plain;
    zs.avail_in = bP->ZTE_plainLen;
    zs.next_out = bP->ZTE_in;
    zs.avail_out = ZTE_BUF;
    ret = deflate(&zs, Z_FINISH);
    len = (word)zs.total_out;
    deflateEnd(&zs);
    if (ret != Z_STREAM_END) {
        ZTErrCode("deflate with dictionary", ret);
        return;
    }

    memset(&zs, 0, sizeof(zs));
    ret = inflateInit(&zs);
    if (ret != Z_OK) {
        ZTErrLog("inflateInit", ret, &zs);
        return;
    }
    zs.next_in = bP->ZTE_in;
    zs.avail_in = len;
    zs.next_out = bP->ZTE_out;
    zs.avail_out = ZTE_OUT;
    ret = inflate(&zs, Z_NO_FLUSH);
    ZTErrLog("inflate needs dictionary", ret, &zs);
    ZTLogF("  adler %08lx, dictionary adler %08lx", zs.adler,
           adler32(adler32(0L, Z_NULL, 0), (const Bytef *)zteDict,
                   sizeof(zteDict) - 1));
    ZTErrLog("inflateSetDictionary wrong",
             inflateSetDictionary(&zs, (const Bytef *)zteBadDict,
                                  sizeof(zteBadDict) - 1), &zs);
    ZTErrLog("inflateSetDictionary correct",
             inflateSetDictionary(&zs, (const Bytef *)zteDict,
                                  sizeof(zteDict) - 1), &zs);
    ZTErrLog("inflate after dictionary", inflate(&zs, Z_NO_FLUSH), &zs);
    inflateEnd(&zs);

    /*
     * Second stream: call inflate again instead of inflateSetDictionary.
     * zlib 1.1 then sets the stream to the bad state, thus this case
     * needs its own stream.
     */
    memset(&zs, 0, sizeof(zs));
    ret = inflateInit(&zs);
    if (ret != Z_OK) {
        ZTErrLog("inflateInit", ret, &zs);
        return;
    }
    zs.next_in = bP->ZTE_in;
    zs.avail_in = len;
    zs.next_out = bP->ZTE_out;
    zs.avail_out = ZTE_OUT;
    ZTErrLog("inflate needs dictionary (2)", inflate(&zs, Z_NO_FLUSH), &zs);
    ZTErrLog("inflate again", inflate(&zs, Z_NO_FLUSH), &zs);
    ZTErrLog("inflateSetDictionary after that",
             inflateSetDictionary(&zs, (const Bytef *)zteDict,
                                  sizeof(zteDict) - 1), &zs);
    inflateEnd(&zs);
}

/*
 * Utility routines: compress, uncompress, zError and the checksums.
 */
static void
ZTErrUtil(ZTErrBuf *bP)
{
    uLongf  destLen;
    word    i;

    EC_BOUNDS(bP);

    destLen = ZTE_OUT;
    ZTErrCode("compress2 level 10",
              compress2(bP->ZTE_out, &destLen, bP->ZTE_plain,
                        bP->ZTE_plainLen, 10));
    destLen = 8;
    ZTErrCode("compress dest 8",
              compress(bP->ZTE_out, &destLen, bP->ZTE_plain,
                       bP->ZTE_plainLen));
    destLen = 8;
    ZTErrCode("uncompress dest 8",
              uncompress(bP->ZTE_out, &destLen, bP->ZTE_comp,
                         bP->ZTE_compLen));
    destLen = ZTE_OUT;
    ZTErrCode("uncompress truncated",
              uncompress(bP->ZTE_out, &destLen, bP->ZTE_comp,
                         bP->ZTE_compLen - 4));
    ZTErrPatch(bP, -1, 0xFF);
    destLen = ZTE_OUT;
    ZTErrCode("uncompress data check",
              uncompress(bP->ZTE_out, &destLen, bP->ZTE_in,
                         bP->ZTE_compLen));

    for (i = 0; i <= 8; i++) {
        ZTLogF("zError(%d): \"%s\"", 2 - (int)i, zError(2 - (int)i));
    }
    ZTLogF("crc32(0, NULL, 0) = %lu, adler32(0, NULL, 0) = %lu",
           crc32(0L, Z_NULL, 0), adler32(0L, Z_NULL, 0));
    ZTLogF("crc32(text) = %08lx, adler32(text) = %08lx",
           crc32(0L, bP->ZTE_plain, bP->ZTE_plainLen),
           adler32(1L, bP->ZTE_plain, bP->ZTE_plainLen));
}

/********************************************************************
 *      Entry point
 *******************************************************************/

/*%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%
 *
 * FUNCTION:    ZTErrRun
 *
 * DESCRIPTION: Make the plain text and its good zlib stream, then run
 *              all error cases.
 *
 * STRATEGY:    One movable block holds all buffers. It is locked while
 *              the cases run and freed at the end.
 *
 *%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%*/
void _pascal
ZTErrRun(void)
{
    MemHandle   bufH;
    ZTErrBuf   *bP;
    uLongf      compLen;
    word        i;
    int         ret;

    bufH = MemAlloc(sizeof(ZTErrBuf), HF_SWAPABLE, HAF_ZERO_INIT);
    if (bufH == NullHandle) {
        ZTLogF("ERROR: no memory for the error buffers");
        return;
    }
    bP = (ZTErrBuf *)MemLock(bufH);

    /*
     * Plain text: the text line 12 times (720 bytes).
     */
    bP->ZTE_plainLen = 0;
    for (i = 0; i < 12; i++) {
        memcpy(bP->ZTE_plain + bP->ZTE_plainLen, zteText,
               sizeof(zteText) - 1);
        bP->ZTE_plainLen += sizeof(zteText) - 1;
    }
    EC_ERROR_IF(bP->ZTE_plainLen > ZTE_BUF, -1);

    compLen = ZTE_BUF;
    ret = compress(bP->ZTE_comp, &compLen, bP->ZTE_plain, bP->ZTE_plainLen);
    if (ret != Z_OK) {
        ZTErrCode("ERROR: compress of the text", ret);
        goto done;
    }
    bP->ZTE_compLen = (word)compLen;
    ZTLogF("text %u bytes, stream %u bytes", bP->ZTE_plainLen,
           bP->ZTE_compLen);

    ZTLogF("");
    ZTErrInit();
    ZTLogF("");
    ZTErrDeflate(bP);
    ZTLogF("");
    ZTErrInflateCases(bP);
    ZTLogF("");
    ZTErrDict(bP);
    ZTLogF("");
    ZTErrUtil(bP);

done:
    MemFree(bufH);
}
