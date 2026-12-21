#include "agv_encoder.h"
#include "app_config.h"
static volatile uint32_t encoder_l = 0, encoder_r = 0;
static uint32_t prev_l=0, prev_r=0, prev_ms=0;
static float cpwr = AGV_ENCODER_COUNTS_PER_WHEEL_REV;

/* ----- Lọc xung giả theo độ rộng mức cao -----
 * FC-03 (LM393 không trễ) rung ở mép khe đĩa, sinh các xung rất ngắn. Ở bánh trái
 * một xung rung lọt qua mỗi khe làm rpm gấp đôi. EXTI bắt cả hai cạnh; một cạnh
 * lên chỉ được tính khi mức cao sau nó kéo dài >= ENC_MIN_HIGH_US (xung thật giữ
 * mức cao khoảng 1/3 chu kỳ, >= 3 ms dưới 300 rpm). Không so với chu kỳ trước nên
 * không bị kẹt khi bánh tăng tốc mạnh (cách lọc theo chu kỳ trước đây bị kẹt).
 * Cạnh lên được xác nhận lúc cạnh xuống, thời điểm dùng là của cạnh lên.
 *
 * ----- Đo tốc độ theo chu kỳ giữa hai cạnh lên được nhận -----
 * Thời điểm lấy theo TIM2 (1 µs, 16 bit, tràn sau 65,5 ms) và HAL_GetTick (1 ms):
 * chu kỳ = d16 + 65536 x k, k chọn sao cho gần d_ms x 1000 nhất.
 * Giữ ENC_PERIOD_AVG chu kỳ gần nhất để trung bình: các khe trên đĩa không đều. */
typedef struct {
    uint32_t period_us[ENC_PERIOD_AVG];
    uint8_t  idx, n;              /* n: số chu kỳ hợp lệ đã có (<= ENC_PERIOD_AVG) */
    uint16_t last_cnt;            /* TIM2 lúc cạnh lên được nhận gần nhất */
    uint32_t last_ms;             /* HAL_GetTick lúc đó */
    bool     started;             /* đã có ít nhất một cạnh được nhận */
    bool     high;                /* chân đang ở mức cao (theo các ngắt đã thấy) */
    uint16_t rise_cnt;            /* thời điểm cạnh lên đang chờ xác nhận */
    uint32_t rise_ms;
} EncPeriod_t;
static volatile EncPeriod_t per[2];
/* Chẩn đoán (lệnh ENC) */
static volatile uint32_t dbg_gap[2][8];   /* 8 chu kỳ gần nhất, µs */
static volatile uint8_t  dbg_idx[2];
static volatile uint32_t dbg_width[2][4]; /* 4 độ rộng mức cao được nhận gần nhất, µs */
static volatile uint8_t  dbg_widx[2];
static volatile uint32_t dbg_short[2];    /* số xung bị loại vì quá ngắn */
static TIM_HandleTypeDef *us_tim = NULL;

void AGV_Encoder_Init(float counts_per_wheel_rev)
{
    if (counts_per_wheel_rev > 0.0f) cpwr=counts_per_wheel_rev;
    uint32_t primask = __get_PRIMASK(); __disable_irq();
    encoder_l=0; encoder_r=0;
    for (uint8_t w = 0; w < 2U; w++) {
        per[w].n = 0; per[w].idx = 0;
        per[w].started = false;
        per[w].high = false;
    }
    if (!primask) __enable_irq();
    prev_l=0; prev_r=0; prev_ms=HAL_GetTick();
}

void AGV_Encoder_UseTimer(TIM_HandleTypeDef *htim_us) { us_tim = htim_us; }

/* Khoảng thời gian (µs) giữa hai thời điểm (cnt0, ms0) -> (cnt1, ms1) */
static uint32_t elapsed_us(uint16_t cnt0, uint32_t ms0, uint16_t cnt1, uint32_t ms1)
{
    uint32_t d_ms = ms1 - ms0;
    uint32_t d16  = (uint16_t)(cnt1 - cnt0);
    if (d_ms > 60000U) d_ms = 60000U;          /* tránh tràn khi tính k */
    int32_t  k    = ((int32_t)(d_ms * 1000U) - (int32_t)d16 + 32768) / 65536;
    if (k < 0) k = 0;
    return d16 + 65536U * (uint32_t)k;
}

/* Một cạnh lên thật tại (cnt, ms) */
static void accept_edge(volatile EncPeriod_t *e, uint8_t w, uint16_t cnt, uint32_t ms)
{
    if (e->started) {
        if (ms - e->last_ms >= ENC_STALL_MS) {
            /* Bánh vừa quay lại sau khi đứng: chu kỳ này không phản ánh tốc độ */
            e->n = 0;
            e->idx = 0;
            dbg_gap[w][dbg_idx[w]] = 999999U;
        } else {
            uint32_t g = elapsed_us(e->last_cnt, e->last_ms, cnt, ms);
            e->period_us[e->idx] = g;
            e->idx = (uint8_t)((e->idx + 1U) % ENC_PERIOD_AVG);
            if (e->n < ENC_PERIOD_AVG) e->n++;
            dbg_gap[w][dbg_idx[w]] = g;
        }
        dbg_idx[w] = (uint8_t)((dbg_idx[w] + 1U) % 8U);
    }
    e->last_cnt = cnt;
    e->last_ms  = ms;
    e->started  = true;
    if (w == 0U) encoder_l++; else encoder_r++;
}

static void on_edge(volatile EncPeriod_t *e, uint8_t w, GPIO_TypeDef *port, uint16_t pin)
{
    if (us_tim == NULL) return;
    uint16_t cnt = (uint16_t)__HAL_TIM_GET_COUNTER(us_tim);
    uint32_t ms  = HAL_GetTick();
    if (HAL_GPIO_ReadPin(port, pin) == GPIO_PIN_SET) {
        if (!e->high) {                       /* cạnh lên: chờ xem mức cao giữ bao lâu */
            e->high = true;
            e->rise_cnt = cnt;
            e->rise_ms  = ms;
        }
    } else if (e->high) {                     /* cạnh xuống: xác nhận cạnh lên trước đó */
        e->high = false;
        uint32_t width = elapsed_us(e->rise_cnt, e->rise_ms, cnt, ms);
        if (width >= ENC_MIN_HIGH_US) {
            accept_edge(e, w, e->rise_cnt, e->rise_ms);
            dbg_width[w][dbg_widx[w]] = width;
            dbg_widx[w] = (uint8_t)((dbg_widx[w] + 1U) % 4U);
        } else {
            dbg_short[w]++;
        }
    }
    /* Mức đọc được trùng trạng thái cũ: một cặp cạnh quá nhanh đã lọt giữa hai lần
     * đọc (xung rung), bỏ qua */
}

void AGV_Encoder_OnEXTI(uint16_t pin)
{
    if (pin == AGV_ENCODER_L_PIN)      on_edge(&per[0], 0, AGV_ENCODER_L_PORT, AGV_ENCODER_L_PIN);
    else if (pin == AGV_ENCODER_R_PIN) on_edge(&per[1], 1, AGV_ENCODER_R_PORT, AGV_ENCODER_R_PIN);
}

float AGV_Encoder_GetRpmPeriod(uint8_t wheel)
{
    if (wheel > 1U || us_tim == NULL || cpwr <= 0.0f) return 0.0f;
    volatile EncPeriod_t *e = &per[wheel];

    uint32_t primask = __get_PRIMASK(); __disable_irq();
    uint8_t  n = e->n;
    bool     started = e->started;
    uint16_t last_cnt = e->last_cnt;
    uint32_t last_ms = e->last_ms;
    uint32_t sum = 0;
    for (uint8_t i = 0; i < n; i++) sum += e->period_us[i];
    uint16_t cnt = (uint16_t)__HAL_TIM_GET_COUNTER(us_tim);
    uint32_t ms  = HAL_GetTick();
    if (!primask) __enable_irq();

    if (!started || n == 0U || sum == 0U) return 0.0f;
    if (ms - last_ms >= ENC_STALL_MS) return 0.0f;    /* lâu không có xung: bánh đứng */

    float rpm = 60.0e6f * (float)n / (cpwr * (float)sum);

    /* Bánh đang chậm lại: từ cạnh cuối tới giờ đã lâu hơn một chu kỳ trung bình,
     * nên tốc độ thật không thể lớn hơn giá trị tính từ khoảng thời gian đó.
     * (Cạnh lên chỉ được xác nhận ở cạnh xuống, nên cộng thêm thời gian mức cao
     * tối thiểu để không hạ rpm oan.) */
    uint32_t since_us = elapsed_us(last_cnt, last_ms, cnt, ms);
    float avg_us = (float)sum / (float)n;
    if ((float)since_us > avg_us * 1.5f) {
        float rpm_max = 60.0e6f / (cpwr * (float)since_us);
        if (rpm_max < rpm) rpm = rpm_max;
    }
    return rpm;
}

void AGV_Encoder_GetDebug(uint8_t wheel, uint32_t *count, uint32_t *shortp,
                          uint32_t gaps[8], uint32_t widths[4])
{
    uint8_t w = wheel & 1U;
    uint32_t primask = __get_PRIMASK(); __disable_irq();
    *count  = (w == 0U) ? encoder_l : encoder_r;
    *shortp = dbg_short[w];
    uint8_t i0 = dbg_idx[w];
    for (uint8_t i = 0; i < 8U; i++) gaps[i] = dbg_gap[w][(i0 + i) % 8U];      /* cũ -> mới */
    uint8_t j0 = dbg_widx[w];
    for (uint8_t i = 0; i < 4U; i++) widths[i] = dbg_width[w][(j0 + i) % 4U];
    if (!primask) __enable_irq();
}

AGV_EncoderSample AGV_Encoder_Sample(void)
{
    AGV_EncoderSample s={0};
    uint32_t primask = __get_PRIMASK(); __disable_irq();
    s.left_count=encoder_l;
    s.right_count=encoder_r;
    if (!primask) __enable_irq();
    uint32_t now=HAL_GetTick();
    s.dt_ms=now-prev_ms; /* unsigned wrap is defined */
    s.left_delta=s.left_count-prev_l;
    s.right_delta=s.right_count-prev_r;
    s.valid=(s.dt_ms>0U && cpwr>0.0f);
    if (s.valid) {
        s.left_rpm_magnitude=(float)s.left_delta*60000.0f/(cpwr*(float)s.dt_ms);
        s.right_rpm_magnitude=(float)s.right_delta*60000.0f/(cpwr*(float)s.dt_ms);
    }
    prev_l=s.left_count; prev_r=s.right_count; prev_ms=now;
    return s;
}
