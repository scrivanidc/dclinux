#include <stdio.h>
#include <unistd.h>
#include <termios.h>
#include <fcntl.h>

#define WIDTH 80
#define HEIGHT 25

int ballX = WIDTH / 2;
int ballY = HEIGHT / 2;
int velX = 1, velY = 1;
int leftPaddle = HEIGHT / 2;
int rightPaddle = HEIGHT / 2;

int kbhit(void) {
    struct termios oldt, newt;
    int ch, oldf;

    tcgetattr(STDIN_FILENO, &oldt);
    newt = oldt;
    newt.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);
    oldf = fcntl(STDIN_FILENO, F_GETFL, 0);
    fcntl(STDIN_FILENO, F_SETFL, oldf | O_NONBLOCK);

    ch = getchar();

    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
    fcntl(STDIN_FILENO, F_SETFL, oldf);

    if (ch != EOF) {
        ungetc(ch, stdin);
        return 1;
    }
    return 0;
}

void draw() {
    int y, x;
    printf("\033[H");
    for (y = 0; y < HEIGHT; y++) {
        for (x = 0; x < WIDTH; x++) {
            if (x == 0 || x == WIDTH - 1) printf("|");
            else if (x == 3 && y >= leftPaddle - 2 && y <= leftPaddle + 2) printf("#");
            else if (x == WIDTH - 4 && y >= rightPaddle - 2 && y <= rightPaddle + 2) printf("#");
            else if (x == ballX && y == ballY) printf("O");
            else printf(" ");
        }
        printf("\n");
    }
    fflush(stdout);
}

int main() {
    char ch;
    printf("\033[2J");

    while (1) {
        draw();

        if (kbhit()) {
            ch = getchar();
            if (ch == 'a' && leftPaddle > 2) leftPaddle--;
            if (ch == 'z' && leftPaddle < HEIGHT - 3) leftPaddle++;
            if (ch == 'k' && rightPaddle > 2) rightPaddle--;
            if (ch == 'm' && rightPaddle < HEIGHT - 3) rightPaddle++;
            if (ch == 'q') break;
        }

        ballX += velX;
        ballY += velY;

        if (ballY <= 0 || ballY >= HEIGHT - 1) velY = -velY;

        if (ballX == 4 && ballY >= leftPaddle - 2 && ballY <= leftPaddle + 2) velX = -velX;
        if (ballX == WIDTH - 5 && ballY >= rightPaddle - 2 && ballY <= rightPaddle + 2) velX = -velX;

        if (ballX <= 0 || ballX >= WIDTH - 1) {
            printf("\nPonto!\n");
            ballX = WIDTH / 2;
            ballY = HEIGHT / 2;
            velX = -velX;
            sleep(1);
        }

        usleep(100000);
    }

    printf("\033[0m\nFim de jogo!\n");
    return 0;
}

