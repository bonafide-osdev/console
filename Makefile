MODULE_NAME = console
C_CODE = main.c users.c vc.c vc_io.c size.c windows.c pc.c caps.c input.c output.c views.c
ASM_CODE =
CLEAN =
ALL_TARGETS =

LDOPTS = $(STAGING)/lib/libauth.a $(STAGING)/lib/libdevmgr.a
ALL_OBJS = $(STAGING)/lib/libauth.a $(STAGING)/lib/libdevmgr.a

include $(BUILD_HELPERS)/Makefile.user
