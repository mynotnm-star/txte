CC ?= cc
PKG_CONFIG ?= pkg-config

CFLAGS ?= -g -O1
override CFLAGS += -std=c11 -Wall -Wextra -Wpedantic
# POSIX-функции (mkstemp, fdopen, fchmod) нужно запросить явно: pkg-config
# не везде делает это за нас. Его значение _XOPEN_SOURCE заменяется нашим.
override CPPFLAGS += -D_XOPEN_SOURCE=700 -Iinclude -MMD -MP \
    $(filter-out -D_XOPEN_SOURCE%,$(shell $(PKG_CONFIG) --cflags notcurses-core))
LDLIBS += $(shell $(PKG_CONFIG) --libs notcurses-core)

# Без этой проверки сборка падает позже с малопонятной ошибкой про notcurses.h.
ifneq ($(MAKECMDGOALS),clean)
ifneq ($(shell $(PKG_CONFIG) --exists notcurses-core && echo yes),yes)
$(error Не найдена notcurses-core. На NixOS выполните: nix-shell)
endif
endif

BUILD := build
SRC := $(wildcard src/*.c)
OBJ := $(SRC:src/%.c=$(BUILD)/%.o)

.PHONY: all test asan clean

all: $(BUILD)/txte

$(BUILD)/txte: $(OBJ)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(BUILD)/%.o: src/%.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/test_buffer: tests/test_buffer.c $(BUILD)/buffer.o | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) $^ -o $@

$(BUILD):
	mkdir -p $@

$(BUILD)/test_editor: tests/test_editor.c $(BUILD)/editor.o $(BUILD)/buffer.o | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) $^ -o $@

test: $(BUILD)/test_buffer $(BUILD)/test_editor
	./$(BUILD)/test_buffer
	./$(BUILD)/test_editor

# Отдельный каталог, чтобы не смешивать объектные файлы с обычной сборкой.
asan:
	$(MAKE) BUILD=build-asan CFLAGS="-g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all" all test

clean:
	rm -rf build build-asan

-include $(wildcard $(BUILD)/*.d)
