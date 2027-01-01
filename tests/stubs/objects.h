#pragma once
#include <stdint.h>
typedef struct { void (*tx_done_callback)(void *); } adaptor_t;
typedef struct { adaptor_t hal_ssi_adaptor; volatile uint32_t state; } spi_t;
#define SPI_STATE_TX_BUSY 1
#define HAL_OK 0
