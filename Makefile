NAME=joyscan
CFLAGS=-lraylib
SRC=src
FILTER='MAIN:|DEBUG:'

compile:
	gcc $(CFLAGS) ./$(SRC)/main.c -o $(NAME)

run: compile
	stdbuf -oL ./$(NAME)

debug: compile
	stdbuf -oL ./$(NAME) | grep -E $(FILTER)
