#include "agv_line.h"
AGV_LineSample AGV_Line_Read(void)
{
    const uint16_t pins[5] = {AGV_LINE_0, AGV_LINE_1, AGV_LINE_2, AGV_LINE_3, AGV_LINE_4};
    const int8_t weights[5] = {-2,-1,0,1,2};
    /* Vị trí line ở lần đọc trước. Chỉ SensorTask gọi hàm này nên biến static an toàn. */
    static float last_error = 0.0f;
    /* Vị trí line hợp lệ trước last_error (khác last_error): cho biết line đang
     * dịch về phía nào. Và thời điểm bắt đầu báo "mắt ảo" (xem cuối hàm). */
    static float prev_error = 0.0f;
    static uint32_t virt_since = 0;
    static bool     virt_on = false;
    /* Lọc chống dội từng mắt: chỉ nhận trạng thái mới khi LINE_DEBOUNCE_N lần đọc
     * liên tiếp (mỗi lần 10 ms) cùng cho kết quả đó. Khi động cơ kéo dòng lớn,
     * nhiễu trên nguồn/GND làm một mắt lật sai trong một mẫu lẻ; line thật đi
     * qua thì vẫn được nhận sau 20-30 ms. */
    static bool    stable[5];
    static uint8_t diff[5];
    AGV_LineSample out = {0};
    bool det[5];
    for (uint32_t i=0; i<5; ++i) {
        if (!(AGV_LINE_USE_MASK & (1U << (4U-i)))) { det[i] = false; continue; }  /* mắt bị tắt */
        bool raw = HAL_GPIO_ReadPin(AGV_LINE_PORT,pins[i]) == AGV_LINE_ACTIVE;
        if (raw == stable[i]) {
            diff[i] = 0;
        } else if (++diff[i] >= LINE_DEBOUNCE_N) {
            stable[i] = raw;
            diff[i] = 0;
        }
        det[i] = stable[i];
        if (det[i]) out.bits |= (uint8_t)(1U << (4U-i));   /* bits sau khi lọc */
    }

    /* Cả 5 mắt đều đen: một vạch line không phủ hết 5 mắt, nên đây là cảm biến
     * bị nâng khỏi tầm đo (xe chồm lên, module bị va cong) hoặc vết đen lớn.
     * Coi như còn line nhưng GIỮ vị trí lần trước, để xe tiếp tục rẽ theo hướng
     * cũ thay vì hiểu nhầm là "ở giữa line" rồi đi thẳng ra khỏi cua. SensorTask
     * dừng xe nếu tình trạng này kéo dài (LINE_ALL_BLACK_STOP_MS). */
    if (out.bits == AGV_LINE_USE_MASK) {                 /* mọi mắt đang dùng đều đen */
        out.valid = true;
        out.error = last_error;
        return out;
    }

    /* Lọc nhóm mắt: các mắt thấy đen liền nhau tạo thành một nhóm. Một vạch line
     * chỉ làm sáng MỘT nhóm, nên khi có nhiều nhóm tách rời (vd. S1 đặt cao báo
     * đen sai trong lúc line thật ở S4) chỉ lấy nhóm có tâm gần vị trí lần trước,
     * bỏ qua các nhóm còn lại thay vì cộng hết vào trung bình. */
    /* Mắt bị tắt được bỏ qua khi xét "liền nhau": bỏ S4 thì S3 và S5 coi như
     * cạnh nhau, line rộng phủ cả hai cho tâm +1 (mức trung gian). */
    uint8_t  idx[5];
    uint32_t nu = 0;
    for (uint32_t i = 0; i < 5; ++i)
        if (AGV_LINE_USE_MASK & (1U << (4U-i))) idx[nu++] = (uint8_t)i;
    bool  found = false;
    float best = 0.0f, best_dist = 0.0f;
    for (uint32_t k = 0; k < nu; ) {
        if (!det[idx[k]]) { ++k; continue; }
        int32_t sum = 0; uint32_t n = 0;
        while (k < nu && det[idx[k]]) { sum += weights[idx[k]]; ++n; ++k; }
        float center = (float)sum / (float)n;
        float dist = center - last_error;
        if (dist < 0.0f) dist = -dist;
        if (!found || dist < best_dist) { found = true; best = center; best_dist = dist; }
    }
    out.valid = found;
    out.error = found ? best : 0.0f;
    if (found) {
        if (best != last_error) prev_error = last_error;
        last_error = best;
        virt_on = false;
        return out;
    }

    /* Mắt ảo cho mắt bị tắt: line hẹp nằm đúng dưới mắt hỏng thì không mắt nào
     * thấy -> trước đây báo mất line, rồi line hiện ở mắt kế bên ngoài (vd. S5,
     * err +2) làm xe bẻ lái hết mức và lắc ngày càng mạnh. Nếu line vừa ở mắt kế
     * bên trong và đang dịch về phía mắt hỏng, hoặc vừa ở mắt kế bên ngoài (xe
     * đang bẻ về phía đó nên line dịch vào trong), coi như line nằm dưới mắt hỏng
     * trong tối đa LINE_DEAD_EYE_HOLD_MS; quá thời gian mới báo mất line. */
    for (uint32_t i = 0; i < 5; ++i) {
        if (AGV_LINE_USE_MASK & (1U << (4U-i))) continue;            /* mắt còn dùng */
        float w = (float)weights[i];
        float inner = (w > 0.0f) ? w - 1.0f : w + 1.0f;               /* mắt kế, phía giữa */
        float outer = (w > 0.0f) ? w + 1.0f : w - 1.0f;               /* mắt kế, phía mép */
        bool toward = (w > 0.0f) ? (prev_error < last_error) : (prev_error > last_error);
        bool near_inner = (last_error == inner) && toward;
        bool near_outer = (w > 0.0f) ? (last_error > inner && last_error <= outer)
                                     : (last_error < inner && last_error >= outer);
        if (!(near_inner || near_outer)) continue;
        uint32_t now = HAL_GetTick();
        if (!virt_on) { virt_on = true; virt_since = now; }
        if (now - virt_since < LINE_DEAD_EYE_HOLD_MS) {
            out.valid = true;
            out.error = w;          /* last_error giữ nguyên: hết giờ thì tìm line theo nó */
        }
        break;
    }
    /* 00000 = lost line; 11111 may be intersection - application interprets. */
    return out;
}
