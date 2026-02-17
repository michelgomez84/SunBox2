#include <stdint.h>
#include "epdif.h"
//#include "esp_log.h"
#include "esp_check.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"

// const unsigned char LUT_ALL[233]={
// 0x01,	0x0A,	0x1B,	0x0F,	0x03,	0x01,	0x01,	
// 0x05,	0x0A,	0x01,	0x0A,	0x01,	0x01,	0x01,	
// 0x05,	0x08,	0x03,	0x02,	0x04,	0x01,	0x01,	
// 0x01,	0x04,	0x04,	0x02,	0x00,	0x01,	0x01,	
// 0x01,	0x00,	0x00,	0x00,	0x00,	0x01,	0x01,	
// 0x01,	0x00,	0x00,	0x00,	0x00,	0x01,	0x01,	
// 0x01,	0x0A,	0x1B,	0x0F,	0x03,	0x01,	0x01,	
// 0x05,	0x4A,	0x01,	0x8A,	0x01,	0x01,	0x01,	
// 0x05,	0x48,	0x03,	0x82,	0x84,	0x01,	0x01,	
// 0x01,	0x84,	0x84,	0x82,	0x00,	0x01,	0x01,	
// 0x01,	0x00,	0x00,	0x00,	0x00,	0x01,	0x01,	
// 0x01,	0x00,	0x00,	0x00,	0x00,	0x01,	0x01,	
// 0x01,	0x0A,	0x1B,	0x8F,	0x03,	0x01,	0x01,	
// 0x05,	0x4A,	0x01,	0x8A,	0x01,	0x01,	0x01,	
// 0x05,	0x48,	0x83,	0x82,	0x04,	0x01,	0x01,	
// 0x01,	0x04,	0x04,	0x02,	0x00,	0x01,	0x01,	
// 0x01,	0x00,	0x00,	0x00,	0x00,	0x01,	0x01,	
// 0x01,	0x00,	0x00,	0x00,	0x00,	0x01,	0x01,	
// 0x01,	0x8A,	0x1B,	0x8F,	0x03,	0x01,	0x01,	
// 0x05,	0x4A,	0x01,	0x8A,	0x01,	0x01,	0x01,	
// 0x05,	0x48,	0x83,	0x02,	0x04,	0x01,	0x01,	
// 0x01,	0x04,	0x04,	0x02,	0x00,	0x01,	0x01,	
// 0x01,	0x00,	0x00,	0x00,	0x00,	0x01,	0x01,	
// 0x01,	0x00,	0x00,	0x00,	0x00,	0x01,	0x01,	
// 0x01,	0x8A,	0x9B,	0x8F,	0x03,	0x01,	0x01,	
// 0x05,	0x4A,	0x01,	0x8A,	0x01,	0x01,	0x01,	
// 0x05,	0x48,	0x03,	0x42,	0x04,	0x01,	0x01,	
// 0x01,	0x04,	0x04,	0x42,	0x00,	0x01,	0x01,	
// 0x01,	0x00,	0x00,	0x00,	0x00,	0x01,	0x01,	
// 0x01,	0x00,	0x00,	0x00,	0x00,	0x01,	0x01,	
// 0x00,	0x00,	0x00,	0x00,	0x00,	0x00,	0x00,	
// 0x00,	0x00,	0x00,	0x00,	0x00,	0x00,	0x00,	
// 0x02,	0x00,	0x00,	0x07,	0x17,	0x41,	0xA8,	
// 0x32,	0x30,						
// };

void epd_spi_transfer(uint8_t);
int ifinit();
void epd_send_data(uint8_t data);
void epd_send_command(uint8_t cmd);
void epd_wait();
static void epd_set_window(uint16_t x_start, uint16_t y_start, uint16_t x_end, uint16_t y_end);
static void epd_turn_on_display();
static void epd_set_cursor(uint16_t x, uint16_t y);
static void epd_4grey_lut();

spi_device_handle_t spi;
int EPD_RST_PIN;
int EPD_DC_PIN;
int EPD_CS_PIN;
int EPD_BUSY_PIN;
//extern int EPD_PWR_PIN;
int EPD_MOSI_PIN;
int EPD_SCLK_PIN;


// Waveshare code interface
#include "DEV_Config.h"
void DEV_Digital_Write(UWORD Pin, UBYTE Value)
{
    gpio_set_level(Pin, Value);
}
UBYTE DEV_Digital_Read(UWORD Pin)
{
    return gpio_get_level(Pin);
}

void DEV_SPI_WriteByte(UBYTE Value)
{
    epd_spi_transfer(Value);
}
//void DEV_SPI_Write_nByte(uint8_t *pData, uint32_t Len);
void DEV_Delay_ms(UDOUBLE xms)
{
    vTaskDelay(pdMS_TO_TICKS(xms));
}

//void DEV_SPI_SendData(UBYTE Reg);
//void DEV_SPI_SendnData(UBYTE *Reg);
//UBYTE DEV_SPI_ReadData();

//UBYTE DEV_Module_Init(void);
//void DEV_Module_Exit(void);
///////////////////////


void epd_send_command(uint8_t cmd)
{
    gpio_set_level(EPAPER_DC_IO, 0);
    epd_spi_transfer(cmd);
}

void epd_send_data(uint8_t data)
{
    gpio_set_level(EPAPER_DC_IO, 1);
    epd_spi_transfer(data);
}

void epd_wait()
{
    int once = 1;
    while( gpio_get_level(EPAPER_BSY_PIN) == 1)
    {
        if(once)
        {
            printf("waiting for EPD Busy pin...\n");
            once = 0;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void epd_reset()
{
    gpio_set_level(EPAPER_RST_PIN, 1);
    vTaskDelay(pdMS_TO_TICKS(100));
    gpio_set_level(EPAPER_RST_PIN, 0);
    vTaskDelay(pdMS_TO_TICKS(2));
    gpio_set_level(EPAPER_RST_PIN, 1);
    vTaskDelay(pdMS_TO_TICKS(100));
}

void epd_spi_transfer(uint8_t data)
{
    esp_err_t err;
    spi_transaction_t t =
    {
        .flags = SPI_TRANS_USE_TXDATA,
        .length = 8,
        .tx_data[0] = data,
    };

    err = spi_device_transmit(spi, &t);
    assert(err == ESP_OK);
}

// uint8_t epd_get_status_flag()
// {
//     epd_send_command(0x71);
//     gpio_set_level(EPAPER_DC_IO, 1);

//     char buf = 0;
//     spi_transaction_t t =
//     {
//         //.flags = SPI_TRANS_USE_RXDATA,
//         .length = 0,
//         .rxlength = 8,
//         .rx_buffer = &buf,
// //        .tx_data[0] = 0x71,
//     };

//     esp_err_t err = spi_device_transmit(spi, &t);
//     return buf;
// }


uint8_t DEV_Module_Init()
//int ifinit(void)
{
    EPD_RST_PIN = EPAPER_RST_PIN;
    EPD_DC_PIN = EPAPER_DC_IO;
    EPD_CS_PIN = EPAPER_CS_PIN;
    EPD_BUSY_PIN = EPAPER_BSY_PIN;
    EPD_MOSI_PIN = EPAPER_DIN_PIN;
    EPD_SCLK_PIN = EPAPER_CLK_PIN;

    gpio_reset_pin(EPAPER_DC_IO);
    gpio_set_direction(EPAPER_DC_IO, GPIO_MODE_OUTPUT);
    gpio_set_level(EPAPER_DC_IO, 1);

    gpio_reset_pin(EPAPER_RST_PIN);
    gpio_set_direction(EPAPER_RST_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(EPAPER_RST_PIN, 1);

    gpio_reset_pin(EPAPER_BSY_PIN);
    gpio_set_direction(EPAPER_BSY_PIN, GPIO_MODE_INPUT);

    esp_err_t err;

    spi_bus_config_t buscfg =
    {
        .mosi_io_num = EPAPER_DIN_PIN,
        .miso_io_num = -1,
        .sclk_io_num = EPAPER_CLK_PIN,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
    };

    err = spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_DISABLED);
    if( err != ESP_OK )
    {
        printf("Error in spi_bus_initialize(): err %d", err);
    }
    assert(err == ESP_OK);

    spi_device_interface_config_t devcfg =
    {
        .command_bits = 0,
        .address_bits = 0,
        .dummy_bits = 0,
        .clock_speed_hz = EPAPER_SPI_FREQ,
        .mode = 0,
        .spics_io_num = EPAPER_CS_PIN,
        //.spics_io_num = -1,
        .queue_size = 1,
        //.flags = SPI_DEVICE_3WIRE | SPI_DEVICE_HALFDUPLEX,
    };

    err = spi_bus_add_device(SPI2_HOST, &devcfg, &spi);
    assert(err == ESP_OK);

    return 0;
}

/*int epd_init_4Grey()
{
    ifinit();

    epd_reset();
    epd_wait();
    epd_send_command(0x12);
    epd_wait();

    epd_send_command(0x21);
    epd_send_data(0x00);
    epd_send_data(0x00);

    epd_send_command(0x3C);
    epd_send_data(0x03);

    epd_send_command(0x0C);
    epd_send_data(0x8b);
    epd_send_data(0x9c);
    epd_send_data(0xa4);
    epd_send_data(0x0f);

    epd_4grey_lut();

    epd_send_command(0x11);
    epd_send_data(0x03);

    epd_set_window(0,0,400-1,300-1);
    epd_set_cursor(0,0);

    return 0;
}*/

static uint8_t initialized = 0; 
int epd_init(void)
{
    if(!initialized) 
    {
        DEV_Module_Init();
        initialized = 1;
    }

    // EPD Startup sequence
    epd_reset();
    epd_wait();
    epd_send_command(0x12);
    epd_wait();


    epd_send_command(0x21);
    epd_send_data(0x00);
    epd_send_data(0x00);

    epd_send_command(0x3C);
    epd_send_data(0x01);

    epd_send_command(0x11);
    epd_send_data(0x03);

    epd_set_window(0,0,400-1,300-1);
    epd_set_cursor(0,0);

    epd_wait();



    return 0;
}

// static void epd_4grey_lut()
// {
//     uint8_t i;
//         //WS byte 0~152, the content of VS[nX-LUTm], TP[nX], RP[n], SR[nXY], FR[n] and XON[nXY]
//     epd_send_command(0x32);					
//     for(i=0;i<227;i++)
//     {
//         epd_send_data(LUT_ALL[i]);
//     }	
//     //WS byte 153, the content of Option for LUT end	
//     epd_send_command(0x3F);					
//     epd_send_data(LUT_ALL[i++]);

//     //WS byte 154, the content of gate leve
//     epd_send_command(0x03);					
//     epd_send_data(LUT_ALL[i++]);//VGH

//     //WS byte 155~157, the content of source level
//     epd_send_command(0x04);					
//     epd_send_data(LUT_ALL[i++]);//VSH1
//     epd_send_data(LUT_ALL[i++]);//VSH2
//     epd_send_data(LUT_ALL[i++]);//VSL

//     //WS byte 158, the content of VCOM level
//     epd_send_command(0x2c);					
//     epd_send_data(LUT_ALL[i++]);//VCOM
// }

static void epd_set_window(uint16_t x_start, uint16_t y_start, uint16_t x_end, uint16_t y_end)
{
    epd_send_command(0x44);
    epd_send_data((x_start >> 3) & 0xFF);
    epd_send_data((x_end >> 3) & 0xFF);

    epd_send_command(0x45);
    epd_send_data(y_start & 0xFF);
    epd_send_data((y_start >> 8) & 0xFF);
    epd_send_data(y_end & 0xFF);
    epd_send_data((y_end >> 8) & 0xFF);
}

static void epd_turn_on_display()
{
    epd_send_command(0x22);
    epd_send_data(0xF7);
    epd_send_command(0x20);
    epd_wait();
}

static void epd_set_cursor(uint16_t x, uint16_t y)
{
    epd_send_command(0x4E);
    epd_send_data(x & 0xFF);

    epd_send_command(0x4F);
    epd_send_data(y & 0xFF);
    epd_send_data((y >> 8) & 0xFF);
}

void epd_clear(uint8_t color)
{
    epd_set_cursor(0,0);
    epd_send_command(0x24);
    for(uint16_t i = 0; i < 15000; i++)
    {
        epd_send_data(color);
    }

    epd_set_cursor(0,0);
    epd_send_command(0x26);
    for(uint16_t i = 0; i < 15000; i++)
    {
        epd_send_data(color);
    }
    epd_turn_on_display();
}

// void epd_set_partial_black(const uint8_t *buffer, int x, int y, int w, int l)
// {
//     epd_send_command(PARTIAL_IN);
//     epd_send_command(PARTIAL_WINDOW);
//     epd_send_data(x >> 8);
//     epd_send_data(x & 0xF8);
//     epd_send_data(((x & 0xF8) + w - 1) >> 8);
//     epd_send_data(((x & 0xF8) + w - 1) | 7);
//     epd_send_data(y >> 8);
//     epd_send_data(y & 0xFF);
//     epd_send_data((y + l - 1) >> 8);
//     epd_send_data((y + l - 1) & 0xFF);
//     epd_send_data(0x01);
//     vTaskDelay(pdMS_TO_TICKS(2));
//     epd_send_command(DATA_START_TRANSMISSION_1);
//     if(buffer)
//     {
//         for(int i = 0; i < w/8 *l; i++)
//         {
//             epd_send_data(buffer[i]);
//         }
//     }
//     vTaskDelay(pdMS_TO_TICKS(2));
//     epd_send_command(PARTIAL_OUT);
// }

// void epd_display_frame(const uint8_t *frame)
// {
//     printf("Sending frame\n");

//     epd_set_cursor(0,0);
//     epd_send_command(0x24);
//     for (int i = 0; i < (400 / 8) * 300; i++)
//     {
//         epd_send_data(frame[i]);
//     }

//     printf("done with 0x24 part\n");

//    epd_set_cursor(0,0);
//     epd_send_command(0x26);
//     for (int i = 0; i < 400 / 8 * 300; i++)
//     {
//         epd_send_data(frame[i]);
//     }

//     printf("done with 0x26 part\n");
//     epd_turn_on_display();
//     printf("done with turn_on_display\n");
// }


