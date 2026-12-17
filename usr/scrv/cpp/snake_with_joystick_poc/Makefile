CC = gcc
CFLAGS = -std=c99 -Wall -I./include
SRC = src/main.c src/framebuffer.c src/snake.c src/food.c src/input.c src/game_routine.c
OBJ = $(SRC:.c=.o)
EXEC = snake_linuxdc

.PHONY: all run clean

all: $(EXEC) run

$(EXEC): $(OBJ)
	$(CC) -o $(EXEC) $(OBJ)

%.o: %.c
	$(CC) -c $(CFLAGS) $< -o $@

run: $(EXEC)
	@pkill -x $(EXEC) || true
	@if tty | grep -q '/dev/pts'; then \
		echo "Executando em sessao pts: rodando em background"; \
		./$(EXEC) & \
	else \
		echo "Executando em tty fisica: rodando em foreground"; \
		./$(EXEC); \
	fi

clean:
	rm -f $(OBJ) $(EXEC)
