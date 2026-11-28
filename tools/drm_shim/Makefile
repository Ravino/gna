# LD_PRELOAD bridge: legacy GNA misc UAPI -> DRM GEM/DMA UAPI.

CC      ?= cc
CFLAGS  ?= -O2 -g
CFLAGS  += -std=gnu11 -Wall -Wextra -fPIC
LDFLAGS += -shared -Wl,-z,defs

TARGET  := libgna_drm_shim.so
SRC     := gna_drm_shim.c

PREFIX  ?= /usr/local
LIBDIR  ?= $(PREFIX)/lib

all: $(TARGET)

$(TARGET): $(SRC) Makefile
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(SRC) -ldl -pthread

clean:
	rm -f $(TARGET)

install: $(TARGET)
	install -d $(DESTDIR)$(LIBDIR)
	install -m 0755 $(TARGET) $(DESTDIR)$(LIBDIR)/$(TARGET)

.PHONY: all clean install
