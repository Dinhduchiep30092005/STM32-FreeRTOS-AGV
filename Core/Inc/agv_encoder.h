#ifndef AGV_ENCODER_H
#define AGV_ENCODER_H
#include "agv_sensor_board.h"
typedef struct {
    uint32_t left_count;
    uint32_t right_count;
    uint32_t left_delta;
    uint32_t right_delta;
    float left_rpm_magnitude;
    float right_rpm_magnitude;
    uint32_t dt_ms;
    bool valid;
} AGV_EncoderSample;
void AGV_Encoder_Init(float counts_per_wheel_rev);
void AGV_Encoder_OnEXTI(uint16_t gpio_pin);
AGV_EncoderSample AGV_Encoder_Sample(void);
/* Đo tốc độ theo chu kỳ giữa hai xung (TIM2 đếm µs). Gọi UseTimer một lần lúc khởi tạo. */
void  AGV_Encoder_UseTimer(TIM_HandleTypeDef *htim_us);
/* wheel 0 = trái (PB6), 1 = phải (PB7). Trả rpm >= 0; 0 khi quá ENC_STALL_MS không có xung. */
float AGV_Encoder_GetRpmPeriod(uint8_t wheel);
/* Chẩn đoán: tổng số xung nhận, số xung bị loại vì mức cao quá ngắn (xung rung),
 * 8 chu kỳ gần nhất và 4 độ rộng mức cao gần nhất (µs, cũ -> mới) */
void  AGV_Encoder_GetDebug(uint8_t wheel, uint32_t *count, uint32_t *shortp,
                           uint32_t gaps[8], uint32_t widths[4]);
#endif
