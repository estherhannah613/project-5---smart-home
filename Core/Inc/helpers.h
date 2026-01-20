#ifndef HELPERS_H
#define HELPERS_H

#include "stm32f405xx.h"
#include <stdint.h>

//============================== Keypad ==============================

// Function to scan keypad and return pressed key
// Returns: '0'-'9', 'A'-'D', '*', '#' or 0 if no key is pressed
char scan_keypad(void);

//============================== Bulb ==============================

// Control bulb connected to GPIOA Pin 8
void bulb_on(void);
void bulb_off(void);

#endif // HELPERS_H
