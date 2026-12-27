# Bàn giao phiên làm việc: xe AGV dò line (cập nhật 21/12/2026, lần 2)

File này ghi lại trạng thái xe sau buổi chạy thử dài ngày 20–21/12/2026, để phiên sau làm tiếp mà không phải dò lại từ đầu. Đọc hết mục 1 và 6 trước khi làm gì.

## 1. Tình trạng hiện tại (tóm tắt)

- **27/12/2026 (mới nhất, thay cho các ghi chú cũ bên dưới về S4 và HC-SR04):**
  - **Đã thay module line 5 mắt.** `RAW` khi kéo ngang line: line qua đủ S5 → S1 và ngược lại, rời line thì `00000`. `AGV_LINE_USE_MASK` đặt lại `0x1F`. **Đã nạp `e65f129` và chạy sàn 2 lượt 25 s với tham số mặc định:** lượt 1 mất line 52/256 mẫu; lượt 2 mất 42/247 (dài nhất 3 mẫu, log `tools/runs/2026-12-27_5mat_KP1-15.csv`). S4 không kẹt đen ở cả hai lượt. Mắt S4 cũ từng qua phép kéo ngang mà vẫn báo đen sai khi chạy, nên phải xem lại S4 trong lượt sàn. Đủ 5 mắt thì KP1 15 có thể rẽ quá nhẹ ở góc gắt: thử 20–22.
  - **Encoder phải từng đọc 0 rpm khoảng 2 s ở lượt 1** (PWM phải lên 485, xe quẹo gắt sang trái, video IMG_9846). Kê bánh `MT 200/300` thì hai encoder đếm đều; lượt 2 không lặp lại → nghi lỏng dây PB7 chập chờn, chưa tìm ra chỗ.
  - **Còn lại: xe lắc.** Khi line ở S5, bánh phải dừng, rồi ở PWM khoảng 180 mất vài phần mười giây mới lăn lại.
  - **Tự dừng khi có vật cản đã chạy đúng trên sàn (1 lượt):** `M1` chạy 28,7 s, mất line 38/288 mẫu, vào STOP khi vật gần hơn 15 cm, đứng hẳn cách vật 10 cm (log `tools/runs/2026-12-27_vatcan_KP1-15.csv`). Chưa thử tự chạy tiếp khi bỏ vật ra. Lúc STOP số đo đứng yên ở 10 cm dù servo phải quét 45–135° → cần nhìn xem servo có quay không.
  - **`M2` chạy sàn lần đầu (`KPD 3` tạm) chưa theo được vật:** ở 15–20 cm chỉ bánh trái được cấp PWM → FC-51 phải (PB1) báo có vật suốt, xe quay phải; bánh trái lên 163 rpm khi mất vật. Đã thêm (**đã nạp `6fa9c85`, 27/12**): `FOLLOW_MAX_CM 60`, `FOLLOW_V_MAX 60` rpm, lệnh `FC` đọc hai FC-51. Việc tiếp theo: dùng `FC` chỉnh biến trở FC-51 phải, rồi mới chạy lại `M2`.
  - **`M2` lượt 2 (27/12, `6fa9c85`, `KPD 3`):** hai FC-51 đọc 0, xe tiến được khoảng 1 s rồi đứng yên khi vật > 60 cm. **Encoder trái đọc 0 rpm cả lượt dù PWM tới 297** → chưa kiểm tra (dây PB6 / động cơ trái). FC-51 chỉ nhận vật rất gần, biến trở khó chỉnh.
  - **Người dùng muốn `M2` chạy khi vật cách 7–15 cm, `M1` giữ nguyên:** `FOLLOW_STOP_CM 7` (thay mốc 15/20 cm cũ), vẫn đi tới tối đa `FOLLOW_MAX_CM 60`; `OBSTACLE_CM_FOLLOW 5`, nhả khi > 7 cm. **Đã nạp `49c688f` (27/12).**
  - **`M2` lượt 3 (`49c688f`, `KPD 5` tạm) theo được vật khoảng 19 s:** tiến khi vật từ 7 cm, đứng khi gần hơn, bám vật lùi ra khoảng 30 cm, cả hai FC-51 đều có lúc ra lệnh rẽ đúng bên. Có lần trôi tới cách vật 2 cm. Log `tools/runs/2026-12-27_M2_KPD5.csv`.
  - **Bánh trái chậm dần rồi về 0 rpm cuối lượt 3 dù PWM khoảng 300**, bánh phải lên 80–97 rpm. Kê bánh `MT 200/300` ngay trước đó thì hai bên bằng nhau → chỉ lộ ra khi xe chạm sàn; chưa rõ bánh đứng thật (dây động cơ, kẹt) hay encoder PB6 mất xung.
  - **Đã thay HC-SR04, con mới có phản hồi** (`SON`: rise = fall, st = 3). Vật đặt khoảng 20 cm: trung vị 22 cm, có lúc nhảy 12–64 cm (chưa rõ do vật di chuyển hay nhiễu).
  - **OLED 1.3" mới:** cắm vào thì màn đen và đèn các cảm biến khác tắt → nguồn bị kéo sập (nghi ngược VCC/GND hoặc module chập). Chưa cắm lại; phải đo thông mạch VCC–GND trước.
- **Firmware đang nạp trong chip:** commit `9f6a623` (bỏ qua mắt S4). Các commit sau đó trên `main` chỉ có file này.
- **Xe dò line được:** đoạn thẳng bám êm, đoạn cong thoải đi được, tới góc gần vuông thì rẽ đúng chiều nhưng xoay chậm.
- **Lượt chạy cuối cùng bị dừng vì pin yếu:** bánh quay chậm dần, rồi trên sàn không quay nổi ở PWM 284, Bluetooth mất kết nối mỗi khi động cơ khởi động (sụt áp). Kê lên thì `MT 400 400` vẫn quay được cả hai bánh. **Việc đầu tiên khi làm tiếp: sạc đầy pin.**
- **Đề xuất đang chờ người dùng đồng ý:** nới `LINE_SPIN_STOP_MS` từ 1500 lên 3000 ms, vì ở góc vuông xe (pin yếu) xoay chưa xong đã bị cơ chế chống xoay dừng.
- **Cập nhật mới nhất:** người dùng đã **mua FC-03 mới**, lắp vào bánh phải, và **nối lại đúng bên: bánh trái → PB6, bánh phải → PB7**. Pin đã sạc. Thử `MT` khi kê bánh (không cần nạp lại, firmware vẫn `9f6a623`):

  | PWM | rpmL (PB6, trái) | rpmR (PB7, phải) |
  |---|---|---|
  | 300 | 276 | 276 |
  | 500 | 486 | 524 |

  Hai encoder đều đếm đúng, đúng cột. rpm vẫn nhảy bậc 30 (đếm xung trong 100 ms).
- **Nạp và cấp nguồn:** nạp bằng ST-LINK khi **tắt pin**; nạp xong **rút ST-LINK rồi mới bật pin** (ST-LINK không kéo nổi nguồn khi cắm đủ cảm biến). Khi chỉ có ST-LINK, module BLE và HC-SR04 (5 V từ LM2596) không có điện nên quét BLE không thấy xe.
- **Encoder trái đếm gấp đôi (phát hiện 21/12 bằng lệnh `ENC`):** FC-03 trái sinh thêm một cạnh lên ở 1/3 mỗi khe (khoảng cách xen kẽ 9,5 / 19,5 ms khi bánh phải đều 28 ms). Mọi số rpm đo trước đây (276 rpm ở PWM 300, 500 rpm ở PWM 500, `FFG 1.4`) đều gấp đôi tốc độ thật; thật ra PWM 250 ≈ 105 rpm khi kê. **Cách lọc hiện tại (22/12, `4539964`): theo độ rộng mức cao** — PB6/PB7 ngắt cả hai cạnh, cạnh lên chỉ được tính khi mức cao sau nó ≥ `ENC_MIN_HIGH_US` (1 ms). Đo được: mức cao thật 7,5/6,4 ms ở PWM 300 và 4,2/3,5 ms ở PWM 500 (trái/phải), hai bánh đếm bằng nhau. **Đã bỏ** cách lọc theo chu kỳ trước (`ENC_MIN_GAP_FRAC`): nó kẹt khi bánh tăng tốc từ đứng yên (bánh phải đọc 0 rpm ở PWM 600–750 → xe quẹo trái khỏi line ngay khi xuất phát, lượt sàn 22/12 lúc 00:13).
- **HC-SR04 (lệnh `SON`, 21/12):** mỗi lần phát Trig chỉ thấy một gai ngắn trên Echo (đếm cạnh xuống tăng 1, cạnh lên không tăng), không có xung Echo thật. Module chết hoặc Echo không lên đủ mức (kiểm tra 5 V tại chân module, mạch chia áp 1 kΩ nối Echo, 2 kΩ xuống GND). Dự án đo khoảng cách cũ (`Kỹ thuật đo lường/STM32 project`) nối Echo thẳng vào PA8, `GPIO_NOPULL`, nguồn 5 V.
- **22/12: encoder phải (PB7) đếm sót xung khi quay nhanh** do dây lỏng; người dùng đã sửa dây. Đã kiểm tra bằng `MT 300 0`: kênh A = PB6 = bánh trái (đúng tài liệu). Sau khi sửa, `MT 450 450` cho 219/223 rpm, xung đều 13–14 ms ở cả hai bánh. Encoder phải cũng có xung giả, bộ lọc loại được.
- **22/12, chạy kín khi kê bánh (sau khi ổn định):** `MV 60 60` → 60 ± 1 / 60 ± 1; `MV 30 100` → 30 ± 1 / 100 ± 3; `MV 120 120` → 120 ± 2 / 120 ± 3; `MV 200 200` → 201 ± 5 / 201 ± 4. PWM cần khi kê ≈ 45 + 1,75 × rpm → mặc định mới `FFG 1.75`, `FFML/FFMR 100`. Với bộ lọc độ rộng xung: `MV 50 50` → 50 ± 1 / 50 ± 1 (PWM 127/134), `MV 20 80` → 19 ± 2 / 80 ± 2, `MV 120 120` → 120 ± 2 / 120 ± 3; khi kê bánh lúc khởi động vọt lên khoảng 1,5 lần rồi về đúng trong khoảng 0,6 s. Người dùng muốn chạy chậm: mặc định `VB 50`, `SV 70` (rpm thật). KP1 55 chỉnh khi rpm còn gấp đôi nên giờ bẻ lái quá mạnh so với tốc độ tiến; lượt sàn tới thử KP1 25, KD1 4.
- **22/12: module Bluetooth mất nguồn** (đèn tắt) do dây VCC/GND tuột khỏi hàng 5 V; người dùng cắm lại thì chạy. Dây breadboard dễ tuột khi cắm rút ST-LINK hoặc khi bánh quay nhanh.
- **22/12 tối: lượt chạy sàn tốt nhất tới giờ (đi gần hết vòng đường trong 30 s, video IMG_9765).** Hai việc làm nên khác biệt:
  1. **Hạ thanh cảm biến line xuống sát sàn hơn** (người dùng chỉnh, kèm siết lại bánh phải đang hơi nghiêng). Trước đó S4 và S5 báo đen sai (S5 đen khoảng 85% thời gian khi xe xoay, S4 còn đen 3,7 s sau khi line đã sang S1/S2): mắt cao quá thì báo đen sai. Sau khi hạ, S5 chỉ đen khi thật sự thấy line. **S4 có thể cũng hết lỗi vì cùng nguyên nhân: nên thử bật lại (`AGV_LINE_USE_MASK 0x1F`) và kiểm tra bằng cách kéo xe ngang qua line.**
  2. **Để PWM tính trước làm chính, PI chỉ bù chậm:** `KP2 0.5`, `KI2 2` (gửi qua Bluetooth, chưa phải mặc định). Lý do: encoder 20 khe ở 50 rpm chỉ có xung mỗi 60 ms (bánh trong 10 rpm: 300 ms), vòng PI mạnh phản ứng trễ làm xe xoay quá đà. Kèm `KP1 30`, `KD1 5`, `VB 50`.
  - Còn lại: xe lắc qua lại quanh line (112/302 mẫu không mắt nào thấy line). Ở err ±1 bánh trong được đặt khoảng 9 rpm → PWM khoảng 115, trên sàn không đủ để lăn → xe xoay tại chỗ thay vì rẽ vòng cung. Lượt tới định thử `KP1 15`, `KD1 3`, `FFML/FFMR 130`.
  - Đã thêm: phanh khi PWM = 0 lúc đang chạy (`tb6612.c`), khởi động mềm khi chạy kín tăng dần tốc độ đặt, `LINE_SPIN_STOP_MS 3000` + lệnh `SPN`, mắt ảo cho mắt bị tắt (`LINE_DEAD_EYE_HOLD_MS 300`). Chống xoay mãi vẫn bị một mẫu err nhỏ hơn 2 làm đếm lại từ đầu (xem lượt 12–34 s ở `floor_010221`).
  - Đã kiểm tra: `MV 50 50` trên sàn đi thẳng theo line 50 cm, hai bánh khoảng 2,8 vòng mỗi bánh → phần cơ khí và encoder ổn khi đi thẳng.
- **Hai lượt tốt nhất đã lưu** (log + cách nạp lại ở `tools/runs/README.md`): hạng 1 IMG_9770 (tag `run-hang1-IMG9770` = `1b547f0`, mất line 11%), hạng 2 IMG_9766 (tag `run-hang2-IMG9766` = `0b5ea56`, mất line 15% nhưng ít bẻ lái hết mức hơn). Cùng tham số; khác nhau chỉ ở pull-up nội cho chân line và lệnh `RAW`.
- **23/12 sáng sớm: `1b547f0` trong chip = cấu hình nên dùng.** Bản dự phòng + pull-up nội cho PA0–PA4 (dây line tuột thì đọc trắng) + lệnh `RAW`. Lượt sàn IMG_9770: bám line trọn 30 s, đi gần trọn vòng, mất line 32/301 mẫu (lượt tốt nhất trước: 45/303). Cùng cấu hình có một lượt chỉ được 11 s → kết quả dao động giữa các lượt (vị trí xuất phát, góc gắt rơi vào chỗ S4).
- **S4 hỏng ở module:** `RAW` trên sàn trống: `00010` liên tục 20 s. Với pull-up nội, dây tuột phải đọc trắng → module đang kéo PA3 xuống thật → đèn phát hồng ngoại S4 hỏng hoặc mối hàn nứt (soi bằng camera điện thoại để kiểm tra). **Việc đáng làm nhất tiếp theo: thay mắt S4 hoặc cả module**, rồi đặt `AGV_LINE_USE_MASK 0x1F` và chỉnh lại KP1 (với đủ 5 mắt, KP1 15 rẽ quá nhẹ ở góc gắt; thử 20–22).
- **22/12 khuya, kết luận về S4: tắt (`0x1D`) trên `main`, giống bản dự phòng.** Thử S4 bật với `KP1 22`: từ 18 s đến 32 s S4 báo đen liên tục khi xe chạy vòng sang phải, có cả mẫu S1+S4 cùng đen → S4 vẫn báo đen sai tuỳ chỗ trên sàn dù đã hạ thanh cảm biến và qua được phép kéo ngang. Muốn dùng S4 thì phải thay mắt S4 (hoặc cả module).
- **BẢN DỰ PHÒNG ĐÃ CHẠY TỐT (người dùng yêu cầu lưu, 22/12):** tag `fallback-s4-off-2026-12-22` (nhánh `fallback-s4-off`, commit `0b5ea56`) = bộ mặc định hiện tại nhưng **tắt S4** (`AGV_LINE_USE_MASK 0x1D`, mắt ảo thay). Đây là cấu hình của lượt đi gần trọn vòng (IMG_9766): `KP1 15`, `KD1 3`, `KP2 0.5`, `KI2 2`, `FFML/FFMR 130`, `FFG 1.75`, `VB 50`, `SV 70`, `SPN 3000`. Nếu thử S4 không ổn: `git checkout fallback-s4-off-2026-12-22`, build, nạp (hoặc trên `main` chỉ đổi mask về `0x1D`).
- **Thử S4 bật (22/12, `8ae1838`):** bám mượt hơn (err qua đủ nấc +0,5/+1/+1,5) nhưng ở góc gắt sang phải xe rẽ không kịp: line nằm ở S4 (err +1) lâu, KP1 15 rẽ quá nhẹ; khi tắt S4 thì err nhảy lên +2 sớm nên rẽ gắt hơn. Đang thử `KP1 22` qua Bluetooth.
- **22/12 khuya: `8ae1838` đang trong chip.** Mặc định mới lấy từ lượt sàn tốt nhất (IMG_9766, đi gần trọn vòng): `KP1 15`, `KD1 3`, `KP2 0.5`, `KI2 2`, `FFML/FFMR 130`, `FFG 1.75`, `VB 50`, `SV 70`, `SPN 3000`. **S4 bật lại (`0x1F`) và đã kiểm tra**: kéo xe ngang qua line hai chiều, line đi qua đủ S5 → S1 rồi S1 → S5, S4 không còn đen kéo dài. Việc tiếp theo: chạy `M1` trên sàn với đủ 5 mắt, so số mẫu mất line với lượt KP1 15 (45/303).
- **Đã viết xong chạy kín (người dùng đồng ý 21/12):** đo rpm theo chu kỳ giữa hai xung (TIM2 µs), `CTRL_OPEN_LOOP 0`, PI cộng thêm vào PWM tính trước, lệnh `MV l r` để chỉnh `KP2`/`KI2` khi kê bánh. Mặc định `KP2 1.5`, `KI2 8`. Xem mục 6, việc 1.

## 2. Phần cứng: những gì đã biết

| Bộ phận | Tình trạng |
|---|---|
| MCU | Blue Pill clone, Device ID `0x414` (AIR32F103?), đã có 3 sửa cho clone (xem `rtos/docs/01_cau_hinh_cubemx.md`, phụ lục) |
| Nguồn | Pin 2 cell 18650 → LM2596 5V → AMS1117 3,3V. Tụ 2 × 220 µF ở VM của TB6612, 220 µF ở HC-05 |
| Bluetooth | Module BLE (bán dưới tên HC-05), địa chỉ `99:0B:4B:6C:F8:12`, UART 38400. Windows không tạo cổng COM, dùng `bleak`. Đã xoá HC-05 khỏi danh sách thiết bị Windows (nếu ghép nối, Windows giữ kết nối và module ngừng phát sóng) |
| TB6612 | **Kênh B hỏng chiều BIN2** (BIN2 = HIGH thì bánh đứng). Đang lái kênh B bằng BIN1 (`MOTOR_R_INVERT 0`) và đã **đổi chỗ hai dây động cơ ở B01/B02**. Kênh A dùng `MOTOR_L_INVERT 1`. Thay TB6612 mới thì phải xem lại hai cờ này và dây B01/B02 |
| Động cơ | Kênh A = bánh trái, kênh B = bánh phải (nhìn từ sau xe). Dây bánh trái từng đứt (đã hàn lại); dây chập chờn từng làm các lần chỉnh PWM nền bị sai |
| Encoder FC-03 | **Đủ 2 con, đã nối đúng: trái → PB6 (`rpmL`), phải → PB7 (`rpmR`)**, kiểm tra bằng `MT` ngày 21/12. Đĩa 20 khe (`ENC_CPWR 20`). PB6/PB7 có pull-up trong chip |
| Cảm biến line 5 mắt | Không có biến trở. Mức logic: **LOW = thấy line** (`AGV_LINE_ACTIVE GPIO_PIN_RESET`, đúng). Mắt cách sàn nên khoảng 4–5 mm; quá cao thì báo đen sai, quá thấp thì line lọt khe giữa hai mắt. **Mắt S4 báo đen sai** (cả khi đứng yên trên sàn trống) → đang tắt S4 bằng `AGV_LINE_USE_MASK 0x1D`. Sửa/thay S4 xong thì đặt lại `0x1F` |
| HC-SR04 | Chưa đo được (`cm = -1`), từng bị nóng. Nghi cắm ngược VCC/GND hoặc đã hỏng. Chưa sửa → **xe không dừng khi gặp vật cản** |
| Bánh xoay sau | Nếu nằm ngang lúc xuất phát thì đẩy xe lệch. Trước mỗi lượt: đẩy tay xe về trước ~5 cm |
| Line | Băng keo điện đen 2 lớp dán cạnh nhau (rộng ~3,5 cm) trên sàn gỗ. Góc gần vuông là chỗ khó nhất; nên bo cong bán kính ~20 cm |

**Bài học về môi trường:** mọi vật màu tối sát line (laptop, áo khoác, ống quần, chân ghế, dây sạc) đều bị cảm biến coi là line. Giữ cách line ≥ 30 cm.

## 3. Firmware: các tính năng đã thêm trong phiên

Tất cả nằm trên `main`. Hằng số chỉnh ở `Core/Inc/app_config.h` (trừ hai cái ghi chú khác).

| Tính năng | Chỗ | Ghi chú |
|---|---|---|
| Chạy kín / chạy hở | `CTRL_OPEN_LOOP 0` | Kín: PWM = (FFMx + FFG × rpm) × TRx + KP2 × e + I (I ≤ ±`SPD_I_MAX` 400 PWM, tính trong `speed_to_pwm`). Hở (1): bỏ phần PI |
| rpm theo chu kỳ xung | `ENC_PERIOD_AVG 2`, `ENC_STALL_MS 400` | `AGV_Encoder_GetRpmPeriod()` trong `agv_encoder.c`: TIM2 16 bit + HAL_GetTick để biết số lần tràn; bánh chậm lại thì rpm giới hạn theo thời gian từ xung cuối |
| Lệnh thử vòng tốc độ | `MV <rpm trái> <rpm phải>` | Chỉ khi IDLE, 0 … 400 rpm, tự dừng sau 3 s |
| Lọc xung rung encoder | `ENC_MIN_HIGH_US 1000` | EXTI hai cạnh; cạnh lên chỉ tính khi mức cao sau nó ≥ 1 ms |
| Chẩn đoán | `ENC`, `SON` | `ENC`: số xung, số xung rung bị loại (`short`), 8 chu kỳ gần nhất (`g`) và 4 độ rộng mức cao gần nhất (`w`), đơn vị ×100 µs. `SON`: mức chân Echo, số cạnh lên/xuống, trạng thái lần đo cuối |
| PWM nền riêng mỗi bánh | `DEF_FF_MIN_L/R` = 200/200 | Lệnh `FFML`, `FFMR` |
| Đảo chiều động cơ | `MOTOR_L_INVERT 1`, `MOTOR_R_INVERT 0` | Xem mục 2 (TB6612) |
| Xoá cờ vật cản khi M0/M1/M2 | `app_mode.c` | |
| Sai lệch line dạng số lẻ | `control_line_step(float err, bool valid, …)` | Bước 0,5, không làm tròn |
| Lọc nhóm mắt | `agv_line.c` | Nhiều nhóm tách rời → lấy nhóm gần vị trí lần trước |
| Tắt mắt hỏng | `AGV_LINE_USE_MASK` (trong `agv_sensor_board.h`) | `0x1D` = bỏ S4; mắt hai bên mắt bị tắt coi như liền nhau |
| Lọc chống dội mắt | `LINE_DEBOUNCE_N` (trong `agv_sensor_board.h`) | Đang = 1 (tắt) vì làm chậm phản ứng ở cua |
| Cả 5 mắt đen | `LINE_ALL_BLACK_STOP_MS 500` | Giữ hướng cũ; quá 0,5 s thì về IDLE |
| Giữ hướng khi line vừa mất | `LINE_LOST_HOLD_MS 200` | |
| Tìm line | `LINE_SEARCH_V 100` (lệnh `SV`), `LINE_SEARCH_FLIP_MS 1500`, `LINE_LOST_IDLE_MS 4000` | Xoay về phía line vừa mất; 1,5 s chưa thấy thì đổi phía; 4 s thì IDLE |
| Giảm tốc khi vào cua | `LINE_CURVE_SLOW_FRAC 0.6` | Lệch 2 mắt còn 40% tốc độ |
| Bánh trong cua tối thiểu | `LINE_INNER_MIN_FRAC 0.25` | Chỉ khi chỉ còn S1/S5 (err = ±2) mới cho bánh trong dừng |
| Chống xoay mãi | `LINE_SPIN_STOP_MS 1500` | err = ±2 liên tục quá mức này → IDLE. **Đề xuất nới lên 3000** |
| Khởi động mềm | `SOFT_START_MS 300` | |
| Lệnh thử động cơ | `MT <trái> <phải>` | Chỉ khi IDLE, tự dừng sau 3 s, tự xoá cờ ESTOP |

**Tham số mặc định hiện tại:** `VB 60`, `KP1 55`, `KD1 8`, `SV 100`, `FFG 1.4`, `FFML 200`, `FFMR 200`, `TRL 1`, `TRR 1`.

**Kết quả chỉnh tham số trên sàn (để khỏi thử lại):**
- `KP1 90` ở VB 80: bẻ lái hết mức ngay trên đường thẳng.
- `KP1 60, KD1 12, VB 55` (không có giảm tốc khi vào cua): qua được góc gắt nhưng lắc mạnh trên đoạn thẳng.
- `KP1 45, KD1 8, VB 65`: đoạn thẳng êm, góc gắt rẽ không kịp.
- Giảm tốc khi vào cua là cách giải quyết mâu thuẫn trên; `0.7` thì ôm cua quá đà ở đoạn cong nhẹ, `0.6` cân bằng hơn.
- `SV 140`: tìm line nhanh nhưng xoay lố qua line (đi ziczac); `60` quá chậm.

## 4. Lệnh Bluetooth hay dùng

`M1` dò line, `M0` về IDLE, `S` dừng khẩn, `GET` xem tham số, `MT l r` thử động cơ, và các lệnh chỉnh `VB KP1 KD1 FFML FFMR TRL TRR SV`. Bảng đầy đủ: `rtos/docs/05_giao_thuc_bluetooth.md`.

Plotter: `python tools/telemetry_plot.py --ble` (ô lệnh gõ được mọi lệnh trên; Space = dừng; log CSV ở `tools/logs/`).

Telemetry: `T,<tick>,<mode>,<bits>,<err×10>,<rpmL>,<rpmR>,<pwmL>,<pwmR>,<cm>`; `bits` bit 4 = S1 … bit 0 = S5; mode 0 IDLE, 1 LINE, 2 FOLLOW, 3 STOP. `rpmL` = bánh trái, `rpmR` = bánh phải.

## 5. Build và nạp

```bash
# build (Git Bash)
export PATH="/c/Users/OS/AppData/Local/stm32cube/bundles/gnu-tools-for-stm32/13.3.1+st.9/bin:$PATH:$(ls -d /c/Users/OS/AppData/Local/stm32cube/bundles/cmake/*/bin | head -1):$(ls -d /c/Users/OS/AppData/Local/stm32cube/bundles/ninja/*/bin | head -1)"
cmake --build build/Debug

# nạp (cần bật pin + ST-LINK nối SWDIO/SWCLK/GND)
"/c/Users/OS/.vscode/extensions/stmicroelectronics.stm32cube-ide-core-1.6.0-win32-x64/resources/binaries/win32/x86_64/cube.exe" programmer -c port=SWD mode=Normal -d build/Debug/AGV_Project.elf -v -rst
```

Lỗi nạp hay gặp: `No debug probe detected` (ST-LINK chưa cắm USB / USB lỏng), `DEV_CONNECT_ERR` hoặc `Unable to get core ID` (dây SWD lỏng, chưa bật pin), thiết bị "STM32 STLink" ở trạng thái Error trong Device Manager (rút ra cắm lại cổng khác).

Python: `C:\Users\OS\AppData\Local\Programs\Python\Python313\python.exe` (chạy script với `-I -X utf8`).

## 6. Việc tiếp theo (theo thứ tự)

1. **Chuyển sang chạy kín** (code đã xong, build sạch; việc còn lại: nạp, rồi kê bánh thử `MV 60 60`, `MV 120 120`, `MV 30 100`, xem `rpmL/rpmR` bám mục tiêu, lắc thì giảm `KP2`, chậm về đích thì tăng `KI2`; rồi `M1` trên sàn):
   - Đo tốc độ theo **chu kỳ giữa hai xung** bằng TIM2 (đếm µs, đã dùng cho sonar) thay vì đếm xung trong 100 ms (`SensorTask` trong `app_rtos.c`, `AGV_Encoder_*` trong `agv_encoder.c`; trong code có sẵn ghi chú chỗ thay bằng `AGV_Encoder_GetRpmPeriod`). Cần xử lý bánh đứng yên (quá thời gian không có xung → rpm = 0).
   - `CTRL_OPEN_LOOP 0`, giữ phần feedforward (FFM + FFG × rpm) làm điểm xuất phát cho PI để PI chỉ bù phần chênh (sửa `speed_to_pwm` trong `control.c`, hiện nhánh chạy kín chỉ gọi `pid_update`).
   - Kê bánh chỉnh `KP2`/`KI2` (mặc định 7,5 / 1,2) bằng `MT`-kiểu hoặc `M1` khi kê, rồi mới chạy line trên sàn.
   - Encoder một kênh không biết chiều quay: chỉ dùng cho tốc độ dương (xe không bao giờ cần lùi; kênh B cũng không lùi được).
2. Hỏi người dùng có đồng ý **nới `LINE_SPIN_STOP_MS` lên 3000** không (có chạy kín thì xe xoay ở góc đều hơn, có thể không cần).
3. **Sửa hoặc thay mắt S4** (kiểm tra mắt có cong/cao/bẩn không, hoặc dây S4 → PA3), rồi đặt lại `AGV_LINE_USE_MASK 0x1F`.
4. **Bo tròn các góc gần vuông** của đường chạy (bán kính ~20 cm) nếu xe vẫn khó qua góc.
5. **Sửa HC-SR04** (kiểm tra thứ tự VCC–Trig–Echo–GND, thay module nếu hỏng) để xe dừng khi gặp vật cản, rồi thử `M2`.
6. Khi có đủ 2 FC-03: chạy kín (`CTRL_OPEN_LOOP 0`), cân lại `KP2/KI2`, cân nhắc đo tốc độ theo chu kỳ xung thay vì đếm xung (đếm xung trong 100 ms chỉ phân giải 30 rpm).
7. Khi thay TB6612: đặt lại `MOTOR_R_INVERT`, kiểm tra dây B01/B02.

## 7. Cách làm việc với người dùng

- Trả lời bằng tiếng Việt.
- Xong mỗi phần thì commit và push luôn, không cần hỏi.
- Người dùng gửi video sau mỗi lượt chạy; trích khung hình bằng OpenCV (`cv2`, đã cài) để xem. Đối chiếu video với log telemetry trước khi kết luận, vì nhiều lần log một mình đã dẫn tới kết luận sai.
- Trước khi gửi `M1`, kiểm tra cảm biến thấy line ở giữa; luôn gửi `S` ở cuối lượt.
