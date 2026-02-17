#pragma once

#include "sunbox.h"

#ifdef __cplusplus
extern "C" {
#endif


void wifi_init_sta(sunbox_t *sunbox);

void update_rssi(sunbox_t *sunbox);


#ifdef __cplusplus
}
#endif
