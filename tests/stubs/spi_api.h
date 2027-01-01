#pragma once
#include "objects.h"
void spi_init(spi_t *, int, int, int, int);
void spi_free(spi_t *);
void spi_format(spi_t *, int, int, int);
void spi_frequency(spi_t *, int);
int spi_busy(spi_t *);
