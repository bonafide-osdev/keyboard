MODULE_NAME = keyboard
C_CODE = main.c ps2.c keys.c mouse.c
ASM_CODE =
CLEAN =
ALL_TARGETS =

LDOPTS = $(STAGING)/lib/libdevmgr.a $(STAGING)/lib/libcon.a
ALL_OBJS = $(STAGING)/lib/libdevmgr.a $(STAGING)/lib/libcon.a

include $(BUILD_HELPERS)/Makefile.user
