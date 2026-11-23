
#include <LPC21xx.h>

#define I2C0PCLER   I2CONCLR   /* Clears flags in the main control register */
#define I2C0PCONSET I2CONSET   /* Control Set Register */
#define I2C0PCONCLR I2CONCLR   /* Control Clear Register */
#define I2C0SCLL    I2SCLL     /* Clock Low Duty Cycle Register */
#define I2C0SCLH    I2SCLH     /* Clock High Duty Cycle Register */
#define I2C0PDAT    I2DAT      /* Serial Data Shift Register */

#define RS (1 << 16)
#define RW (1 << 17)
#define EN (1 << 18)

#define PUMP_PIN       (1 << 16)   /* P0.16 */
#define BUTTON_PIN     (1 << 15)   /* P0.15 */
#define ALARM_PIN      (1 << 7)    /* P0.7 */
#define LED_AUTO_PIN   (1 << 17)   /* P0.17 */
#define LED_MANUAL_PIN (1 << 18)   /* P0.18 */

#define I2C_TIMEOUT     50000

unsigned char manual_mode = 0;     /* 0 = Automatic System, 1 = Manual Override State */
unsigned char manual_pump = 0;     /* 0 = Pump Cut off manually, 1 = Pump Fired manually */
unsigned char alarm_beep_toggle = 0; /* Drives the intermittent siren pulsing oscillation */
void delay_ms(unsigned int ms)
{
    unsigned int i, j;
    for (i = 0; i < ms; i++)
        for (j = 0; j < 6000; j++)
            ;
}

void lcd_cmd(unsigned char cmd)
{
    IO1CLR = 0xFF000000;                 
    IO1SET = ((unsigned int)cmd) << 24;   
    IO1CLR = RS;                          
    IO1CLR = RW;                          
    IO1SET = EN;                          
    delay_ms(1);
    IO1CLR = EN;                         
    delay_ms(2);
}

void lcd_data(unsigned char data)
{
    IO1CLR = 0xFF000000;               
    IO1SET = ((unsigned int)data) << 24;  
    IO1SET = RS;                         
    IO1CLR = RW;                          
    IO1SET = EN;                         
    delay_ms(1);
    IO1CLR = EN;                          
    delay_ms(2);
}

void lcd_init(void)
{
    IO1DIR = 0xFF000000 | RS | RW | EN;  
    delay_ms(20);                         
    lcd_cmd(0x38);                       
    lcd_cmd(0x0C);                        
    lcd_cmd(0x06);                        
    lcd_cmd(0x01);                       
    delay_ms(2);
}

void lcd_string(char *str)
{
    while (*str)
        lcd_data(*str++);                
}

void lcd_set_cursor(unsigned char row, unsigned char col)
{
    unsigned char addr = (row == 0) ? (0x80 + col) : (0xC0 + col);
    lcd_cmd(addr);
}

void adc_init(void)
{
    PINSEL1 |= (1 << 24);                
    PINSEL1 &= ~(1 << 25);    
    ADCR = (1 << 21) | (4 << 8);          
}

unsigned int adc_read(void)
{
    unsigned int val;
    ADCR &= ~(0xFF);                      /* Clear active conversion multiplexer paths */
    ADCR |= (1 << 1);                     /* Explicitly lock sampling down to Channel AD0.1 */
    ADCR |= (1 << 24);                    /* Issue conversion startup clock burst */

    while (!(ADDR & 0x80000000))          /* Halt execution thread until conversion complete bit sets */
        ;

    val = (ADDR >> 6) & 0x3FF;            /* Isolate 10-bit converted digital value payload */
    ADCR &= ~(7 << 24);                   /* Reset conversion flag register */
    return val;
}

void i2c_init(void) 
{
    PINSEL0 |= (1 << 4) | (1 << 6);       /* Configure hardware pins P0.2->SCL0 and P0.3->SDA0 */
    I2C0PCLER = 0xFF;                     /* Purge leftover interrupt flags from prior resets */
    I2C0PCONSET = 0x40;                   /* Set I2EN bit to active high to initialize the hardware engine */
    I2C0SCLL = 75;                        /* Frame clock calculations for standard 100KHz operational bus speeds */
    I2C0SCLH = 75;
}

void eeprom_write_byte(unsigned char memory_address, unsigned char data) 
{
    volatile unsigned int timeout;

    I2C0PCONSET = 0x20;              
    timeout = 0;
    while (!(I2C0PCONSET & 0x08)) {
        if (++timeout > I2C_TIMEOUT) { I2C0PCONCLR = 0x28; return; } /* Soft escape if frozen */
    }
    
    I2C0PCONCLR = 0x28;              
    I2C0PDAT = 0xA0;                 
    timeout = 0;
    while (!(I2C0PCONSET & 0x08)) {
        if (++timeout > I2C_TIMEOUT) { I2C0PCONCLR = 0x28; return; }
    }
    
    I2C0PCONCLR = 0x08;              
    I2C0PDAT = memory_address;       
    timeout = 0;
    while (!(I2C0PCONSET & 0x08)) {
        if (++timeout > I2C_TIMEOUT) { I2C0PCONCLR = 0x28; return; }
    }
    
    I2C0PCONCLR = 0x08;              
    I2C0PDAT = data;                 
    timeout = 0;
    while (!(I2C0PCONSET & 0x08)) {
        if (++timeout > I2C_TIMEOUT) { I2C0PCONCLR = 0x28; return; }
    }
    
    I2C0PCONSET = 0x10;              
    I2C0PCONCLR = 0x08;              
    delay_ms(10);                         /* Mandatory wait window allowing EEPROM write cycle completion */
}

unsigned char eeprom_read_byte(unsigned char memory_address) 
{
    unsigned char data = 0;
    volatile unsigned int timeout;
    
    I2C0PCONSET = 0x20;              
    timeout = 0;
    while (!(I2C0PCONSET & 0x08)) {
        if (++timeout > I2C_TIMEOUT) { I2C0PCONCLR = 0x28; return 0; }
    }
    
    I2C0PCONCLR = 0x28;              
    I2C0PDAT = 0xA0;                 
    timeout = 0;
    while (!(I2C0PCONSET & 0x08)) {
        if (++timeout > I2C_TIMEOUT) { I2C0PCONCLR = 0x28; return 0; }
    }
    
    I2C0PCONCLR = 0x08;              
    I2C0PDAT = memory_address;       
    timeout = 0;
    while (!(I2C0PCONSET & 0x08)) {
        if (++timeout > I2C_TIMEOUT) { I2C0PCONCLR = 0x28; return 0; }
    }
    
    I2C0PCONSET = 0x20;              
    I2C0PCONCLR = 0x08;              
    timeout = 0;
    while (!(I2C0PCONSET & 0x08)) {
        if (++timeout > I2C_TIMEOUT) { I2C0PCONCLR = 0x28; return 0; }
    }
    
    I2C0PCONCLR = 0x28;              
    I2C0PDAT = 0xA1;                 
    timeout = 0;
    while (!(I2C0PCONSET & 0x08)) {
        if (++timeout > I2C_TIMEOUT) { I2C0PCONCLR = 0x28; return 0; }
    }
    
    I2C0PCONCLR = 0x04;              /* Set master behavior to respond with a NACK upon data collection */
    I2C0PCONCLR = 0x08;              
    timeout = 0;
    while (!(I2C0PCONSET & 0x08)) {
        if (++timeout > I2C_TIMEOUT) { I2C0PCONCLR = 0x28; return 0; }
    }
    data = I2C0PDAT;
    
    I2C0PCONSET = 0x10;              
    I2C0PCONCLR = 0x08;              
    
    return data;
}

void int_to_str_padded(unsigned int num, char *buf, int width)
{
    char temp[8];
    int i = 0, j = 0, len;

    if (num == 0)
        temp[i++] = '0';
    while (num > 0)
    {
        temp[i++] = (num % 10) + '0';
        num /= 10;
    }
    len = i;

    for (j = 0; j < width - len; j++)
        buf[j] = ' ';
    while (i > 0)
        buf[j++] = temp[--i];
    buf[j] = '\0';
}

int main(void)
{
    unsigned int adc_val, percent;
    unsigned char auto_pump_state = 0;   
    unsigned char critical_alarm_state = 0; 
    char num_str[4];

    lcd_init();
    adc_init();
    i2c_init(); 

    IODIR0 |= PUMP_PIN | ALARM_PIN | LED_AUTO_PIN | LED_MANUAL_PIN; /* Outputs */
    IODIR0 &= ~BUTTON_PIN;                                          /* Input Polled Push Button */
    
    PINSEL0 &= ~(3UL << 30); /* Pin P0.15 */
    PINSEL0 &= ~(3UL << 14); /* Pin P0.7 */

    IOCLR0 = PUMP_PIN | ALARM_PIN | LED_AUTO_PIN | LED_MANUAL_PIN; 

    manual_mode = eeprom_read_byte(0x00);
    manual_pump = eeprom_read_byte(0x01);
    
    if (manual_mode > 1) manual_mode = 0;
    if (manual_pump > 1) manual_pump = 0;

    while (1)
    {
        if ((IOPIN0 & BUTTON_PIN) == 0)
        {
            delay_ms(40);  /* Filter transient button bounce noise vectors */
            if ((IOPIN0 & BUTTON_PIN) == 0)
            {
                if (manual_mode == 0) 
                {
                    manual_mode = 1;
                    manual_pump = 1;  /* Level Shift 1: Manual Mode Engaged, Start Pump Motor */
                } 
                else if (manual_mode == 1 && manual_pump == 1) 
                {
                    manual_pump = 0;  /* Level Shift 2: Keep Manual Mode Engaged, Stop Pump Motor */
                } 
                else 
                {
                    manual_mode = 0;  /* Level Shift 3: Return system safely to baseline Auto loop logic */
                }
                
                eeprom_write_byte(0x00, manual_mode);
                eeprom_write_byte(0x01, manual_pump);
                
                while ((IOPIN0 & BUTTON_PIN) == 0); /* Trap thread execution until physical button release event */
            }
        }

        adc_val = adc_read();                 
        percent = (adc_val * 100) / 1023;     

        lcd_set_cursor(0, 0);
        lcd_string("Moist Level:");
        int_to_str_padded(percent, num_str, 3);
        lcd_string(num_str);
        lcd_string("%");

        if (!critical_alarm_state && (percent < 15))
        {
            critical_alarm_state = 1; /* Trip critical dry safety override threshold */
        }
        else if (critical_alarm_state && (percent >= 20))
        {
            critical_alarm_state = 0; /* Recovery condition achieved, release system constraints */
        }

        if (critical_alarm_state == 1)
        {
            IOCLR0 = PUMP_PIN;               /* Kill water pump relay instantly to counter system damage */
            IOCLR0 = LED_AUTO_PIN;           /* Extinguish operational status indicators */
            IOCLR0 = LED_MANUAL_PIN;
            auto_pump_state = 0;             

            if (alarm_beep_toggle == 0)
            {
                IOSET0 = ALARM_PIN;          /* Siren Output HIGH */
                alarm_beep_toggle = 1;
            }
            else
            {
                IOCLR0 = ALARM_PIN;          /* Siren Output LOW */
                alarm_beep_toggle = 0;
            }

            lcd_set_cursor(1, 0);
            lcd_string("CRITICAL DRY!!! ");  /* Render safety emergency alert warning text */
        }
        else
        {
            IOCLR0 = ALARM_PIN;              /* Disengage auditory emergency alarm line */
            alarm_beep_toggle = 0;

            if (manual_mode == 1)
            {
                IOSET0 = LED_MANUAL_PIN;     /* Illuminate Yellow Status Indicator (Pin 53) */
                IOCLR0 = LED_AUTO_PIN;       /* Clear Automatic Mode Green LED (Pin 47) */

                if (manual_pump == 1)
                {
                    IOSET0 = PUMP_PIN;
                    lcd_set_cursor(1, 0);
                    lcd_string("MANUAL! Pump: ON");
                }
                else
                {
                    IOCLR0 = PUMP_PIN;
                    lcd_set_cursor(1, 0);
                    lcd_string("MANUAL! Pump:OFF");
                }
            }
            else
            {
                IOSET0 = LED_AUTO_PIN;       /* Illuminate Green Status Indicator (Pin 47) */
                IOCLR0 = LED_MANUAL_PIN;     /* Clear Manual Mode Yellow LED (Pin 53) */

                if (!auto_pump_state && (percent <= 48))
                {
                    auto_pump_state = 1;     /* Soil saturation depleted, kick on water valve */
                    IOSET0 = PUMP_PIN;
                }
                else if (auto_pump_state && (percent >= 55))
                {
                    auto_pump_state = 0;     /* Target hydration accomplished, disconnect relay */
                    IOCLR0 = PUMP_PIN;
                }

                if (auto_pump_state)
                {
                    lcd_set_cursor(1, 0);
                    lcd_string("AUTO!   Pump: ON");
                }
                else
                {
                    lcd_set_cursor(1, 0);
                    lcd_string("AUTO!   Pump:OFF");
                }
            }
        }

        delay_ms(100); /* Main loop iteration rhythm interval cadence */
    }
}