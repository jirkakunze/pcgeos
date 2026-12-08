##############################################################################
#
# PROJECT:      ZlibTest
# FILE:         zlibtest.gp
#
# AUTHOR:       Claude/jkunze, 12/2026
#
# DESCRIPTION:
#       Geode parameters of the zlib regression test and benchmark.
#
##############################################################################

name            zlibtest.app
longname        "Zlib Test"

type            appl, process, single
class           ZTProcessClass
appobj          ZTApp

tokenchars      "ZLTS"
tokenid         8

#
# The own blocks of the app are about 28 KB (benchmark data). A zlib 1.1
# deflate stream adds about 120 KB of fixed memory for a short time.
# ATTENTION: heapspace does not include this peak, because a large value
# makes the real mode heap check fail. Phase 4 of the zlib update makes
# the deflate memory movable, then this value is correct again.
#
heapspace       40k

library         geos
library         ui
library         ansic
library         zlib

resource        AppResource ui-object
resource        Interface   ui-object
resource        ZTRef1      lmem shared read-only
resource        ZTRef2      lmem shared read-only
resource        ZTRef3      lmem shared read-only
resource        ZTRef4      lmem shared read-only
resource        ZTRef5      lmem shared read-only
resource        ZTRef6      lmem shared read-only
resource        ZTRef7      lmem shared read-only
