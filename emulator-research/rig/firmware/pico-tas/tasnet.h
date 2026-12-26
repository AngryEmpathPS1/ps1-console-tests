/* pico-tas/tasnet.h - the Pico 2 W player on the home network (tasnet.c): movies over WiFi (tasup.c), settings over USB. */
#ifndef TASNET_H
#define TASNET_H
#include <stdint.h>
#include <stdbool.h>

void tasnet_init(void);           /* USB up; the kept network joined (core 0, after core 1 runs the player) */
void tasnet_task(bool playing);   /* each turn of core 0's loop: USB always; the radio only while no movie plays */
void tasnet_movie_changed(void);  /* main.c's: the player reloads the movie from flash */
bool tasnet_up(void);             /* on the network */
int tas_press(int console, uint16_t mask, uint32_t reads);   /* main.c's: console 1 (the first plug) or 2 (the second): hold its buttons in mask for that many reads (0 = refused: a movie plays) */
int tas_movie_loaded(void);       /* main.c's: is a valid movie in flash (it would play from the console's next power-on) */

#endif
