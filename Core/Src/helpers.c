#include "stm32f405xx.h"
#include "helpers.h"
#include "FreeRTOS.h"

//===============================keypad==========================

const char keymap[4][4] = { { '1', '2', '3', 'A' }, { '4', '5', '6', 'B' }, {
		'7', '8', '9', 'C' }, { '*', '0', '#', 'D' } };
const uint8_t row_pins[4] = { 0, 1, 3, 8 };
const uint8_t col_pins[4] = { 4, 5, 11, 7 };

char scan_keypad(void) {
	for (int row = 0; row < 4; row++) {
		for (int r = 0; r < 4; r++)
			GPIOC->ODR |= (1 << row_pins[r]);
		GPIOC->ODR &= ~(1 << row_pins[row]);
		for (volatile int d = 0; d < 1000; d++)
			;
		for (int col = 0; col < 4; col++) {
			if ((GPIOC->IDR & (1 << col_pins[col])) == 0)
				return keymap[row][col];
		}
	}
	return 0;
}

//=======================bulb============================

void bulb_off() {
	GPIOA->ODR |= (1 << 8);
}

void bulb_on() {
	GPIOA->ODR &= ~(1 << 8);
}


//==========================bluetooth=========================


