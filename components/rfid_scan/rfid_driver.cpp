
#include "MFRC522_I2C.h"
// #include "sunbox.h"
// #include "gpio_config.c"


void rfid_init(void** sunbox_rfid, uint8_t sda_pin, uint8_t scl_pin)
{
    MFRC522 *rfid = new MFRC522((uint8_t)0x28, (uint8_t)0xFF);
    *sunbox_rfid = rfid;
    //  = (void*)rfid;
    //MFRC522 rfid((uint8_t)0x28);

    printf("Calling Wire.begin()\n");
    Wire.begin(sda_pin, scl_pin, 115200);
    rfid->PCD_Init();
    rfid->PCD_SetAntennaGain(7<<4);
    printf("ready to read RFID card\n");
}

// Note: returned buffer must be freed by calling function
uint8_t* rfid_dowork(void* sunbox_rfid)
{
    MFRC522 *rfid = (MFRC522 *)sunbox_rfid;

    if( rfid->PICC_IsNewCardPresent() )
    {
        printf("RFID found!  Attempting to read serial...\n");
        
        if( !rfid->PICC_ReadCardSerial() )
        {
            printf("Read failed... sleeping\n");
            // vTaskDelay(pdMS_TO_TICKS(1000));
            // continue;
            return NULL;
        }
        
        char rfid_uid_buf[32];
        memset(rfid_uid_buf, 0, sizeof(rfid_uid_buf));
        printf("Card UID");
        for(int i = 0; i < rfid->uid.size; i++)
        {
            if(i) sprintf(&rfid_uid_buf[3*i-1], ":");
            sprintf(&rfid_uid_buf[3*i], "%02X", rfid->uid.uidByte[i] );
        }
        printf(rfid_uid_buf);
        #if TEST_OLED
        oled_draw_text(0,0,rfid_uid_buf);
        #endif
        printf("\nDone with RFID read\n");

        const char *s = (const char*)rfid->PICC_GetTypeName(rfid->PICC_GetType(rfid->uid.sak));
        printf("Type name: %s\n", s);

//        uint8_t buf[18*16];
        uint8_t *buf = (uint8_t*)malloc(18*16);
        memset(buf, 0, 18*16);
        uint8_t size = 18;

        #if TEST_RFID_WRITE
        printf("Test write...\n");
        for(int i = 4; i < 16; i++)
        {
            //for(int j = 0; j < 4; j++)
                //buf[j] = i*4 + j;
            *(uint32_t*)&buf[0] = esp_random();
            rfid->MIFARE_Write(i, buf, 16);
        }
        printf("Write test done\n");
        memset(buf, 0, 18*16);
        #endif

        for(int i = 0; i < 16; i++)
        {
            rfid->MIFARE_Read(i, buf + 18*i, &size);
        }

        if( rfid->PICC_HaltA() != MFRC522::STATUS_OK )
        {
            printf("error trying to Halt\n");
        }
        
        printf("Contents:\n");
        for(int i = 0; i < 16; i++)
        {
            printf("page %d: %02X %02X %02X %02X\n", i, buf[18*i + 0], buf[18*i + 1], buf[18*i + 2], buf[18*i + 3]);
        }

        return buf;
    }

    return NULL;
}

