NAME = joyscan
SRC = src
FILTER = 'MAIN:|DEBUG:'

RAYLIB_SRC = deps/raylib/src
RAYLIB_LIB = $(RAYLIB_SRC)/libraylib.a

CC = gcc
CFLAGS ?= -O2 -g -Wall -Wextra
CPPFLAGS += -isystem $(RAYLIB_SRC)
LDLIBS = $(RAYLIB_LIB) -lm -lpthread -ldl -lrt -lX11

.PHONY: compile run debug

compile: $(NAME)

$(NAME): $(SRC)/main.c $(RAYLIB_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LDLIBS) -o $@

$(RAYLIB_LIB):
	$(MAKE) -C $(RAYLIB_SRC) PLATFORM=PLATFORM_DESKTOP RAYLIB_LIBTYPE=STATIC

run: compile
	stdbuf -oL ./$(NAME)

debug: compile
	stdbuf -oL ./$(NAME) | grep -E $(FILTER)
