/*
 * usart1.c
 * NOTE: USART1 (PA9-TX / PA10-RX) is now assigned to the ESP8266-01S WiFi
 * module (see usart2.c, which keeps the gizwits receive path).
 * printf is therefore retargeted to a no-op so debug prints do not
 * corrupt the WiFi protocol stream.
 */

#include "usart.h"
#include <stdarg.h>


void USART1_Config(void)
{
	/* USART1 pins are configured in USART2_Config() (usart2.c),
	   which owns the ESP8266 link now. Nothing to do here. */
}


/* printf retarget: no-op, USART1 belongs to ESP8266 */
int fputc(int ch, FILE *f)
{
  (void)f;
  return (ch);
}
