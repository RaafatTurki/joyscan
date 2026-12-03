NAME = joyscan
SRC = src
BUILD = build
OBJ = $(BUILD)/obj
GEN = $(BUILD)/gen
FILTER = 'JOYSCAN:|DEBUG:'

RAYLIB_SRC = deps/raylib/src
RAYLIB_LIB = $(RAYLIB_SRC)/libraylib.a

SDL_SRC = deps/SDL
SDL_BUILD = $(BUILD)/sdl
SDL_LIB = $(SDL_BUILD)/libSDL3.a
SDL_CMAKE_FLAGS = -DCMAKE_BUILD_TYPE=Release -DSDL_UNIX_CONSOLE_BUILD=ON -DSDL_SHARED=OFF -DSDL_STATIC=ON \
	-DSDL_TEST_LIBRARY=OFF -DSDL_EXAMPLES=OFF -DSDL_AUDIO=OFF -DSDL_VIDEO=OFF -DSDL_DIALOG=OFF -DSDL_TRAY=OFF \
	-DSDL_HAPTIC=OFF -DSDL_POWER=OFF -DSDL_SENSOR=OFF -DSDL_DBUS=OFF -DSDL_IBUS=OFF -DSDL_LIBURING=OFF

CC = gcc
CFLAGS ?= -O2 -g -Wall -Wextra
CPPFLAGS += -MMD -MP -I$(GEN) $(addprefix -isystem ,$(RAYLIB_SRC) deps/raygui/src deps/nanosvg/src $(SDL_SRC)/include)
LDLIBS = $(SDL_LIB) $(RAYLIB_LIB) -lm -lpthread -ldl -lrt -lX11

.PHONY: compile clean run debug

compile: $(NAME)

$(NAME): $(OBJ)/main.o $(RAYLIB_LIB) $(SDL_LIB)
	$(CC) $(LDFLAGS) $< $(LDLIBS) -o $@

$(OBJ)/main.o: $(SRC)/main.c $(GEN)/generic_svg.inc $(GEN)/dualsense_svg.inc $(GEN)/font_ttf.inc | $(OBJ)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(GEN)/%_svg.inc: assets/controllers/%.svg | $(GEN)
	od -An -v -tx1 $< | sed 's/ \([0-9a-f][0-9a-f]\)/0x\1,/g' > $@

$(GEN)/font_ttf.inc: assets/IBMPlexSans-Medium.ttf | $(GEN)
	od -An -v -tx1 $< | sed 's/ \([0-9a-f][0-9a-f]\)/0x\1,/g' > $@

$(OBJ) $(GEN):
	mkdir -p $@

$(RAYLIB_LIB):
	$(MAKE) -C $(RAYLIB_SRC) PLATFORM=PLATFORM_DESKTOP RAYLIB_LIBTYPE=STATIC

$(SDL_LIB):
	cmake -S $(SDL_SRC) -B $(SDL_BUILD) $(SDL_CMAKE_FLAGS)
	cmake --build $(SDL_BUILD) -j

clean:
	rm -rf $(OBJ) $(GEN) $(NAME)

run: compile
	stdbuf -oL ./$(NAME)

debug: compile
	stdbuf -oL ./$(NAME) --debug | grep -E $(FILTER)

-include $(OBJ)/main.d
