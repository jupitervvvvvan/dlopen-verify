# macOS: build test dylib and verification binary

CC       := clang
CFLAGS   := -Wall -Wextra -O2 -g
LDFLAGS  :=
DYLIB    := libtest.dylib
BIN      := dlopen-ver

.PHONY: all clean run

all: $(DYLIB) $(BIN)

$(DYLIB): testlib.c
	$(CC) $(CFLAGS) -dynamiclib -o $@ $< \
		-install_name @loader_path/$(DYLIB)

$(BIN): main.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

clean:
	rm -f $(DYLIB) $(BIN)

run: all
	./$(BIN)
