/*
 * File:   main.c
 * Author: Sree Kalyani
 *
 * Created on November 25, 2026, 4:39 PM
 */


#include <xc.h>
#include "clcd.h"
#include "digitalkeypad.h"
#include "i2c.h"
#include "external_eeprom.h"

#pragma config WDTE = OFF

/*-------------------- Configuration --------------------*/

#define PASSWORD_LENGTH       4
#define LOGIN_TIMEOUT_COUNT  300
#define LOCK_TIME_SECONDS   900

#define LONG_PRESS_COUNT    100
#define IDLE_TIMEOUT_COUNT  500

#define UP_KEY    SW1
#define DOWN_KEY  SW2

#define MENU_VIEW_LOG  0
#define MENU_SET_TIME 1
#define MENU_LOGOUT   3

/* DS1307 RAM log configuration */
#define LOG_MAGIC       0xA5
#define LOG_MAGIC_ADDR  0x08
#define LOG_NEXT_ADDR   0x09
#define LOG_COUNT_ADDR  0x0A

#define LOG_START_ADDR  0x0B
#define LOG_RECORD_SIZE 5
#define MAX_LOG_ENTRIES 10

/* Demonstration inputs */
#define EVENT_KEY SW3
#define SPEED_KEY SW4

/*-------------------- Global Variables --------------------*/

unsigned char password[PASSWORD_LENGTH] =
{
    UP_KEY, DOWN_KEY, UP_KEY, DOWN_KEY
};

unsigned char hours;
unsigned char minutes;
unsigned char seconds;

unsigned char wrong_attempts = 0;
unsigned int lock_seconds = 0;

unsigned char vehicle_speed = 0;
unsigned char latest_event = 0;

/*-------------------- RTC Functions --------------------*/

unsigned char bcd_to_decimal(unsigned char value)
{
    return ((value >> 4) * 10) + (value & 0x0F);
}

unsigned char decimal_to_bcd(unsigned char value)
{
    return (unsigned char)(((value / 10) << 4) |
                          (value % 10));
}

void read_rtc_time(void)
{
    unsigned char sec;
    unsigned char min;
    unsigned char hr;

    sec = read_external_eeprom(SEC_ADDR);
    min = read_external_eeprom(MIN_ADDR);
    hr  = read_external_eeprom(HOUR_ADDR);

    seconds = bcd_to_decimal(sec & 0x7F);
    minutes = bcd_to_decimal(min & 0x7F);

    /* DS1307 12-hour mode */
    if (hr & 0x40)
    {
        hr = hr & 0x1F;
        hours = bcd_to_decimal(hr);

        if (hours == 12)
        {
            hours = 0;
        }
    }
    else
    {
        /* DS1307 24-hour mode */
        hours = bcd_to_decimal(hr & 0x3F);
    }
}

/*-------------------- Event Log --------------------*/

void init_event_log(void)
{
    unsigned char magic;

    magic = read_external_eeprom(LOG_MAGIC_ADDR);

    if (magic != LOG_MAGIC)
    {
        write_external_eeprom(LOG_MAGIC_ADDR, LOG_MAGIC);
        write_external_eeprom(LOG_NEXT_ADDR, 0);
        write_external_eeprom(LOG_COUNT_ADDR, 0);
    }
}

void save_event(unsigned char event_signature)
{
    unsigned char next_slot;
    unsigned char count;
    unsigned char address;

    read_rtc_time();

    next_slot = read_external_eeprom(LOG_NEXT_ADDR);
    count = read_external_eeprom(LOG_COUNT_ADDR);

    if (next_slot >= MAX_LOG_ENTRIES)
    {
        next_slot = 0;
    }

    address = LOG_START_ADDR +
             (next_slot * LOG_RECORD_SIZE);

    /* Record format:
       Event, Hour, Minute, Second, Speed */

    write_external_eeprom(address, event_signature);
    write_external_eeprom(address + 1, hours);
    write_external_eeprom(address + 2, minutes);
    write_external_eeprom(address + 3, seconds);
    write_external_eeprom(address + 4, vehicle_speed);

    latest_event = event_signature;

    next_slot++;

    if (next_slot >= MAX_LOG_ENTRIES)
    {
        next_slot = 0;
    }

    write_external_eeprom(LOG_NEXT_ADDR, next_slot);

    if (count < MAX_LOG_ENTRIES)
    {
        count++;
        write_external_eeprom(LOG_COUNT_ADDR, count);
    }
}

void load_latest_event(void)
{
    unsigned char next_slot;
    unsigned char count;
    unsigned char slot;
    unsigned char address;

    next_slot = read_external_eeprom(LOG_NEXT_ADDR);
    count = read_external_eeprom(LOG_COUNT_ADDR);

    latest_event = 0;

    if (count == 0)
    {
        return;
    }

    if (next_slot == 0)
    {
        slot = MAX_LOG_ENTRIES - 1;
    }
    else
    {
        slot = next_slot - 1;
    }

    address = LOG_START_ADDR +
             (slot * LOG_RECORD_SIZE);

    latest_event = read_external_eeprom(address);
}

/*-------------------- Background Inputs --------------------*/

/*
 * Call this function from dashboard, login,
 * menu, View Log and Set Time loops.
 */
unsigned char poll_key(void)
{
    unsigned char key;

    key = read_digital_keypad(STATE_DETECTION);

    if (key == SPEED_KEY)
    {
        vehicle_speed++;

        if (vehicle_speed >= 100)
        {
            vehicle_speed = 0;
        }
    }
    else if (key == EVENT_KEY)
    {
        save_event(1);
    }

    return key;
}

/*-------------------- Dashboard --------------------*/

void display_dashboard(void)
{
    char line1[17] = "TIME      E  SP ";
    char line2[17] = "00:00:00 ON 00  ";

    line2[0] = (hours / 10) + '0';
    line2[1] = (hours % 10) + '0';

    line2[3] = (minutes / 10) + '0';
    line2[4] = (minutes % 10) + '0';

    line2[6] = (seconds / 10) + '0';
    line2[7] = (seconds % 10) + '0';

    if (latest_event == 0)
    {
        line2[9] = '-';
        line2[10] = '-';
    }
    else
    {
        line2[9] = 'O';
        line2[10] = 'N';
    }

    line2[12] = (vehicle_speed / 10) + '0';
    line2[13] = (vehicle_speed % 10) + '0';

    clcd_print(line1, LINE1(0));
    clcd_print(line2, LINE2(0));
}

/*-------------------- Login --------------------*/

void display_login(unsigned char entered)
{
    char line2[17] = "                ";
    unsigned char i;

    clcd_print("ENTER PASSWORD  ", LINE1(0));

    for (i = 0; i < entered; i++)
    {
        line2[i] = '*';
    }

    clcd_print(line2, LINE2(0));
}

unsigned char login_screen(void)
{
    unsigned char key;
    unsigned char entered = 0;
    unsigned int timeout;

    if (lock_seconds > 0)
    {
        clcd_print("LOGIN LOCKED    ", LINE1(0));
        clcd_print("WAIT 15 MIN     ", LINE2(0));

        return 0;
    }

    display_login(entered);
    timeout = 0;

    while (timeout < LOGIN_TIMEOUT_COUNT)
    {
        key = poll_key();

        if (key == UP_KEY || key == DOWN_KEY)
        {
            if (key == password[entered])
            {
                entered++;
            }
            else
            {
                wrong_attempts++;
                entered = 0;

                clcd_print("WRONG PASSWORD  ", LINE1(0));
                clcd_print("TRY AGAIN       ", LINE2(0));

                __delay_ms(1000);

                if (wrong_attempts >= 3)
                {
                    wrong_attempts = 0;
                    lock_seconds = LOCK_TIME_SECONDS;

                    clcd_print("LOGIN LOCKED    ", LINE1(0));
                    clcd_print("WAIT 15 MIN     ", LINE2(0));

                    __delay_ms(1000);
                    return 0;
                }
            }

            display_login(entered);
            timeout = 0;

            if (entered >= PASSWORD_LENGTH)
            {
                wrong_attempts = 0;

                clcd_print("LOGIN SUCCESS   ", LINE1(0));
                clcd_print("                ", LINE2(0));

                __delay_ms(500);
                return 1;
            }

            while (read_digital_keypad(LEVEL_DETECTION)
                   != ALL_RELEASED)
            {
                __delay_ms(1);
            }
        }

        __delay_ms(10);
        timeout++;
    }

    clcd_print("                ", LINE1(0));
    clcd_print("                ", LINE2(0));

    return 0;
}

/*-------------------- Key Press Duration --------------------*/

unsigned int get_key_duration(void)
{
    unsigned int duration = 0;

    while (read_digital_keypad(LEVEL_DETECTION)
           != ALL_RELEASED)
    {
        __delay_ms(10);

        if (duration < LONG_PRESS_COUNT)
        {
            duration++;
        }
    }

    return duration;
}

/*-------------------- Main Menu --------------------*/

unsigned char main_menu(void)
{
    unsigned char selected = MENU_VIEW_LOG;
    unsigned char key;

    unsigned int idle_count;
    unsigned int duration;

    idle_count = 0;

    while (1)
    {
        if (selected == MENU_VIEW_LOG)
        {
            clcd_print("> VIEW LOG      ", LINE1(0));
            clcd_print("  SET TIME      ", LINE2(0));
        }
        else
        {
            clcd_print("  VIEW LOG      ", LINE1(0));
            clcd_print("> SET TIME      ", LINE2(0));
        }

        key = poll_key();

        if (key == UP_KEY || key == DOWN_KEY)
        {
            idle_count = 0;
            duration = get_key_duration();

            if (key == UP_KEY)
            {
                if (duration >= LONG_PRESS_COUNT)
                {
                    return selected;
                }

                selected = MENU_VIEW_LOG;
            }
            else
            {
                if (duration >= LONG_PRESS_COUNT)
                {
                    return MENU_LOGOUT;
                }

                selected = MENU_SET_TIME;
            }
        }

        __delay_ms(10);
        idle_count++;

        if (idle_count >= IDLE_TIMEOUT_COUNT)
        {
            return MENU_LOGOUT;
        }
    }
}

/*-------------------- View Log --------------------*/

void display_log_record(unsigned char index)
{
    unsigned char count;
    unsigned char next_slot;
    unsigned char oldest_slot;
    unsigned char slot;
    unsigned char address;

    unsigned char event;
    unsigned char event_hour;
    unsigned char event_minute;
    unsigned char event_second;
    unsigned char event_speed;

    char line1[17] = "# TIME    E SP  ";
    char line2[17] = "0 00:00:00 ON 00";

    count = read_external_eeprom(LOG_COUNT_ADDR);
    next_slot = read_external_eeprom(LOG_NEXT_ADDR);

    if (count == 0)
    {
        clcd_print("NO EVENTS       ", LINE1(0));
        clcd_print("                ", LINE2(0));
        return;
    }

    if (count < MAX_LOG_ENTRIES)
    {
        oldest_slot = 0;
    }
    else
    {
        oldest_slot = next_slot;
    }

    slot = oldest_slot + index;

    if (slot >= MAX_LOG_ENTRIES)
    {
        slot = slot - MAX_LOG_ENTRIES;
    }

    address = LOG_START_ADDR +
             (slot * LOG_RECORD_SIZE);

    event = read_external_eeprom(address);
    event_hour = read_external_eeprom(address + 1);
    event_minute = read_external_eeprom(address + 2);
    event_second = read_external_eeprom(address + 3);
    event_speed = read_external_eeprom(address + 4);

    line2[0] = index + '0';

    line2[2] = (event_hour / 10) + '0';
    line2[3] = (event_hour % 10) + '0';

    line2[5] = (event_minute / 10) + '0';
    line2[6] = (event_minute % 10) + '0';

    line2[8] = (event_second / 10) + '0';
    line2[9] = (event_second % 10) + '0';

    if (event == 0)
    {
        line2[11] = '-';
        line2[12] = '-';
    }
    else
    {
        line2[11] = 'O';
        line2[12] = 'N';
    }

    line2[14] = (event_speed / 10) + '0';
    line2[15] = (event_speed % 10) + '0';

    clcd_print(line1, LINE1(0));
    clcd_print(line2, LINE2(0));
}

void view_log_screen(void)
{
    unsigned char key;
    unsigned char count;
    unsigned char index;

    unsigned int duration;

    index = 0;

    while (1)
    {
        count = read_external_eeprom(LOG_COUNT_ADDR);

        if (count == 0)
        {
            clcd_print("# TIME    E SP  ", LINE1(0));
            clcd_print("NO EVENTS       ", LINE2(0));
        }
        else
        {
            if (index >= count)
            {
                index = count - 1;
            }

            display_log_record(index);
        }

        key = poll_key();

        if (key == UP_KEY)
        {
            duration = get_key_duration();

            if (duration >= LONG_PRESS_COUNT)
            {
                return;
            }

            if (count > 0 && index < count - 1)
            {
                index++;
            }
        }
        else if (key == DOWN_KEY)
        {
            get_key_duration();

            if (index > 0)
            {
                index--;
            }
        }

        __delay_ms(10);
    }
}

/*-------------------- Set Time --------------------*/

void set_time_screen(void)
{
    unsigned char edit_hours;
    unsigned char edit_minutes;
    unsigned char edit_seconds;

    unsigned char selected_field = 0;
    unsigned char key;
    unsigned char blink = 1;

    unsigned int duration;
    unsigned char i;

    read_rtc_time();

    edit_hours = hours;
    edit_minutes = minutes;
    edit_seconds = seconds;

    while (1)
    {
        char line1[17] = "   HH:MM:SS    ";
        char line2[17] = "   00:00:00    ";

        line2[3] = (edit_hours / 10) + '0';
        line2[4] = (edit_hours % 10) + '0';

        line2[6] = (edit_minutes / 10) + '0';
        line2[7] = (edit_minutes % 10) + '0';

        line2[9] = (edit_seconds / 10) + '0';
        line2[10] = (edit_seconds % 10) + '0';

        /* Seconds selected initially */
        if (blink == 0)
        {
            if (selected_field == 0)
            {
                line2[9] = ' ';
                line2[10] = ' ';
            }
            else if (selected_field == 1)
            {
                line2[6] = ' ';
                line2[7] = ' ';
            }
            else
            {
                line2[3] = ' ';
                line2[4] = ' ';
            }
        }

        clcd_print(line1, LINE1(0));
        clcd_print(line2, LINE2(0));

        key = poll_key();

        if (key == UP_KEY)
        {
            duration = get_key_duration();

            if (duration >= LONG_PRESS_COUNT)
            {
                /* Save time */
                write_external_eeprom(SEC_ADDR, decimal_to_bcd(edit_seconds));

                write_external_eeprom(MIN_ADDR, decimal_to_bcd(edit_minutes));

                write_external_eeprom(HOUR_ADDR, decimal_to_bcd(edit_hours));

                seconds = edit_seconds;
                minutes = edit_minutes;
                hours = edit_hours;

                clcd_print("TIME SAVED      ", LINE1(0));
                clcd_print("                ", LINE2(0));

                __delay_ms(500);
                return;
            }

            /* Increment selected field */
            if (selected_field == 0)
            {
                edit_seconds++;

                if (edit_seconds >= 60)
                {
                    edit_seconds = 0;
                }
            }
            else if (selected_field == 1)
            {
                edit_minutes++;

                if (edit_minutes >= 60)
                {
                    edit_minutes = 0;
                }
            }
            else
            {
                edit_hours++;

                if (edit_hours >= 24)
                {
                    edit_hours = 0;
                }
            }
        }
        else if (key == DOWN_KEY)
        {
            duration = get_key_duration();

            selected_field++;

            if (selected_field >= 3)
            {
                selected_field = 0;
            }
        }

        for (i = 0; i < 25; i++)
        {
            __delay_ms(10);
        }

        blink = !blink;
    }
}

/*-------------------- Main --------------------*/

void main(void)
{
    unsigned char key;
    unsigned char login_success;
    unsigned char menu_option;

    unsigned int lock_tick = 0;

    TRISC3 = 1;
    TRISC4 = 1;

    init_clcd();
    init_digital_keypad();
    init_i2c(100000UL);

    init_event_log();
    load_latest_event();

    while (1)
    {
        read_rtc_time();
        display_dashboard();

        key = poll_key();

        if (key == UP_KEY || key == DOWN_KEY)
        {
            while (read_digital_keypad(LEVEL_DETECTION) != ALL_RELEASED)
            {
                __delay_ms(1);
            }

            login_success = login_screen();

            if (login_success)
            {
                while (1)
                {
                    menu_option = main_menu();

                    if (menu_option == MENU_VIEW_LOG)
                    {
                        view_log_screen();
                    }
                    else if (menu_option == MENU_SET_TIME)
                    {
                        set_time_screen();
                    }
                    else
                    {
                        break;
                    }
                }
            }
        }

        /* Approximate 1-second lock countdown */
        if (lock_seconds > 0)
        {
            lock_tick++;

            if (lock_tick >= 10)
            {
                lock_tick = 0;
                lock_seconds--;
            }
        }
        else
        {
            lock_tick = 0;
        }

        __delay_ms(100);
    }
}
