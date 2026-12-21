#include "agv_encoder.h"
#include "app_config.h"
static volatile uint32_t encoder_l = 0, encoder_r = 0;
static uint32_t prev_l=0, prev_r=0, prev_ms=0;
static float cpwr = AGV_ENCODER_COUNTS_PER_WHEEL_REV;

/* ----- Đo tốc độ theo chu kỳ giữa hai xung -----
 * Mỗi cạnh lên ghi thời điểm theo TIM2 (1 µs, 16 bit, tràn sau 65,5 ms) và theo
 * HAL_GetTick (1 ms). TIM2 cho phần lẻ chính xác tới µs; HAL_GetTick cho biết
 * TIM2 đã tràn bao nhiêu lần: chu kỳ = d16 + 65536 x k, k chọn sao cho gần
 * d_ms x 1000 nhất (sai số của d_ms chỉ ±1 ms, nhỏ hơn nhiều so với 65,5 ms).
 * Giữ ENC_PERIOD_AVG chu kỳ gần nhất để trung bình: các khe trên đĩa không đều. */
typedef struct {
    uint32_t period_us[ENC_PERIOD_AVG];
    uint8_t  idx, n;              /* n: số chu kỳ hợp lệ đã có (<= ENC_PERIOD_AVG) */
    uint16_t last_cnt;            /* TIM2 lúc cạnh trước */
    uint32_t last_ms;             /* HAL_GetTick lúc cạnh trước */
    bool     started;             /* đã có ít nhất một cạnh */
    uint32_t last_gap;            /* chu kỳ được nhận gần nhất, µs (0: chưa có) */
    uint32_t rej_gap;             /* cạnh bị loại gần nhất cách cạnh được nhận bao xa, µs (0: không có) */
    uint8_t  warm;                /* số chu kỳ còn phải bỏ sau khi bánh đứng yên */
} EncPeriod_t;
static volatile EncPeriod_t per[2];
/* Chẩn đoán (lệnh ENC): 8 khoảng cách thô gần nhất giữa hai cạnh được nhận, µs */
static volatile uint32_t dbg_gap[2][8];
static volatile uint8_t  dbg_idx[2];
static volatile uint32_t dbg_rej[2];      /* số cạnh bị loại vì đến quá sớm */
static TIM_HandleTypeDef *us_tim = NULL;

void AGV_Encoder_Init(float counts_per_wheel_rev)
{
    if (counts_per_wheel_rev > 0.0f) cpwr=counts_per_wheel_rev;
    uint32_t primask = __get_PRIMASK(); __disable_irq();
    encoder_l=0; encoder_r=0;
    per[0].n = per[1].n = 0;
    per[0].idx = per[1].idx = 0;
    per[0].started = per[1].started = false;
    per[0].last_gap = per[1].last_gap = 0;
    per[0].rej_gap = per[1].rej_gap = 0;
    per[0].warm = per[1].warm = ENC_WARMUP_PERIODS;
    if (!primask) __enable_irq();
    prev_l=0; prev_r=0; prev_ms=HAL_GetTick();
}

void AGV_Encoder_UseTimer(TIM_HandleTypeDef *htim_us) { us_tim = htim_us; }

/* Khoảng thời gian (µs) từ cạnh được nhận trước tới thời điểm (cnt, ms) */
static uint32_t gap_us(const volatile EncPeriod_t *e, uint16_t cnt, uint32_t ms)
{
    uint32_t d_ms = ms - e->last_ms;
    uint32_t d16  = (uint16_t)(cnt - e->last_cnt);
    int32_t  k    = ((int32_t)(d_ms * 1000U) - (int32_t)d16 + 32768) / 65536;
    if (k < 0) k = 0;
    return d16 + 65536U * (uint32_t)k;
}

static void push_period(volatile EncPeriod_t *e, uint8_t w, uint32_t g)
{
    e->last_gap = g;
    /* Vừa quay lại sau khi đứng yên: bộ lọc chưa có chu kỳ để so nên có thể đã
     * nhận xung giả (1/3 khe) -> chỉ dùng làm mốc, không đưa vào tính rpm */
    if (e->warm > 0U) { e->warm--; return; }
    e->period_us[e->idx] = g;
    e->idx = (uint8_t)((e->idx + 1U) % ENC_PERIOD_AVG);
    if (e->n < ENC_PERIOD_AVG) e->n++;
    dbg_gap[w][dbg_idx[w]] = g;
    dbg_idx[w] = (uint8_t)((dbg_idx[w] + 1U) % 8U);
}

/* Trả số xung được tính cho cạnh này (0: xung giả, bị loại).
 * FC-03 (LM393 không trễ) có thể sinh thêm một cạnh lên ở mép kia của khe đĩa:
 * đo được ở bánh trái, khoảng cách xen kẽ 1/3 và 2/3 chu kỳ, làm rpm gấp đôi.
 * Cạnh đến sớm hơn ENC_MIN_GAP_FRAC x chu kỳ trước bị loại.
 * Gỡ kẹt: khi bánh tăng tốc mạnh, một xung thật có thể bị loại; từ đó mọi chu kỳ
 * nhận được dài gấp đôi và xung thật tiếp theo lại bị loại (rpm kẹt ở một nửa).
 * Xung giả nằm ở 1/3 khe, còn xung thật bị loại nằm giữa hai cạnh được nhận: nếu
 * cạnh bị loại chia đôi khoảng cách (tỉ lệ hai nửa 0,75 … 1,33) thì nó là xung thật,
 * tính hai chu kỳ bằng nửa khoảng cách. */
static uint8_t period_edge(volatile EncPeriod_t *e, uint8_t w)
{
    if (us_tim == NULL) return 1U;
    uint16_t cnt = (uint16_t)__HAL_TIM_GET_COUNTER(us_tim);
    uint32_t ms  = HAL_GetTick();
    if (e->started) {
        uint32_t d_ms = ms - e->last_ms;
        uint8_t counts = 1U;
        if (d_ms >= ENC_STALL_MS) {
            /* Bánh vừa quay lại sau khi đứng: chu kỳ này không phản ánh tốc độ */
            e->n = 0;
            e->idx = 0;
            e->last_gap = 0;
            e->warm = ENC_WARMUP_PERIODS;
            dbg_gap[w][dbg_idx[w]] = 999999U;
            dbg_idx[w] = (uint8_t)((dbg_idx[w] + 1U) % 8U);
        } else {
            uint32_t g = gap_us(e, cnt, ms);
            if (e->last_gap != 0U && (float)g < ENC_MIN_GAP_FRAC * (float)e->last_gap) {
                dbg_rej[w]++;
                e->rej_gap = g;
                return 0U;                    /* không cập nhật mốc thời gian */
            }
            float r = (e->rej_gap != 0U) ? (float)(g - e->rej_gap) / (float)e->rej_gap : 0.0f;
            if (r > 0.75f && r < 1.33f) {
                push_period(e, w, g / 2U);    /* cạnh bị loại là xung thật */
                push_period(e, w, g - g / 2U);
                counts = 2U;
            } else {
                push_period(e, w, g);
            }
        }
        e->rej_gap  = 0;
        e->last_cnt = cnt;
        e->last_ms  = ms;
        return counts;
    }
    e->rej_gap  = 0;
    e->last_cnt = cnt;
    e->last_ms  = ms;
    e->started  = true;
    return 1U;
}

void AGV_Encoder_OnEXTI(uint16_t pin)
{
    if (pin == AGV_ENCODER_L_PIN)      encoder_l += period_edge(&per[0], 0);
    else if (pin == AGV_ENCODER_R_PIN) encoder_r += period_edge(&per[1], 1);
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

    if (!started || n == 0U) return 0.0f;
    uint32_t d_ms = ms - last_ms;
    if (d_ms >= ENC_STALL_MS) return 0.0f;        /* lâu không có xung: bánh đứng */

    float rpm = 60.0e6f * (float)n / (cpwr * (float)sum);

    /* Bánh đang chậm lại: từ cạnh cuối tới giờ đã lâu hơn một chu kỳ trung bình,
     * nên tốc độ thật không thể lớn hơn giá trị tính từ khoảng thời gian đó. */
    uint32_t d16 = (uint16_t)(cnt - last_cnt);
    int32_t  k   = ((int32_t)(d_ms * 1000U) - (int32_t)d16 + 32768) / 65536;
    if (k < 0) k = 0;
    uint32_t since_us = d16 + 65536U * (uint32_t)k;   /* như gap_us(), trên bản sao */
    if (since_us > 0U) {
        float rpm_max = 60.0e6f / (cpwr * (float)since_us);
        if (rpm_max < rpm) rpm = rpm_max;
    }
    return rpm;
}

void AGV_Encoder_GetDebug(uint8_t wheel, uint32_t *count, uint32_t *early, uint32_t gaps[8])
{
    uint32_t primask = __get_PRIMASK(); __disable_irq();
    *count = (wheel == 0U) ? encoder_l : encoder_r;
    *early = dbg_rej[wheel & 1U];
    uint8_t i0 = dbg_idx[wheel & 1U];
    for (uint8_t i = 0; i < 8U; i++) gaps[i] = dbg_gap[wheel & 1U][(i0 + i) % 8U];  /* cũ -> mới */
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
