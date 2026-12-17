#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <termios.h>

#define WIDTH  640
#define HEIGHT 480
#define PADDLE_H 60
#define BALL_SIZE 10

struct fb_var_screeninfo vinfo;
struct fb_fix_screeninfo finfo;
char *fbp = NULL;
long int screensize = 0;

void draw_rect(int x, int y, int w, int h, unsigned short color) {
    int i, j;
    for (j = 0; j < h; j++) {
        for (i = 0; i < w; i++) {
            int px = (x + i);
            int py = (y + j);
            if (px < 0 || py < 0 || px >= vinfo.xres || py >= vinfo.yres)
                continue;
            long location = (px + vinfo.xoffset) * 2 + (py + vinfo.yoffset) * finfo.line_length;
            *((unsigned short*)(fbp + location)) = color;
        }
    }
}

int kbhit(void) {
    struct termios oldt, newt;
    int ch;
    int oldf;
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

int main() {
    int fbfd = open("/dev/fb0", O_RDWR);
    if (fbfd == -1) {
        perror("Erro ao abrir /dev/fb0");
        return 1;
    }

    ioctl(fbfd, FBIOGET_FSCREENINFO, &finfo);
    ioctl(fbfd, FBIOGET_VSCREENINFO, &vinfo);

    screensize = vinfo.yres_virtual * finfo.line_length;
    fbp = (char *)mmap(0, screensize, PROT_READ | PROT_WRITE, MAP_SHARED, fbfd, 0);
    if ((int)fbp == -1) {
        perror("Erro no mmap");
        return 1;
    }

    int p1_y = HEIGHT / 2 - PADDLE_H / 2;
    int p2_y = HEIGHT / 2 - PADDLE_H / 2;
    int ball_x = WIDTH / 2, ball_y = HEIGHT / 2;
    int ball_dx = 3, ball_dy = 2;
    char input;

    while (1) {
        // limpa a tela (preto)
        draw_rect(0, 0, WIDTH, HEIGHT, 0x0000);

        // desenha paddles e bola
        draw_rect(10, p1_y, 10, PADDLE_H, 0x001F);             // azul
        draw_rect(WIDTH - 20, p2_y, 10, PADDLE_H, 0xF800);     // vermelho
        draw_rect(ball_x, ball_y, BALL_SIZE, BALL_SIZE, 0xFFFF);// branco

        // entrada do teclado
        if (kbhit()) {
            input = getchar();
            if (input == 'w' && p1_y > 0) p1_y -= 10;
            if (input == 's' && p1_y < HEIGHT - PADDLE_H) p1_y += 10;
            if (input == 'i' && p2_y > 0) p2_y -= 10;
            if (input == 'k' && p2_y < HEIGHT - PADDLE_H) p2_y += 10;
            if (input == 'q') break;
        }

        // movimento da bola
        ball_x += ball_dx;
        ball_y += ball_dy;

        // colisões verticais
        if (ball_y <= 0 || ball_y + BALL_SIZE >= HEIGHT) ball_dy *= -1;

        // colisão com paddles
        if (ball_x <= 20 && ball_y + BALL_SIZE >= p1_y && ball_y <= p1_y + PADDLE_H)
            ball_dx = abs(ball_dx);
        if (ball_x + BALL_SIZE >= WIDTH - 20 && ball_y + BALL_SIZE >= p2_y && ball_y <= p2_y + PADDLE_H)
            ball_dx = -abs(ball_dx);

        // reset se sair da tela
        if (ball_x < 0 || ball_x > WIDTH) {
            ball_x = WIDTH / 2;
            ball_y = HEIGHT / 2;
            ball_dx = -ball_dx;
        }

        usleep(16000); // ~60fps
    }

    munmap(fbp, screensize);
    close(fbfd);
    return 0;
}

