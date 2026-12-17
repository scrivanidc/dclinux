#include "input.h"
#include <unistd.h>
#include <termios.h>
#include "snake.h"
#include "framebuffer.h"
#include <stdlib.h>  
#include <fcntl.h>
#include <linux/joystick.h>
#include <stdio.h>  // para perror()


char input;
struct termios orig_termios;
int js_fd;                      // descritor do joystick
struct js_event js;             // estrutura para eventos do joystick
int frame_delay = 16667; // 60 FPS padrão

void init_joystick() {
    js_fd = open("/dev/input/js0", O_RDONLY | O_NONBLOCK);
    if (js_fd < 0) {
        perror("Nao foi possível abrir /dev/input/js0");
    }
}

bool read_joystick_input() {
    while (read(js_fd, &js, sizeof(struct js_event)) > 0) {
        if (js.type == JS_EVENT_AXIS) {
            // D-pad horizontal (eixo 4)
            if (js.number == 4) {
                if (js.value < -10000 && dx == 0) { dx = -BLOCK_SIZE; dy = 0; } // Esquerda
                if (js.value > 10000 && dx == 0) { dx = BLOCK_SIZE; dy = 0; }  // Direita
            }
        
            // D-pad vertical (eixo 5)
            if (js.number == 5) {
                if (js.value < -10000 && dy == 0) { dx = 0; dy = -BLOCK_SIZE; } // Cima
                if (js.value > 10000 && dy == 0) { dx = 0; dy = BLOCK_SIZE; }  // Baixo
            }
        
            // Analógico horizontal (eixo 0)
            if (js.number == 0) {
                if (js.value < -10000 && dx == 0) { dx = -BLOCK_SIZE; dy = 0; }
                if (js.value > 10000 && dx == 0) { dx = BLOCK_SIZE; dy = 0; }
            }
        
            // Analógico vertical (eixo 1)
            if (js.number == 1) {
                if (js.value < -10000 && dy == 0) { dx = 0; dy = -BLOCK_SIZE; }
                if (js.value > 10000 && dy == 0) { dx = 0; dy = BLOCK_SIZE; }
            }
        }
        if (js.type == JS_EVENT_BUTTON && js.value == 1) {
            switch (js.number) {
                case 0:
                    // Botao A
                    // Exemplo: gerar comida aleatoria
                    jump_food();
                    break;
        
                case 1:
                    // Botao B
                    // Exemplo: aumentar velocidade
                    //speed = 50000; // precisa ser variavel global
					return false;
        
                case 2:
                    // Botao X
                    // Exemplo: resetar cobra
                    jump_food();
                    break;
        
                case 3:
                    // Botao Y
                    // Mudar cor do fundo
                    if (rgb565_color == 0xFFFF) {
                        rgb565_color = 0x0000; // preto
                    //} else if (rgb565_color == 0x0000) {
                    //    rgb565_color = 0x07E0;  // verde
                    //} else if (rgb565_color == 0x07E0) {
                    } else if (rgb565_color == 0x0000) {
                        rgb565_color = 0x001F;  // azul
                    } else if (rgb565_color == 0x001F) {
                        rgb565_color = 0x8410; // cinza
                    } else if (rgb565_color == 0x8410) {
                        rgb565_color = 0xFFFF; // branco
                    } else {
                        rgb565_color = 0xFFFF; // branco
                    }					
                    break;
        
                case 4:
                    // Botao Start
                    // Exemplo: pausar ou mostrar menu
                    //paused = !paused; // precisa ser variavel global
                    // Ciclo de velocidade: 60 → 90 → 120 → 20 → 60...
                    if (frame_delay == 16667) {
                        frame_delay = 8333;  // ~120 FPS
                    } else if (frame_delay == 8333) {
                        frame_delay = 0;  // ~FULL SPEED
                    } else if (frame_delay == 0) {
                        frame_delay = 50000; // ~20 FPS
                    } else if (frame_delay == 50000) {
                        frame_delay = 16667; // ~60 FPS
                    } else {
                        frame_delay = 16667;
                    }
                    break;
            }
        }	

    }
	return true;
}

bool check_input()
{
    // Sempre verifica joystick
    read_joystick_input();

    // Verifica teclado
    if (read(STDIN_FILENO, &input, 1) == 1) {
        if (input == 'q') return false;

        // Teclas WASD
        if (input == 'w' && dy == 0) { dx = 0; dy = -BLOCK_SIZE; }
        if (input == 's' && dy == 0) { dx = 0; dy = BLOCK_SIZE; }
        if (input == 'a' && dx == 0) { dx = -BLOCK_SIZE; dy = 0; }
        if (input == 'd' && dx == 0) { dx = BLOCK_SIZE; dy = 0; }

        // Teclas de seta (ESC + [ + codigo)
        if (input == 27) {
            char seq[2];
            if (read(STDIN_FILENO, &seq[0], 1) == 1 && read(STDIN_FILENO, &seq[1], 1) == 1) {
                if (seq[0] == '[') {
                    if (seq[1] == 'A' && dy == 0) { dx = 0; dy = -BLOCK_SIZE; }
                    if (seq[1] == 'B' && dy == 0) { dx = 0; dy = BLOCK_SIZE; }
                    if (seq[1] == 'C' && dx == 0) { dx = BLOCK_SIZE; dy = 0; }
                    if (seq[1] == 'D' && dx == 0) { dx = -BLOCK_SIZE; dy = 0; }
                }
            }
        }

        input = 0;
    }

    return true;
}

void enable_nonblocking_input() {
    int flags = fcntl(STDIN_FILENO, F_GETFL, 0);
    fcntl(STDIN_FILENO, F_SETFL, flags | O_NONBLOCK);
}

void enable_raw_mode() {
    tcgetattr(STDIN_FILENO, &orig_termios);
    atexit(reset_terminal);
    struct termios raw = orig_termios;
    raw.c_lflag &= ~(ECHO | ICANON);
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);
}

void reset_terminal() {
    tcsetattr(STDIN_FILENO, TCSANOW, &orig_termios);
}
