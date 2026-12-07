/* 
 * File:   external_eeprom.h
 * Author: Sree Kalyani
 *
 * Created on November 19, 2026, 10:08 AM
 */

#ifndef DS1307_H
#define	DS1307_H

#define SLAVE_WRITE             0b11010000 // 0xD0
#define SLAVE_READ              0b11010001 // 0xD1

#define SEC_ADDR                0x00
#define MIN_ADDR                0x01
#define HOUR_ADDR               0x02


void init_ds1307(void);
unsigned char read_external_eeprom(unsigned char addr);
void write_external_eeprom(unsigned char addr, unsigned char data);

#endif	/* DS1307_H */