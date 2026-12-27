#include "control.h"
#include "app_config.h"

#define V_BASE_DEFAULT     DEF_VBASE // Vận tốc đặt thẳng cơ bản (rpm), xem app_config.h
#define MAX_PWM            1000     // Giới hạn độ rộng xung PWM (0 - 1000)

// Khai báo 4 bộ PID nội bộ
static PID_t pid_line;
static PID_t pid_dist;
static PID_t pid_speed_L;
static PID_t pid_speed_R;

static float last_valid_err = 0.0f;
static float search_v = LINE_SEARCH_V;  // rpm bánh ngoài khi xoay tìm line (lệnh SV)
static float spin_stop_ms = (float)LINE_SPIN_STOP_MS;  // lệnh SPN
static float ramp = 1.0f;             // khởi động mềm (chạy kín): hệ số nhân tốc độ đặt 0..1
static float lost_s = 0.0f;           // thời gian mất line liên tục (s)
static float sat_s  = 0.0f;           // thời gian rẽ hết mức liên tục (s)
static bool  line_stuck = false;
static float v_base = V_BASE_DEFAULT;
static float ff_gain = DEF_FF_GAIN;
static float ff_min_l = DEF_FF_MIN_L, ff_min_r = DEF_FF_MIN_R;
static float trim_l  = DEF_TRIM_L,  trim_r = DEF_TRIM_R;

// Tốc độ mong muốn (rpm) -> PWM của một bánh.
// Chạy hở: PWM tính thẳng từ rpm, không cần encoder.
// Chạy kín: vẫn tính PWM trước như chạy hở (điểm xuất phát), rồi cộng vòng PI để
// bù phần chênh giữa rpm mong muốn và rpm đo. Khâu I lưu thẳng theo đơn vị PWM
// (pid->integral) để giới hạn SPD_I_MAX không đổi khi chỉnh KI2.
static int16_t speed_to_pwm(PID_t *pid, float v_target, float rpm,
                            float ff_min, float trim, float dt) {
    if (v_target <= 0.0f) { pid_reset(pid); return 0; }
#if CTRL_OPEN_LOOP
    float pwm = (ff_min + ff_gain * v_target) * trim;
    (void)pid; (void)rpm; (void)dt;
#else
    // Khởi động mềm: tăng dần tốc độ đặt thay vì cắt PWM, để khâu I không tích
    // luỹ trong lúc PWM bị giới hạn (trước đây vọt lên 90-160 rpm khi đặt 50)
    v_target *= ramp;
    float pwm = (ff_min + ff_gain * v_target) * trim;
    float e = v_target - rpm;
    float i_new = pid->integral + pid->Ki * e * dt;
    if (i_new >  SPD_I_MAX) i_new =  SPD_I_MAX;
    if (i_new < -SPD_I_MAX) i_new = -SPD_I_MAX;
    float u = pwm + pid->Kp * e + i_new;
    // Chống tích phân bão hòa: PWM đã chạm biên mà sai lệch còn đẩy ra ngoài thì
    // không cộng thêm vào khâu I
    if ((u > (float)MAX_PWM && e > 0.0f) || (u < 0.0f && e < 0.0f)) i_new = pid->integral;
    pid->integral = i_new;
    pwm = u;
#endif
    if (pwm > (float)MAX_PWM) pwm = (float)MAX_PWM;
    if (pwm < 0.0f)           pwm = 0.0f;
    return (int16_t)pwm;
}

void control_init(void) {
    // PID Line (vòng ngoài): err [-2..+2] -> chênh lệch tốc độ [-100..+100 rpm]
    pid_init(&pid_line, DEF_KP_LINE, 0.0f, DEF_KD_LINE, -100.0f, 100.0f, 20.0f);
    // PID Khoảng cách: khoảng cách -> V_base [-150..+150 rpm]
    pid_init(&pid_dist, 8.0f, 0.2f, 1.0f, -150.0f, 150.0f, 50.0f);
    // PI tốc độ 2 bánh (vòng trong), tính trong speed_to_pwm (không dùng pid_update):
    // chỉ dùng Kp, Ki và integral (đơn vị PWM). Kd = 0 vì rpm đo theo chu kỳ xung còn nhiễu.
    pid_init(&pid_speed_L, DEF_KP_SPD, DEF_KI_SPD, 0.0f, 0.0f, MAX_PWM, SPD_I_MAX);
    pid_init(&pid_speed_R, DEF_KP_SPD, DEF_KI_SPD, 0.0f, 0.0f, MAX_PWM, SPD_I_MAX);
}

void control_reset_all(void) {
    pid_reset(&pid_line);
    pid_reset(&pid_dist);
    pid_reset(&pid_speed_L);
    pid_reset(&pid_speed_R);
    last_valid_err = 0.0f;
    lost_s = 0.0f;
    sat_s  = 0.0f;
    line_stuck = false;
}

bool control_line_stuck(void) { return line_stuck; }

void control_set_search(float v) { search_v = v; }

void control_set_spin_stop(float ms) { spin_stop_ms = ms; }

void control_set_ramp(float k) { ramp = (k < 0.0f) ? 0.0f : (k > 1.0f ? 1.0f : k); }

// Chỉ ControlTask được gọi. Không reset tích phân để xe không giật khi đổi hệ số.
void control_set_gains(float kp_line, float kd_line,
                       float kp_spd,  float ki_spd,
                       float kp_dist, float vbase) {
    pid_line.Kp = kp_line;
    pid_line.Kd = kd_line;
    pid_speed_L.Kp = kp_spd;
    pid_speed_R.Kp = kp_spd;
    pid_speed_L.Ki = ki_spd;
    pid_speed_R.Ki = ki_spd;
    pid_dist.Kp = kp_dist;
    v_base = vbase;
}

void control_set_open_loop(float gain, float min_l, float min_r, float tl, float tr) {
    ff_gain  = gain;
    ff_min_l = min_l;
    ff_min_r = min_r;
    trim_l  = tl;
    trim_r  = tr;
}

void control_line_step(float err, bool valid, float rpmL, float rpmR,
                       float dt, int16_t *pwmL, int16_t *pwmR) {
    float v_target_L = 0.0f;
    float v_target_R = 0.0f;

    // Line vừa lọt vào khe giữa hai mắt: chưa coi là mất, giữ vị trí lần trước
    // thêm LINE_LOST_HOLD_MS để xe tiếp tục rẽ theo hướng cũ (tránh đi ziczac).
    if (!valid) {
        lost_s += dt;
        if (lost_s * 1000.0f < (float)LINE_LOST_HOLD_MS) {
            err = last_valid_err;
            valid = true;
        }
    } else {
        lost_s = 0.0f;
    }

    // Xử lý khi mất line: xoay về phía line vừa mất; tìm quá LINE_SEARCH_FLIP_MS
    // mà chưa thấy thì đổi sang phía ngược lại (xe có thể đã cắt ngang qua line,
    // khi đó line nằm ở phía kia).
    if (!valid) {
        bool flip = (lost_s * 1000.0f >= (float)LINE_SEARCH_FLIP_MS);
        if ((last_valid_err < 0.0f) != flip) {
            // Encoder một kênh không biết chiều quay nên không đặt tốc độ âm:
            // một bánh đứng yên, bánh kia chạy để xoay về phía line vừa mất
            v_target_L = 0.0f;
            v_target_R =  search_v;
        } else {
            v_target_L =  search_v;
            v_target_R = 0.0f;
        }
    } else {
        last_valid_err = err;
        // u_steer cùng dấu với err: err > 0 (line bên phải) -> bánh trái nhanh hơn
        // err là số lẻ (bước 0.5): lệch nửa mắt chỉ chỉnh nửa mức, không bị làm tròn lên 1
        float u_steer = pid_update(&pid_line, err, 0.0f, dt);

        // Giảm tốc khi vào cua: line càng lệch thì tốc độ tiến càng giảm (lệch 2
        // mắt còn 1 - LINE_CURVE_SLOW_FRAC), lực rẽ u_steer giữ nguyên. Tỉ lệ rẽ /
        // tiến tăng nên xe ôm cua gắt hơn mà không cần KP1 cao (KP1 cao làm lắc
        // trên đường thẳng); đi chậm trong cua cũng ít lố hơn.
        float a = (err < 0.0f) ? -err : err;
        if (a > 2.0f) a = 2.0f;
        float v_eff = v_base * (1.0f - LINE_CURVE_SLOW_FRAC * a / 2.0f);
        v_target_L = v_eff + u_steer;
        v_target_R = v_eff - u_steer;

        // Bánh trong cua giữ tối thiểu LINE_INNER_MIN_FRAC (của tốc độ đã giảm) để
        // xe rẽ vòng cung. Chỉ khi line ở sát mép ngoài cùng (chỉ còn S1 hoặc S5,
        // err = ±2: sắp mất line) mới cho bánh trong dừng để xe xoay gắt.
        if (err > -2.0f && err < 2.0f) {
            float v_min = v_eff * LINE_INNER_MIN_FRAC;
            if (v_target_L < v_min) v_target_L = v_min;
            if (v_target_R < v_min) v_target_R = v_min;
        }

        // Bánh trong đứng yên (line chỉ còn ở S1/S5) liên tục quá lâu: xe đang xoay
        // tại chỗ chứ không bám line -> dừng (ControlTask gửi M0). Ở ±1.5 bánh trong
        // vẫn quay nên xe đang ôm cua dài, không được tính là xoay.
        if (err >= 2.0f || err <= -2.0f) {
            sat_s += dt;
            if (sat_s * 1000.0f >= spin_stop_ms) line_stuck = true;
        } else {
            sat_s = 0.0f;
        }
    }

    if (line_stuck) { *pwmL = 0; *pwmR = 0; return; }

    if (v_target_L < 0.0f) v_target_L = 0.0f;
    if (v_target_R < 0.0f) v_target_R = 0.0f;

    // Vòng trong: tính giá trị PWM cấp cho 2 bánh
    *pwmL = speed_to_pwm(&pid_speed_L, v_target_L, rpmL, ff_min_l, trim_l, dt);
    *pwmR = speed_to_pwm(&pid_speed_R, v_target_R, rpmR, ff_min_r, trim_r, dt);
}

// Lệnh thử MV: giữ tốc độ hai bánh (rpm) bằng vòng PI, dùng để chỉnh KP2/KI2 khi kê bánh
void control_speed_step(float vL, float vR, float rpmL, float rpmR,
                        float dt, int16_t *pwmL, int16_t *pwmR) {
    *pwmL = speed_to_pwm(&pid_speed_L, vL, rpmL, ff_min_l, trim_l, dt);
    *pwmR = speed_to_pwm(&pid_speed_R, vR, rpmR, ff_min_r, trim_r, dt);
}

void control_follow_step(float dist_cm, uint8_t fcL, uint8_t fcR,
                         float rpmL, float rpmR, float dt,
                         int16_t *pwmL, int16_t *pwmR) {
    // Dừng an toàn khi vật quá gần
    if (dist_cm < FOLLOW_STOP_CM && dist_cm > 0.0f) {
        control_reset_all();
        *pwmL = 0;
        *pwmR = 0;
        return;
    }

    // Dương khi vật xa hơn FOLLOW_STOP_CM -> xe tiến lại gần; không lùi vì encoder không biết chiều quay
    float v_base_follow = pid_update(&pid_dist, dist_cm, FOLLOW_STOP_CM, dt);
    if (v_base_follow < 0.0f) v_base_follow = 0.0f;

    float u_turn = 0.0f;
    if (fcL == 1 && fcR == 0)      u_turn = -35.0f;
    else if (fcL == 0 && fcR == 1) u_turn =  35.0f;

    float v_target_L = v_base_follow + u_turn;
    float v_target_R = v_base_follow - u_turn;
    if (v_target_L < 0.0f) v_target_L = 0.0f;
    if (v_target_R < 0.0f) v_target_R = 0.0f;
    if (v_target_L > FOLLOW_V_MAX) v_target_L = FOLLOW_V_MAX;
    if (v_target_R > FOLLOW_V_MAX) v_target_R = FOLLOW_V_MAX;

    *pwmL = speed_to_pwm(&pid_speed_L, v_target_L, rpmL, ff_min_l, trim_l, dt);
    *pwmR = speed_to_pwm(&pid_speed_R, v_target_R, rpmR, ff_min_r, trim_r, dt);
}