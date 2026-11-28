CC ?= gcc
CFLAGS ?= -O2 -Wall
CPPFLAGS += -I../driver/include -I/usr/include/drm

query_params: query_params.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $< -o $@

clean:
	rm -f query_params

.PHONY: clean
