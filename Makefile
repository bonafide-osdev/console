MODULE_NAME = console
C_CODE = main.c vc.c vc_io.c pc.c local_con.c
ASM_CODE =
CLEAN =
ALL_TARGETS =

LDOPTS = $(STAGING)/lib/libauth.a
ALL_OBJS = $(STAGING)/lib/libauth.a

include $(BUILD_HELPERS)/Makefile.user
