#include <stdio.h>
#include "control.h"

/* Bien dich (tu thu muc goc):
 * gcc -ICore/Inc tests/test_control_pc.c Core/Src/control.c Core/Src/pid.c -o test_control_pc */

int main() {
    control_init();

    int16_t pwmL = 0, pwmR = 0;
    float rpmL = 0.0f, rpmR = 0.0f;
    float dt = 0.01f; // Chu kỳ 10ms

    printf("=== TEST 1: BAM LINE (line lech phai: err = +2) ===\n");
    for (int i = 1; i <= 3; i++) {
        control_line_step(2.0f, true, rpmL, rpmR, dt, &pwmL, &pwmR);
        printf("Buoc %d: PWM_L = %4d | PWM_R = %4d\n", i, pwmL, pwmR);
        rpmL += pwmL * 0.1f * dt;
        rpmR += pwmR * 0.1f * dt;
    }

    printf("\n=== TEST 2: BAM VAT THE (Khoang cach = 30cm, vat lech phai) ===\n");
    control_follow_step(30.0f, 0, 1, rpmL, rpmR, dt, &pwmL, &pwmR);
    printf("Ket qua: PWM_L = %4d | PWM_R = %4d\n", pwmL, pwmR);

    /* FOLLOW: xa hon FOLLOW_STOP_CM (7 cm) thi tien lai, gan hon thi dung yen */
    const float dist[2] = { 12.0f, 5.0f };
    for (int i = 0; i < 2; i++) {
        control_reset_all();
        control_follow_step(dist[i], 0, 0, 0.0f, 0.0f, dt, &pwmL, &pwmR);
        printf("\n=== TEST %d: BAM VAT THE, vat cach %.0f cm ===\n", 3 + i, dist[i]);
        printf("Ket qua: PWM_L = %4d | PWM_R = %4d\n", pwmL, pwmR);
    }

    return 0;
}