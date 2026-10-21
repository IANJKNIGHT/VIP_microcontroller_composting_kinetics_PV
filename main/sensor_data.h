#ifndef SENSOR_DATA_H
#define SENSOR_DATA_H

#include <stdint.h>
#include <stdbool.h>

#define QUEUE_CAPACITY 64

typedef struct
{
    uint32_t date_time; // Timestamp in milliseconds since boot
    uint8_t temperature;
    uint8_t humidity;
    uint16_t full_spectrum_ch0;
    uint16_t IR_only_ch1;
    int pwm_duty;
    float power;
} sensor_data_t;

typedef struct
{
    sensor_data_t data[QUEUE_CAPACITY];
    volatile uint16_t head;
    volatile uint16_t tail;
} sensor_queue_t;

extern sensor_queue_t g_sensor_queue;
extern sensor_data_t g_sensor_data;

void queue_init(sensor_queue_t *q);
bool queue_push(sensor_queue_t *q, const sensor_data_t *data);
bool queue_pop(sensor_queue_t *q, sensor_data_t *out_data);

#endif // SENSOR_DATA_H