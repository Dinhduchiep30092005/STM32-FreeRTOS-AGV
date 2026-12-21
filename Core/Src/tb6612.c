#include "tb6612.h"
#include <stdlib.h>
#include "main.h" // Thư viện chân GPIO sinh ra từ STM32CubeMX
#include "app_config.h" // MOTOR_L_INVERT, MOTOR_R_INVERT

extern TIM_HandleTypeDef htim3; // TIM3: PWMA = PA6 (CH1), PWMB = PA7 (CH2); TIM1 dành cho servo

#define MOTOR_TIM       htim3
#define CHANNEL_L       TIM_CHANNEL_1
#define CHANNEL_R       TIM_CHANNEL_2

void tb6612_init(void) {
    HAL_TIM_PWM_Start(&MOTOR_TIM, CHANNEL_L);
    HAL_TIM_PWM_Start(&MOTOR_TIM, CHANNEL_R);
    HAL_GPIO_WritePin(STBY_GPIO_Port, STBY_Pin, GPIO_PIN_SET);
    tb6612_stop();
}

void tb6612_set_motor(int16_t pwmL, int16_t pwmR) {
    // Đảo chiều theo cách nối dây động cơ, để PWM dương luôn là xe tiến
#if MOTOR_L_INVERT
    pwmL = (int16_t)-pwmL;
#endif
#if MOTOR_R_INVERT
    pwmR = (int16_t)-pwmR;
#endif
    // Động cơ Trái (Kênh A)
    if (pwmL > 0) {
        HAL_GPIO_WritePin(AIN1_GPIO_Port, AIN1_Pin, GPIO_PIN_SET);
        HAL_GPIO_WritePin(AIN2_GPIO_Port, AIN2_Pin, GPIO_PIN_RESET);
    } else if (pwmL < 0) {
        HAL_GPIO_WritePin(AIN1_GPIO_Port, AIN1_Pin, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(AIN2_GPIO_Port, AIN2_Pin, GPIO_PIN_SET);
    } else {
        // PWM 0 khi đang chạy: phanh ngắn mạch (IN1 = H, IN2 = L, PWM = L), giống
        // phần xung tắt của mọi PWM khác 0. Trước đây IN1 = IN2 = L (thả trôi):
        // bánh trong ở góc cua quay theo đà thêm khoảng 0,5 s, xe rẽ không đủ gắt.
        HAL_GPIO_WritePin(AIN1_GPIO_Port, AIN1_Pin, GPIO_PIN_SET);
        HAL_GPIO_WritePin(AIN2_GPIO_Port, AIN2_Pin, GPIO_PIN_RESET);
    }
    __HAL_TIM_SET_COMPARE(&MOTOR_TIM, CHANNEL_L, abs(pwmL));

    // Động cơ Phải (Kênh B)
    if (pwmR > 0) {
        HAL_GPIO_WritePin(BIN1_GPIO_Port, BIN1_Pin, GPIO_PIN_SET);
        HAL_GPIO_WritePin(BIN2_GPIO_Port, BIN2_Pin, GPIO_PIN_RESET);
    } else if (pwmR < 0) {
        HAL_GPIO_WritePin(BIN1_GPIO_Port, BIN1_Pin, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(BIN2_GPIO_Port, BIN2_Pin, GPIO_PIN_SET);
    } else {
        // Phanh như kênh A; dùng BIN1 = H (chân BIN2 kênh B hỏng chiều H)
        HAL_GPIO_WritePin(BIN1_GPIO_Port, BIN1_Pin, GPIO_PIN_SET);
        HAL_GPIO_WritePin(BIN2_GPIO_Port, BIN2_Pin, GPIO_PIN_RESET);
    }
    __HAL_TIM_SET_COMPARE(&MOTOR_TIM, CHANNEL_R, abs(pwmR));
}

// Dừng hẳn (IDLE, STOP, cả hai PWM = 0): thả trôi
void tb6612_stop(void) {
    HAL_GPIO_WritePin(AIN1_GPIO_Port, AIN1_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(AIN2_GPIO_Port, AIN2_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(BIN1_GPIO_Port, BIN1_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(BIN2_GPIO_Port, BIN2_Pin, GPIO_PIN_RESET);
    __HAL_TIM_SET_COMPARE(&MOTOR_TIM, CHANNEL_L, 0);
    __HAL_TIM_SET_COMPARE(&MOTOR_TIM, CHANNEL_R, 0);
}