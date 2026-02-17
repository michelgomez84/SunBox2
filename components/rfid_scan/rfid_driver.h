#pragma once

// #include "sunbox.h"


void rfid_init(void** sunbox_rfid, uint8_t sda, uint8_t scl);
uint8_t* rfid_dowork(void* sunbox_rfid);

