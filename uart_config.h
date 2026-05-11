/*
Prevent from multiple inclusion of the header file
*/

#ifndef UART_CONFIG_H
#define UART_CONFIG_H

#include <termios.h>
/*
This structure stores all user-configurable UART parameters such as device path
baud rate, data formats, timeout and the message to be transmitted
*/
typedef struct {
	const char* device;
	int baud_rate;
	int data_bits;
	char parity;
	int stop_bits;
	int timeout_ms;
	const char* message;
} uart_options_t;


/*
Functions declarations
*/
int uart_configure(int fd,const uart_options_t *opts, struct termios *old_tio);

int uart_restore(int fd,const struct termios *old_tio);

#endif
