/*
 * if_lan9118.h - the LAN9118 driver's entry points
 */
#ifndef _NBL_IF_LAN9118_H_
#define _NBL_IF_LAN9118_H_

extern struct netif_driver lan9118_driver;

/* the ethernet address in the EEPROM: 0, or < 0 (verify: 1 if it differs) */
int	lan9118_read_macaddr __P((u_char *));
int	lan9118_write_macaddr __P((u_char *));
int	lan9118_verify_macaddr __P((u_char *));

#endif /* !_NBL_IF_LAN9118_H_ */
