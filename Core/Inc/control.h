#ifndef CONTROL_H
#define CONTROL_H

#include <stdint.h>
#include <stdbool.h>
#include "pid.h"

void control_init(void);
void control_reset_all(void);

// Đổi hệ số khi đang chạy, chỉ ControlTask được gọi
void control_set_gains(float kp_line, float kd_line,
                       float kp_spd,  float ki_spd,
                       float kp_dist, float vbase);

// PWM tính trước: FFG, FFML/FFMR, TRL/TRR (dùng cả khi chạy hở và chạy kín), chỉ ControlTask được gọi
void control_set_open_loop(float ff_gain, float ff_min_l, float ff_min_r,
                           float trim_l, float trim_r);

// 2 hàm nhóm trưởng yêu cầu ControlTask gọi
// err: vị trí line -2.0 (trái) .. +2.0 (phải), bước 0.5; valid = false khi mất line
// true khi xe rẽ hết mức quá LINE_SPIN_STOP_MS (đang xoay mãi): ControlTask dừng xe.
// control_reset_all() xóa cờ.
bool control_line_stuck(void);

// Tốc độ bánh ngoài (rpm) khi xoay tìm line, chỉ ControlTask được gọi
void control_set_search(float v);

// Thời gian xoay tại chỗ tối đa (ms) trước khi dừng xe (lệnh SPN), chỉ ControlTask được gọi
void control_set_spin_stop(float ms);

// Khởi động mềm khi chạy kín: nhân tốc độ đặt của cả hai bánh với k (0..1)
void control_set_ramp(float k);

void control_line_step(float err, bool valid, float rpmL, float rpmR,
                       float dt, int16_t *pwmL, int16_t *pwmR);

// Lệnh thử MV: giữ tốc độ vL, vR (rpm) bằng vòng PI tốc độ, chỉ ControlTask được gọi
void control_speed_step(float vL, float vR, float rpmL, float rpmR,
                        float dt, int16_t *pwmL, int16_t *pwmR);

void control_follow_step(float dist_cm, uint8_t fcL, uint8_t fcR,
                         float rpmL, float rpmR, float dt,
                         int16_t *pwmL, int16_t *pwmR);

#endif // CONTROL_H