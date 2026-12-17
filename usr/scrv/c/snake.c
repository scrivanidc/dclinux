#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <termios.h>
#include <fcntl.h>
#include <time.h>

#define WIDTH 60
#define HEIGHT 20
#define SNAKE_MAX 200

struct termios orig_term;

void reset_terminal() {
    tcsetattr(STDIN_FILENO, TCSANOW, &orig_term);
}

void init_terminal() {
    struct termios new_term;
    tcgetattr(STDIN_FILENO, &orig_term);
    new_term = orig_term;
    new_term.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &new_term);
    atexit(reset_terminal);
}

int kbhit() {
    int oldf;
    char ch;
    oldf = fcntl(STDIN_FILENO, F_GETFL, 0);
    fcntl(STDIN_FILENO, F_SETFL, oldf | O_NONBLOCK);
    ch = getchar();
    fcntl(STDIN_FILENO, F_SETFL, oldf);
    if (ch != EOF) {
        ungetc(ch, stdin);
        return 1;
    }
    return 0;
}

/* Converte nível de velocidade 1-7 para delay em microssegundos */
int speed_from_level(int level) {
    switch(level) {
        case 1: return 300000;
        case 2: return 200000;
        case 3: return 150000;
        case 4: return 100000;
        case 5: return 90000;
        case 6: return 50000;
        case 7: return 20000;
        default: return 150000;
    }
}

int main() {
    int snake_x[SNAKE_MAX], snake_y[SNAKE_MAX];
    int snake_len = 5;
    int dir_x = 1, dir_y = 0;
    int apple_x, apple_y;
    int score = 0;
    int speed_level = 3; /* inicial: médio */
    int speed;
    int i, x, y;
    char input;

    srand(time(NULL));

    for (i = 0; i < snake_len; i++) {
        snake_x[i] = WIDTH/2 - i;
        snake_y[i] = HEIGHT/2;
    }

    apple_x = rand() % WIDTH;
    apple_y = rand() % HEIGHT;

    init_terminal();

    while (1) {
        if (kbhit()) {
            input = getchar();
            if (input == 'w' && dir_y == 0) { dir_x = 0; dir_y = -1; }
            if (input == 's' && dir_y == 0) { dir_x = 0; dir_y = 1; }
            if (input == 'a' && dir_x == 0) { dir_x = -1; dir_y = 0; }
            if (input == 'd' && dir_x == 0) { dir_x = 1; dir_y = 0; }
            if (input == 'q') break;
            if (input >= '1' && input <= '7') speed_level = input - '0';
        }

        speed = speed_from_level(speed_level);

        /* Move corpo */
        for (i = snake_len-1; i > 0; i--) {
            snake_x[i] = snake_x[i-1];
            snake_y[i] = snake_y[i-1];
        }
        snake_x[0] += dir_x;
        snake_y[0] += dir_y;

        /* Colisão paredes */
        if (snake_x[0] < 0 || snake_x[0] >= WIDTH || snake_y[0] < 0 || snake_y[0] >= HEIGHT) break;

        /* Colisão corpo */
        for (i = 1; i < snake_len; i++) {
            if (snake_x[0] == snake_x[i] && snake_y[0] == snake_y[i]) goto fim;
        }

        /* Comer maçã */
        if (snake_x[0] == apple_x && snake_y[0] == apple_y) {
            if (snake_len < SNAKE_MAX) snake_len++;
            score++;
            apple_x = rand() % WIDTH;
            apple_y = rand() % HEIGHT;
        }

        /* Desenhar */
        system("clear");
        for (y = 0; y < HEIGHT; y++) {
            for (x = 0; x < WIDTH; x++) {
                int printed = 0;
                if (x == apple_x && y == apple_y) { putchar('@'); printed = 1; }
                for (i = 0; i < snake_len; i++) {
                    if (x == snake_x[i] && y == snake_y[i]) { putchar('O'); printed = 1; }
                }
                if (!printed) putchar('.');
            }
            putchar('\n');
        }
        printf("Score: %d | Velocidade (1-7): %d\n", score, speed_level);
        usleep(speed);
    }

fim:
    printf("Game Over! Score: %d\n", score);
    return 0;
}

