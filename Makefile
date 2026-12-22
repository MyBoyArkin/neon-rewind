TARGET = neon_rewind
OBJS = main.o
CFLAGS = -O2 -G0 -Wall
LIBS = -lpspgum -lpspgu -lpspaudiolib -lpspaudio -lm
BUILD_PRX = 1
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Neon Rewind
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
