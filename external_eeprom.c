#include <xc.h>
#include "i2c.h"
#include "external_eeprom.h"


unsigned char read_external_eeprom(unsigned char addr)
{
    unsigned char data;
    
    i2c_start();
    i2c_write(SLAVE_WRITE);
    i2c_write(addr);
    i2c_rep_start();
    i2c_write(SLAVE_READ);
    data = i2c_read(1);
    i2c_stop();
    
    return data;
}

void write_external_eeprom(unsigned char addr, unsigned char data) // SEc_ADDR, data
{
    i2c_start();
    i2c_write(SLAVE_WRITE);
    i2c_write(addr);
    i2c_write(data);
    i2c_stop();
    
    for(int i=3000;i--;);
    
}

