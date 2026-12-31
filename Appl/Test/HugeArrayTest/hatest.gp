name            hatest.app
longname        "HugeArray Test"

type            appl, process, single
class           HATProcessClass
appobj          HATApp

tokenchars      "HATS"
tokenid         8

heapspace       60k
stack           4000

library         geos
library         ui
library         ansic

resource        AppResource ui-object
resource        Interface   ui-object
