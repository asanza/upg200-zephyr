#ifndef SSD1351_HW_DEPS_
#define SSD1351_HW_DEPS_

void SSD1351_write_command(unsigned char Data);
void SSD1351_write_data(unsigned char Data);
void SSD1351_hw_init(void);
void SSD1351_reset(void);
void SSD1351_delay_ms(unsigned int ms);

#endif
