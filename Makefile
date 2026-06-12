IMPL_CFLAGS = -std=c99 -pedantic -D_DEFAULT_SOURCE -DLOG_USE_COLOR -D_XOPEN_SOURCE -ggdb3
CFLAGS = ${IMPL_CFLAGS}

MAIN = sgautil.c
EXE = sgautil

sgautil: $(MAIN)
	$(CC) $(CFLAGS) -o $@ $(MAIN)

static: $(MAIN)
	$(CC) $(CFLAGS) -static -o $(EXE) $(MAIN)

clean:
	rm -f $(EXE)
