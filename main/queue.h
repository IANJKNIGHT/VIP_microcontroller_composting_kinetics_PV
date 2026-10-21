#ifndef QUEUE_H
#define QUEUE_H

#include <stdint.h>
#include <stdbool.h>
#include "sensor_data.h"

#define QUEUE_CAPACITY 64 // 64 slots absorbs up to multi-second SD card write delays

typedef struct {
    sensor_data_t data[QUEUE_CAPACITY];
    volatile uint16_t head; // Marked volatile for ISR/multi-task safety
    volatile uint16_t tail;
} sensor_queue_t;

void queue_init(sensor_queue_t *q);
bool queue_push(sensor_queue_t *q, const sensor_data_t *data);
bool queue_pop(sensor_queue_t *q, sensor_data_t *out_data);

#endif // QUEUE_H