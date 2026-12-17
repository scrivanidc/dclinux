#ifndef INPUT_H
#define INPUT_H

#include <stdbool.h>

bool check_input();
void enable_raw_mode();
void reset_terminal();
void enable_nonblocking_input();
void init_joystick();
bool read_joystick_input();
extern int frame_delay;

#endif
