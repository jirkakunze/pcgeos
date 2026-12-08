/********************************************************************
 *
 * PROJECT:     ZlibTest
 * FILE:        zlibtest.h
 *
 * AUTHOR:      Claude/jkunze, 12/2026
 *
 * DESCRIPTION:
 *   Shared types and routines of the ZlibTest application.
 *
 *******************************************************************/
#ifndef _ZLIBTEST_H_
#define _ZLIBTEST_H_

/*
 * Data of one reference stream (see ztref.goc).
 * ZTRI_name is a copy and not a pointer: with -zc the string is in the
 * code resource of ztref.goc, which can move after ZTRefGet returns.
 */
typedef struct {
    optr        ZTRI_data;          /* chunk with the compressed stream */
    char        ZTRI_name[32];      /* short name for the log (a copy) */
    dword       ZTRI_plainLen;      /* length of the plain data */
    dword       ZTRI_plainCrc;      /* CRC-32 of the plain data */
    sword       ZTRI_inflateBits;   /* 0 = inflateInit, else inflateInit2 */
    Boolean     ZTRI_oldFails;      /* build configuration fails */
} ZTRefInfo;

extern Boolean _pascal ZTRefGet(word idx, ZTRefInfo *infoP);

/* Log one line (zlibtest.goc). The line must be shorter than 160 chars. */
extern void _cdecl ZTLogF(const char *fmt, ...);

/* Log the return codes of the zlib error cases (zterr.c). */
extern void _pascal ZTErrRun(void);

#endif /* _ZLIBTEST_H_ */
