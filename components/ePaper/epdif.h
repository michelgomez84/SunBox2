#pragma once


#ifdef __cplusplus
extern "C" {
#endif


#define EPAPER_SPI_FREQ   1000000
//#define I2C_PORT_NUM      0

#if 0
#define EPAPER_DIN_PIN    7
#define EPAPER_CLK_PIN    47
#define EPAPER_DC_IO      33
#define EPAPER_CS_PIN     26
#define EPAPER_RST_PIN    5
#define EPAPER_BSY_PIN    6
#else
#define EPAPER_DIN_PIN        1
#define EPAPER_CLK_PIN        2
#define EPAPER_RST_PIN    40
#define EPAPER_BSY_PIN    39
#define EPAPER_DC_IO      41
#define EPAPER_CS_PIN     42
#endif

int epd_init_4Grey();

int epd_init(void);
void epd_reset();
void epd_set_partial_black(const uint8_t *buffer, int x, int y, int w, int l);
void epd_display_frame(const uint8_t *frame);
uint8_t epd_get_status_flag();

void epd_clear(uint8_t color);




#ifdef __cplusplus
}
#endif