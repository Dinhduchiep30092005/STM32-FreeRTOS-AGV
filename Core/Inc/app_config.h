#ifndef APP_CONFIG_H
#define APP_CONFIG_H

/* ----- Chu kỳ (ms) ----- */
#define CONTROL_PERIOD_MS      10
#define SENSOR_PERIOD_MS       10
#define SONAR_PERIOD_MS        60
#define MODE_WAIT_MS           20
#define COMM_TELEMETRY_MS     100
#define UI_PERIOD_MS          100   /* OLED vẽ lại mỗi 2 chu kỳ */

/* ----- Ưu tiên (số lớn = cao) ----- */
#define PRIO_CONTROL            5
#define PRIO_SENSOR             4
#define PRIO_SONAR              3
#define PRIO_MODE               3
#define PRIO_COMM               2
#define PRIO_UI                 1

/* ----- Stack (word) ----- */
#define STACK_CONTROL         256
#define STACK_SENSOR          160
#define STACK_SONAR           192
#define STACK_MODE            128
#define STACK_COMM            320
#define STACK_UI              320

/* ----- Encoder ----- */
#define ENC_CPWR             20.0f  /* count / vòng bánh: Mảng 1 hiệu chuẩn lại */
/* Đo tốc độ theo chu kỳ giữa hai xung (TIM2 1 µs), thay cho đếm xung trong 100 ms
 * (chỉ phân giải 30 rpm). */
#define ENC_PERIOD_AVG          2   /* trung bình số chu kỳ gần nhất (khe đĩa không đều) */
#define ENC_STALL_MS          400   /* quá mức này không có xung -> rpm = 0 (dưới ~7,5 rpm) */
#define ENC_MIN_HIGH_US      1000U  /* cạnh lên chỉ được tính khi mức cao sau nó dài hơn mức này:
                                       loại xung rung của FC-03 (xung thật >= 3 ms dưới 300 rpm) */

/* ----- Siêu âm và servo ----- */
#define OBSTACLE_CM_LINE     15.0f
#define OBSTACLE_CM_FOLLOW    5.0f  /* M2: gần hơn thì chặn hẳn, xa hơn FOLLOW_STOP_CM mới cho chạy lại */
#define OBSTACLE_CLEAR_CM    20.0f
#define FOLLOW_STOP_CM        7.0f  /* M2: gần hơn mức này thì đứng yên, xa hơn thì tiến lại */
#define FOLLOW_MAX_CM        60.0f  /* M2: vật xa hơn mức này coi như mất mục tiêu -> đứng yên */
#define FOLLOW_V_MAX         60.0f  /* M2: tốc độ đặt tối đa mỗi bánh (rpm) */
#define OBSTACLE_CLEAR_COUNT    3
#define SERVO_CENTER           90
#define SERVO_HOLD_CYCLES       5   /* giữ mỗi góc 5 x 60 ms = 300 ms        */
#define SERVO_SETTLE_CYCLES     3   /* chỉ tin kết quả đo sau 180 ms đứng yên */

/* ----- Máy trạng thái ----- */
#define STOP_RESUME_MS       1000
#define LINE_LOST_IDLE_MS    4000 /* mất line lâu hơn mức này -> IDLE (2 s chưa đủ để xoay về line) */
#define LINE_SEARCH_FLIP_MS  1500 /* tìm line một phía quá mức này thì đổi sang phía kia */
#define LINE_SEARCH_V        70.0f /* rpm thật bánh ngoài khi xoay tìm line, lệnh SV. Các số cũ
                                      (60 quá chậm, 140 xoay lố) đo khi encoder trái đếm gấp đôi */
#define LINE_ALL_BLACK_STOP_MS 500 /* cả 5 mắt đen lâu hơn mức này khi bám line -> về IDLE */
#define LINE_LOST_HOLD_MS     200 /* line vừa mất: giữ hướng rẽ cũ trong khoảng này rồi mới tìm line */
#define LINE_INNER_MIN_FRAC  0.25f /* bánh trong giữ >= 25% tốc độ tiến; chỉ khi chỉ còn S1/S5 (err = ±2) mới được dừng */
#define LINE_CURVE_SLOW_FRAC 0.6f  /* giảm tốc khi vào cua: lệch 2 mắt còn 40% tốc độ tiến (0.7 ôm cua quá đà) */
#define LINE_SPIN_STOP_MS    3000 /* chỉ còn S1/S5 (bánh trong đứng) liên tục lâu hơn mức này -> dừng xe
                                     (lệnh SPN). 1500 dừng xe khi đang xoay đúng chiều về line ở góc
                                     gấp khúc (22/12, line nằm chéo dưới gầm, S1 và S5 cùng đen) */
#define MANUAL_TEST_MS       3000 /* lệnh MT <trái> <phải> (PWM) và MV <trái> <phải> (rpm, chạy kín): tự dừng sau mức này */
#define SOFT_START_MS         300 /* vào LINE/FOLLOW: PWM tăng dần từ 0 trong khoảng này (bánh xoay kịp quay thẳng) */
#define SENSOR_STALE_MS        50   /* dữ liệu cũ hơn mức này -> dừng xe */
#define RANGE_STALE_MS        150   /* qRange: hơn 2 chu kỳ sonar (60 ms)   */

/* ----- Tham số mặc định (khớp control_init của Mảng 2) ----- */
/* 22/12, chạy kín, VB 50, cảm biến đã hạ sát sàn: KP1 15 / KD1 3 đi gần trọn vòng đường.
 * KP1 30 làm bánh trong đứng hẳn ở err ±1 (PWM ~115 không lăn nổi trên sàn) -> xe xoay
 * tại chỗ, quét qua line. Số cũ 55 / 8 là của chạy hở với rpm đo gấp đôi. */
#define DEF_KP_LINE          15.0f
#define DEF_KD_LINE           3.0f
/* PI tốc độ (chạy kín), cộng thêm vào PWM tính trước FFM + FFG x rpm:
 * KP2: PWM cho mỗi rpm sai lệch; KI2: PWM cho mỗi rpm x giây sai lệch.
 * Bánh tăng khoảng 1 rpm cho mỗi PWM, nên KP2 7,5 (giá trị cũ) làm vòng dao động. */
#define DEF_KP_SPD            0.5f   /* 22/12: PI chỉ bù chậm, PWM tính trước làm chính. Encoder 20 khe ở */
#define DEF_KI_SPD            2.0f   /* 50 rpm có xung mỗi 60 ms: PI mạnh (1,5 / 8) phản ứng trễ, xe xoay quá đà */
#define SPD_I_MAX           400.0f   /* giới hạn khâu I (đơn vị PWM), hai chiều */
#define DEF_KP_DIST           8.0f
#define DEF_VBASE            50.0f   /* rpm thật (chạy kín); vào cua tự giảm (LINE_CURVE_SLOW_FRAC).
                                        Người dùng muốn chạy chậm cho chắc (22/12) */

/* ----- Chạy hở: không dùng encoder để giữ tốc độ -----
 * 1: PWM = (FF_MIN_x + FF_GAIN * rpm_mong_muốn) * TRIM_x, bỏ qua vòng PI tốc độ.
 *    Dùng khi encoder hỏng hoặc thiếu (hiện chỉ còn 1 FC-03 chạy được).
 * 0: chạy kín: PWM = (FF_MIN_x + FF_GAIN * rpm) * TRIM_x + PI(rpm mong muốn - rpm đo).
 *    Đủ 2 FC-03 từ 21/12/2026 nên đang dùng 0. */
#define CTRL_OPEN_LOOP          0
/* Đo khi kê bánh (encoder còn tốt): PWM 150/250/350/500 -> 96/161/199/352 rpm,
 * khớp rpm ≈ 0,715 x (PWM - 30) -> FFG ≈ 1,4. FFM lấy 60 (dư cho tải trên sàn). */
/* 22/12/2026, kê bánh, encoder đã lọc xung giả: MV 60/120/200 cần PWM 150/265/395
 * -> PWM ≈ 45 + 1,75 x rpm. FFM để 100 (dư cho tải trên sàn, PI bù phần còn lại).
 * Số cũ (FFG 1,4, FFM 200) tính theo rpm đo gấp đôi do encoder trái đếm xung giả. */
#define DEF_FF_GAIN           1.75f  /* PWM cho mỗi rpm mong muốn              */
/* PWM nền riêng mỗi bánh. Nền thấp (130) thì vào cua bánh ngoài không đủ lực
 * kéo cả xe xoay. Trước đây bánh phải để cao hơn 70 vì tưởng kênh B yếu; thực ra
 * dây động cơ trái bị chập chờn rồi đứt. Sau khi hàn lại, MT 300/450/600 cho hai
 * bánh quay gần bằng nhau -> hai nền bằng nhau. */
#define DEF_FF_MIN_L        130.0f   /* PWM nền bánh trái: 100 (đo khi kê bánh) quá thấp trên sàn,  */
#define DEF_FF_MIN_R        130.0f   /* bánh trong ở tốc độ thấp không lăn nổi (22/12)              */
#define DEF_TRIM_L            1.00f  /* hệ số bù bánh trái: tăng nếu xe lệch sang trái */
#define DEF_TRIM_R            1.00f  /* hệ số bù bánh phải: tăng nếu xe lệch sang phải */

/* ----- Chiều quay động cơ -----
 * 1: đảo chiều bánh đó trong tb6612_set_motor() để khớp cách nối dây A01/A02,
 *    B01/B02 trên xe (PWM dương luôn nghĩa là xe tiến).
 * Kênh B chỉ quay được khi BIN1 = HIGH (BIN2 = HIGH thì bánh đứng: nghi đường
 * PB15 -> BIN2 hở hoặc nửa cầu kênh B hỏng). Vì vậy kênh B KHÔNG đảo trong
 * firmware; chiều tiến có được nhờ đổi chỗ hai dây động cơ ở B01/B02. */
#define MOTOR_L_INVERT          1   /* kênh A: AIN1/AIN2, PWMA */
#define MOTOR_R_INVERT          0   /* kênh B: BIN1/BIN2, PWMB */

/* Mảng 2 đã thêm control_set_gains() (02, mục 4, việc 7) */
#define CONTROL_HAS_SET_GAINS   1

#endif
