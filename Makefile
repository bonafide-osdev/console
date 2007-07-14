MODULE_NAME = console
C_CODE = main.c vc.c vc_io.c pc.c
# (local_con.c isn't used for now: video has the screen. Its login comes back once
# the console can use that)
ASM_CODE =
CLEAN =
ALL_TARGETS =

LDOPTS = $(STAGING)/lib/libauth.a $(STAGING)/lib/libdevmgr.a
ALL_OBJS = $(STAGING)/lib/libauth.a $(STAGING)/lib/libdevmgr.a

include $(BUILD_HELPERS)/Makefile.user
