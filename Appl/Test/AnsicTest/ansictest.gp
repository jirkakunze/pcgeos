name            ansictes.app
longname        "Ansic Test"

type            appl, process, single
class           ATProcessClass
appobj          ATApp

tokenchars      "ANTS"
tokenid         8

heapspace       40k
# sscanf and fscanf need up to 600 bytes, the kernel 900 to load math.
stack           5000

library         geos
library         ui
library         ansic
# Do not import math here: the scanf tests check that ansic loads it on demand.

resource        AppResource ui-object
resource        Interface   ui-object
