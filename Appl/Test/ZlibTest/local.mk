#include <$(SYSMAKEFILE)>

#
# -zc: put constant data and strings in the code segment. This keeps
#      dgroup (fixed memory) small.
#
XCCOMFLAGS = -zc
