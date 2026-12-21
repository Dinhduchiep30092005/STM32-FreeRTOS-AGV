# Các lượt chạy sàn tốt nhất

Log telemetry (giây tính từ lúc script kết nối; `M1` gửi ở khoảng 2–5 s) của các lượt
bám line tốt nhất, kèm firmware để nạp lại đúng cấu hình. Cột:
`t,tick,mode,bits,err10,rpmL,rpmR,pwmL,pwmR,cm` (giải thích ở `SESSION_HANDOFF.md`, mục 4).
Video gốc nằm trên máy người dùng (tên IMG_xxxx).

| Hạng | Lượt | Firmware (tag) | Quãng đi trong 30 s | Mất line | err = 0 | err = ±2 | Mất line > 0,3 s |
|---|---|---|---|---|---|---|---|
| 1 | IMG_9770, 23/12 | `run-hang1-IMG9770` (`1b547f0`) | gần trọn vòng, gần về chỗ xuất phát | **11%** | 24% | 32% | **3 lần** |
| 2 | IMG_9766, 22/12 | `run-hang2-IMG9766` (`0b5ea56`) | gần trọn vòng | 15% | 23% | **24%** | 5 lần |

Cả hai cùng tham số: `KP1 15`, `KD1 3`, `KP2 0.5`, `KI2 2`, `FFG 1.75`, `FFML/FFMR 130`,
`VB 50`, `SV 70`, `SPN 3000`, S4 tắt (`AGV_LINE_USE_MASK 0x1D`) và dùng mắt ảo.

- **Hạng 1** mất line ít hơn và đi xa hơn một chút, nhưng bẻ lái hết mức (err ±2) nhiều hơn.
- **Hạng 2** lượn êm hơn (ít err ±2 hơn) nhưng mất line nhiều hơn.
- Firmware khác nhau duy nhất ở pull-up nội cho PA0–PA4 và lệnh `RAW` (có ở hạng 1).
  Lượt hạng 2 thật ra chạy `a95c817` và gửi tham số qua Bluetooth; `0b5ea56` là cùng cấu hình
  đó ghi sẵn thành mặc định.
- Cùng firmware hạng 1 có một lượt chỉ bám được 11 s: kết quả dao động giữa các lượt.

Nạp lại một cấu hình:

```bash
git checkout run-hang1-IMG9770   # hoặc run-hang2-IMG9766
cmake --build build/Debug        # rồi nạp như SESSION_HANDOFF.md, mục 5
git checkout main
```
