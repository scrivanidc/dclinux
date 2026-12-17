#include "food.h"
#include "framebuffer.h"
#include <stdlib.h>
#include "snake.h"
#include "string.h"
#include <stdbool.h>
#include <sys/mman.h> 
#include "input.h"

int usleep(unsigned int usec);

void game_routine()
{
	init_joystick();
    while(1)
    {
        memset(framebuffer_data, 0, finfo.line_length * vinfo.yres);
		fill_background();
        draw_block(food.x, food.y, 0x00FF00,0);
        draw_snake();
        check_food_collision();
        render_framebuffer();
		if(!read_joystick_input()) break;		
        if(!check_input()) break;
		usleep(frame_delay);
    }
}



