# AGV Mảng 1 — Driver cảm biến STM32F103C8T6 sử dụng HAL
5 cảm biến dò line số; 2 encoder FC-03 một kênh; HC-SR04 đo xung Echo kết hợp servo SG90; 2 cảm biến hồng ngoại FC-51.

## 1. Sơ đồ chân

### 1.1. Chân của Mảng 1 (cảm biến)

| Tín hiệu | Chân | Cấu hình CubeMX | Điện áp cấp cho module |
|---|---|---|---|
| Dò line TCRT 5 mắt, tín hiệu số | PA0 (S1, trái nhất), PA1 (S2), PA2 (S3), PA3 (S4), PA4 (S5, phải nhất); số S1–S5 theo chữ in trên module | GPIO Input (chọn pull-up/pull-down sau khi kiểm tra đầu ra module) | **3,3 V** (PA0–PA4 không chịu được 5 V) |
| Encoder FC-03 trái/phải | PB6, PB7 | GPIO_EXTI6, EXTI7, cạnh lên (Rising edge); bật ngắt EXTI9_5 | 3,3 V hoặc 5 V (PB6, PB7 chịu được 5 V) |
| FC-51 trái/phải | PB0, PB1 | GPIO Input | **3,3 V** (PB0, PB1 không chịu được 5 V) |
| HC-SR04 TRIG | PB9 | GPIO Output Push-Pull; mặc định mức thấp | 5 V |
| HC-SR04 ECHO | PB8 | GPIO_EXTI8, cả hai cạnh; bật ngắt EXTI9_5 | 5 V. **Bắt buộc giữ mạch chia áp 5 V → 3,3 V** vì PB8 bật Pull-down nội (xem mục 1.3), không nối thẳng |
| Tín hiệu servo SG90 | PA8 | TIM1_CH1, PWM Generation CH1 | 5 V từ LM2596 |
| Timer đo thời gian micro giây | TIM2 | Internal Clock; bộ đếm 1 MHz, ARR = 65535, không xuất chân | – |
| Bộ định thời PWM servo | TIM1 | Bộ đếm 1 MHz, ARR = 19999; CCR1 từ 1000–2000 tick (xung khoảng 1–2 ms, tần số 50 Hz) | – |

### 1.2. Sơ đồ chân toàn xe (đã thống nhất với Mảng 2 và Mảng 3)

Giữ nguyên toàn bộ chân của Mảng 1. Các khối còn lại xếp vào chân trống. **OLED chuyển sang I2C2 (PB10, PB11)** vì I2C1 mặc định dùng PB6/PB7, trùng với encoder.

| Chân | Nối với | Chế độ CubeMX | Mảng |
|---|---|---|---|
| PA0–PA4 | Dò line S1…S5 | GPIO Input | 1 |
| PA5 | Dự phòng | – | |
| PA6 | PWMA (TB6612) | TIM3_CH1, PWM 18 kHz | 2 |
| PA7 | PWMB (TB6612) | TIM3_CH2, PWM 18 kHz | 2 |
| PA8 | Servo SG90 | TIM1_CH1, PWM 50 Hz | 1 |
| PA9 | RXD của HC-05 | USART1_TX | 3 |
| PA10 | TXD của HC-05 | USART1_RX | 3 |
| PA11 | LED xanh (qua 220 Ω) | GPIO Output | 3 |
| PA12 | LED đỏ (qua 220 Ω) | GPIO Output | 3 |
| PA13, PA14 | ST-Link (SWDIO, SWCLK) | SYS → Debug = Serial Wire | – |
| PA15 | Còi (qua 1 kΩ → transistor S8050) | GPIO Output | 3 |
| PB0, PB1 | FC-51 trái, phải | GPIO Input | 1 |
| PB3, PB4 | Chân đo thời gian (debug) | GPIO Output | 3 |
| PB5 | STBY (TB6612) | GPIO Output, mặc định Low | 2 |
| PB6, PB7 | Encoder trái, phải | GPIO_EXTI6, EXTI7 | 1 |
| PB8 | Echo HC-SR04 | GPIO_EXTI8, cả hai cạnh | 1 |
| PB9 | Trig HC-SR04 | GPIO Output | 1 |
| PB10 | OLED SCL | **I2C2_SCL** | 3 |
| PB11 | OLED SDA | **I2C2_SDA** | 3 |
| PB12, PB13 | AIN1, AIN2 (TB6612) | GPIO Output | 2 |
| PB14, PB15 | BIN1, BIN2 (TB6612) | GPIO Output | 2 |
| PC13 | LED có sẵn trên board | GPIO Output | 3 |

Phân chia timer:

| Timer | Dùng cho |
|---|---|
| TIM1 | PWM servo 50 Hz (PA8) |
| TIM2 | Đếm µs tự do, đo Echo và encoder (không xuất chân) |
| TIM3 | PWM động cơ 18 kHz (PA6, PA7; PSC = 3, ARR = 999, khớp MAX_PWM = 1000 của Mảng 2) |
| TIM4 | **Timebase của HAL** (SYS → Timebase Source = TIM4), vì FreeRTOS dùng SysTick |

Lưu ý: PA11, PA12 là chân USB, không bật USB trong CubeMX. PA15, PB3, PB4 chỉ dùng được khi chọn Debug = Serial Wire.

### 1.3. Đấu dây đầy đủ (nguồn, động cơ, mạch phụ)

Mục 1.2 cho biết chân tín hiệu của STM32. Mục này bổ sung phần nguồn, động cơ và các mạch phụ. Ô `___` là thông số nhóm điền theo linh kiện thực tế.

**Nguồn.** Một khay 4 viên 18650, ghép 2 nối tiếp × 2 song song (2S2P): 7,4 V danh định, đầy 8,4 V.

> **Đo trước khi nối:** lắp đủ 4 pin, đo hai dây ra của khay. Kết quả phải trong khoảng 6–8,4 V. Nhiều khay 4 viên bán sẵn nối tiếp cả 4 viên: nếu đo ra 12–16,8 V thì **không được nối vào VM**, vì TB6612 chỉ chạy tới 13,5 V (tối đa tuyệt đối 15 V).

| Từ | Đến | Ghi chú |
|---|---|---|
| Khay pin (+) | Công tắc | |
| Công tắc | LM2596 IN+ và TB6612 VM | 2 tụ hóa 220 µF 50 V mắc song song (C1, C4) giữa VM và GND, đặt sát TB6612. Thiếu tụ: động cơ khởi động làm sụt nguồn, module BLE rớt kết nối |
| Khay pin (−) | LM2596 IN− và GND chung | |
| LM2596 OUT+ | Chân 5V Blue Pill, servo, HC-SR04, HC-05, còi (+), **AMS1117 VIN** | Chỉnh đúng 5,0 V **trước khi** nối tải |
| LM2596 OUT− | GND chung | |
| AMS1117-3.3 OUT | Dò line, FC-51, encoder FC-03, OLED VCC, TB6612 VCC | Đường 3,3 V riêng cho module. Dò line và FC-51 nối vào chân không chịu được 5 V nên **bắt buộc 3,3 V** |
| AMS1117-3.3 GND | GND chung | |
| Chân 3.3 Blue Pill | **Không nối ra module nào** | Chỉ nuôi chip STM32. Không nối chung với AMS1117 OUT (hai IC ổn áp không chạy song song) |

![Sơ đồ nguồn](AGV_So_do_nguon.png)

*Nguồn ảnh: [`AGV_So_do_nguon.html`](AGV_So_do_nguon.html); lệnh xuất lại ảnh ghi ở đầu file.*

**Vì sao cần AMS1117.** IC ổn áp 3,3 V trên Blue Pill (thường mã `662K`) chỉ cho khoảng 150–200 mA. Tổng tải 3,3 V của xe khoảng 150–200 mA, chưa kể chip:

| Tải 3,3 V | Dòng ước tính |
|---|---|
| Dò line 5 mắt (5 LED hồng ngoại + 5 LED báo) | 60–100 mA |
| FC-51 × 2 | khoảng 40 mA |
| Encoder FC-03 × 2 | khoảng 30 mA |
| OLED 1.3" | 15–30 mA |
| TB6612 VCC | khoảng 2 mA |

Nối hết vào chân 3.3 của Blue Pill thì IC quá tải: điện áp sụt, đèn PWR và đèn PC13 tắt, sensor không sáng. Lúc nạp code mọi thứ vẫn sáng vì khi đó 3,3 V lấy từ ST-Link (IC ổn áp khỏe hơn) chứ không qua IC của Blue Pill, nên lỗi này chỉ lộ ra khi chạy bằng pin.

Dùng **AMS1117-3.3** (tối đa 800 mA), dạng module Mini có sẵn chân hoặc chip trần. Không mua nhầm loại 5.0 hay ADJ: cấp 5 V vào dò line sẽ hỏng chân PA0–PA4. Ở cả hai dạng, chân OUT đều nằm giữa; đừng cắm lẫn với VIN.

**Lắp chip AMS1117-3.3 trần (vỏ SOT-223).** Chip trần không có tụ, phải tự lắp thêm hai tụ.

Chân chip (mặt có chữ hướng về phía mình, chân chĩa xuống):

```
        ┌──────────────┐
        │     TAB      │  ← miếng tản nhiệt = VOUT
        ├──────────────┤
        │  AMS1117-3.3 │
        └──┬────┬────┬─┘
           1    2    3
          GND  VOUT  VIN
```

Chân giữa và miếng tản nhiệt đều là VOUT: không để miếng tản nhiệt chạm dây hay chân khác.

```
5V (LM2596 OUT+) ──┬──── chân 3 VIN
                   │
                (+)[10 µF]            chân 2 VOUT ──┬──── 3,3 V ra module
                (−)│                                │
GND ───────────────┴──── chân 1 GND ──────────── (+)[22 µF](−)
                                                    │
                                                   GND
```

| Linh kiện | Giá trị | Vị trí |
|---|---|---|
| AMS1117-3.3 | vỏ SOT-223 | Xem chữ in trên thân, phải có `3.3` |
| Tụ hóa ngõ vào | 10 µF, từ 16 V trở lên (50 V cũng được) | Giữa VIN và GND, càng sát chip càng tốt |
| Tụ hóa ngõ ra | **22 µF trở lên**, từ 16 V trở lên | Giữa VOUT và GND, sát chip. **Bắt buộc**: thiếu tụ này AMS1117 dễ dao động, điện áp ra không ổn định |
| Chân header 2,54 mm | 3 chân | Hàn vào 3 chân chip để cắm breadboard |

Các bước:

1. Kiểm tra chữ trên chip là `AMS1117-3.3`.
2. Hàn 3 chân header (hoặc 3 đoạn dây) vào 3 chân chip. Chân cách nhau 2,3 mm: tráng thiếc từng chân trước, rồi chấm dây vào hàn nhanh, không để thiếc nối hai chân với nhau.
3. Cắm chip lên breadboard, mỗi chân một hàng riêng.
4. Cắm hai tụ sát chip, **đúng cực**: chân dài là (+), phía có vạch trên thân là (−). Tụ 10 µF ở phía VIN, tụ 22 µF ở phía VOUT; không đổi chỗ hai tụ.
5. Chưa nối module nào, cấp 5 V rồi đo VOUT so với GND: phải ra **3,2–3,4 V**. Ra 5 V hoặc 0 V là hàn hoặc cắm nhầm chân: tắt nguồn, kiểm tra lại.
6. Đo đúng rồi mới nối đường 3,3 V sang các module như bảng nguồn ở trên.

Khi chạy, chip ấm khoảng 60 °C (hạ 5 V xuống 3,3 V ở khoảng 200 mA tỏa ra khoảng 0,35 W). Như vậy là bình thường, không cần tản nhiệt thêm.

Không tiện hàn linh kiện dán thì dùng **LD1117V33** (vỏ TO-220, chân cắm thẳng breadboard, thứ tự chân giống hệt: GND – OUT – IN, cũng cần hai tụ như trên), hoặc một module **LM2596** thứ hai chỉnh về 3,3 V (đo kỹ trước khi nối).

**Tạm thời khi chưa có AMS1117.** Giảm tải trên chân 3.3 của Blue Pill:

| Module | Tạm nối vào | Lý do |
|---|---|---|
| Encoder FC-03 | 5 V | PB6, PB7 chịu được 5 V |
| OLED 1.3" | 5 V | Module có IC ổn áp riêng; PB10, PB11 chịu được 5 V nên pull-up I2C 5 V vẫn an toàn. Kiểm tra trước: mặt sau module có con IC 3 chân (thường `662K`), và **thứ tự chân VCC/GND** in trên module (nhiều màn 1.3" xếp `VCC–GND–SCL–SDA`, ngược với màn 0.96") |
| Dò line, TB6612 VCC | Chân 3.3 Blue Pill | Bắt buộc 3,3 V |
| FC-51 × 2 | Rút ra khi chạy dò line (`M1`) | Chỉ chế độ FOLLOW (`M2`) mới dùng FC-51. Nếu cần chạy `M2` thì tạm rút dò line ra và cắm FC-51 vào |

Sau khi nối, đèn PWR trên Blue Pill phải sáng rõ như lúc cắm USB và đèn PC13 nháy nhanh. Đèn mờ hoặc tắt nghĩa là vẫn quá tải: rút bớt module.

**GND chung:** âm pin, LM2596, AMS1117, Blue Pill, TB6612 và mọi module phải nối với nhau.

**TB6612**

| Chân | Nối với | Ghi chú |
|---|---|---|
| VM | Sau công tắc | Điện áp định mức động cơ: ___ V, đối chiếu với 8,4 V khi pin đầy |
| VCC | 3,3 V từ AMS1117 (tạm thời: chân 3.3 Blue Pill) | Không cấp 5 V: ngưỡng mức cao là 0,7 × VCC, tín hiệu 3,3 V của STM32 sẽ không đủ |
| GND | GND chung | Nối đủ các chân GND của module |
| STBY, PWMA, PWMB, AIN1, AIN2, BIN1, BIN2 | Xem mục 1.2 | |
| AO1, AO2 | Động cơ **trái** | Kênh A trong `tb6612.c` |
| BO1, BO2 | Động cơ **phải** | Kênh B trong `tb6612.c` |

Bánh nào quay ngược chiều thì đổi hai dây của động cơ đó, không sửa code.

**Mạch phụ**

| Mạch | Cách nối | Giá trị |
|---|---|---|
| Chia áp Echo | Echo → R1 → PB8; PB8 → R2 → GND | R2 / (R1 + R2) ≈ 2/3. R1 = 1 kΩ, R2 = 2 kΩ (Echo 5 V → khoảng 3,3 V); R2 nên nhỏ hơn nhiều so với pull-down nội (khoảng 40 kΩ) |
| LED xanh, đỏ | PA11, PA12 → 220 Ω → anode LED; cathode → GND | Mức cao = sáng |
| Còi | PA15 → 1 kΩ → cực B S8050; E → GND; C → còi (−); còi (+) → 5 V (LM2596 OUT+) | Còi chủ động 5 V. Mức cao = kêu |
| ST-Link | Khi xe đang cấp nguồn, chỉ nối SWDIO, SWCLK, GND | Không nối thêm 3,3 V của ST-Link. ST-Link phải gánh cả tải 3,3 V của xe sẽ quá tải, và che mất lỗi nguồn (xem "Vì sao cần AMS1117") |

**HC-05 (Bluetooth)**

| Chân HC-05 | Nối với | Ghi chú |
|---|---|---|
| VCC | 5 V từ LM2596 | Module có đế ổn áp, chịu 3,6–6 V. Thêm tụ hóa 220 µF (C5) giữa VCC và GND, sát module: giữ nguồn khi động cơ khởi động |
| GND | GND chung | |
| TXD | PA10 (USART1_RX) | Mức 3,3 V, nối thẳng |
| RXD | PA9 (USART1_TX) | Mức 3,3 V, nối thẳng |
| EN / KEY | Để trống | Chỉ dùng khi vào chế độ lệnh AT |
| STATE | Để trống | |

TX của bên này nối RX của bên kia. Nối nhầm TX với TX thì sẽ không nhận được dữ liệu.

**Cấp nguồn lần đầu:** (1) đo điện áp khay; (2) chưa nối tải, chỉnh LM2596 ra 5,0 V; (3) nối AMS1117, chưa nối module, đo chân OUT phải khoảng 3,3 V (ra 5 V là nhầm loại); (4) đo thông mạch để chắc 5 V, 3,3 V và VM không chập GND; (5) kê xe lên rồi mới bật công tắc.

## 2. Cấu hình clock và Timer trong CubeMX

Sau `SystemClock_Config`, CubeMX xác định clock Timer dựa trên bộ chia APB. Trên STM32F1, clock Timer có thể bằng **2 lần PCLK** nếu prescaler APB khác 1. Kiểm tra `TIM1_CLK` và `TIM2_CLK` **Clock Configuration**.

Thiết lập:
- `PSC = (TIMx_CLK / 1000000) - 1` để mỗi lần đếm tương ứng 1 µs (yêu cầu phép chia nguyên).
- **TIM2:** `ARR = 65535`; khởi động Timer cơ sở trong `AGV_Sensors_Init`.
- **TIM1:** `ARR = 19999`; TIM1 CH1 dùng PWM mode 1, cực tính High; chân PA8 là Alternate-Function Push-Pull; bật đầu ra TIM1 theo mã do HAL tạo.
- **TIM4:** chọn làm timebase của HAL (SYS → Timebase Source = TIM4). FreeRTOS dùng SysTick, nên `HAL_GetTick()` lấy nhịp từ TIM4.
- **NVIC:** bật `EXTI9_5_IRQn`; trong `EXTI9_5_IRQHandler()` gọi `HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_6);`, tiếp theo PIN_7 và PIN_8 (CubeMX có thể tự tạo các lệnh này).
- **Mức ưu tiên NVIC:** `EXTI9_5` = **5**, USART1 = 6, TIM4 (timebase) = 15. Ngắt nào gọi API FreeRTOS phải có mức ưu tiên ≥ 5 (`configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY`).
- Trong toàn bộ firmware chỉ có **một** `HAL_GPIO_EXTI_Callback`, do **Mảng 3 (RTOS)** viết trong `app_rtos.c`. Callback này gọi `AGV_Sensors_OnEXTI(pin)` trước, sau đó khi Echo xuống mức thấp thì `xSemaphoreGiveFromISR(semEcho)` để đánh thức SonarTask. Các hàm driver của Mảng 1 vẫn **không gọi API RTOS**.

```c
void HAL_GPIO_EXTI_Callback(uint16_t pin)          /* duy nhất, trong app_rtos.c */
{
    AGV_Sensors_OnEXTI(pin);                        /* driver đếm encoder, đo Echo */
    if (pin == AGV_ECHO_PIN &&
        HAL_GPIO_ReadPin(AGV_ECHO_PORT, AGV_ECHO_PIN) == GPIO_PIN_RESET) {
        BaseType_t w = pdFALSE;
        xSemaphoreGiveFromISR(semEcho, &w);
        portYIELD_FROM_ISR(w);
    }
}
```

## 3. Quy ước dữ liệu đầu ra

### 3.1. `AGV_Line_Read()`

- Bit 4 = cảm biến trái S1; bit 0 = cảm biến phải S5.
- Sau chuẩn hóa bằng `AGV_LINE_ACTIVE`, giá trị **1** nghĩa là cảm biến phát hiện line.
- Sai số tính theo trung bình trọng số:

  `error = Σ(weight_i × hit_i) / Σ(hit_i)` với trọng số `−2, −1, 0, +1, +2`.

- **Quy ước dấu dùng chung cả nhóm:** `error < 0` là line nằm bên **trái** xe, `error > 0` là line nằm bên **phải** xe. Khi `error > 0`, xe phải rẽ phải nên bánh trái quay nhanh hơn: `v_target_L = V_base + u`, `v_target_R = V_base − u` (Mảng 2).

- Nếu không mắt nào phát hiện line: `valid = false`. Giá trị `error = 0` lúc này chỉ là **giá trị thay thế**, **KHÔNG được hiểu là xe đang ở giữa line**.
- Nếu cả 5 mắt đều phát hiện line, có thể xe đang ở một giao điểm; thuật toán quản lý chế độ của nhóm sẽ quyết định cách xử lý.

### 3.2. `AGV_Encoder_Sample()` — Encoder

- Trả về tổng số xung đếm được (`left_count/right_count`), số xung tăng thêm trong kỳ lấy mẫu và **độ lớn RPM không có dấu**.
- Cần hiệu chuẩn `counts_per_wheel_rev` bằng cách quay bánh xe thật, có xét tỉ số truyền và việc đếm theo cạnh xung.
- **FC-03 một kênh không thể tự xác định chiều quay!**
- Nếu lấy mẫu mỗi 10 ms, RPM có thể nhiễu ở tốc độ thấp. Có thể cân nhắc làm mượt trong cửa sổ 50–100 ms, nhưng vẫn giữ nhịp cập nhật Task 10 ms của nhóm.

### 3.3. `AGV_Sonar_Trigger()`, `AGV_Sonar_OnEXTI()`, `AGV_Sonar_Poll()` — Siêu âm

- `AGV_Sonar_Trigger()` phát xung TRIG 10 µs; không sử dụng delay chặn RTOS. Tần suất mục tiêu tối đa khoảng **mỗi 60 ms một lần**.
- `AGV_Sonar_OnEXTI()` đo hai thời điểm cạnh xung bằng TIM2 (bộ đếm quay vòng sau 65,536 ms).
- `AGV_Sonar_Poll()` coi khoảng độ rộng xung từ 100 đến 30000 µs là hợp lệ; tính `distance_cm ≈ pulse_us / 58`. Sau **35 ms** không nhận kết quả, phép đo được đánh dấu không hợp lệ do timeout.
- Không phát TRIG mới trước khi lần đo trước hoàn tất hoặc đã timeout.
- Chuỗi quét servo phải tự chờ servo ổn định sau khi quay (thường ít nhất 150–300 ms; cần đo thực tế). **Chu kỳ SonarTask 60 ms không có nghĩa là quét xong ba góc trong 60 ms.**
- Phép trừ xử lý Timer quay vòng giả định một xung Echo dài dưới 65,536 ms; độ rộng xung hợp lệ tối đa ở đây là 30 ms.

### 3.4. `AGV_FC51_Read()` — Phát hiện vật cản

- Trả về hai cờ vật cản đã được chuẩn hóa.
- Mặc định coi tín hiệu kích hoạt là **active-low** (mức thấp nghĩa là phát hiện vật); phải kiểm tra cực tính và khoảng phát hiện thực tế của module.

### 3.5. `AGV_Servo_SetAngle()` — Điều khiển SG90

- Góc danh định 0–180° ánh xạ thành độ rộng xung 1–2 ms.
- Hành trình thực tế và các điểm giới hạn của SG90 có thể khác nhau giữa từng servo.
- Nên bắt đầu thử ở 60°, 90° và 120°, sau đó hiệu chuẩn để tránh ép servo vào điểm chặn cơ khí.

## 4. Quy trình kiểm thử

1. **Tắt nguồn toàn bộ động cơ:** xác minh bảng chân, không chập mạch, kiểm tra điện áp đầu ra LM2596 và GND chung.
2. **Dò line:** in ra 5 bit và sai số khi di chuyển cảm biến trên nền đen/trắng. Điều chỉnh `AGV_LINE_ACTIVE` cho đúng cực tính.
3. **Encoder:** quay bánh xe bằng tay 10 vòng; lấy chênh lệch số đếm chia 10 để hiệu chuẩn số count/vòng bánh (CPWR). Kiểm tra nhãn trái/phải. Không suy ra chiều quay có dấu từ một cảm biến FC-03 một kênh.
4. **FC-51:** đưa vật cản tới từng phía, kiểm tra module kích hoạt ở mức thấp hay mức cao.
5. **Servo:** đặt 90°, sau đó 60° và 120°. Kiểm tra dạng PWM và nguồn 5 V ổn định, cấp riêng phù hợp cho servo.
6. **HC-SR04:** so sánh kết quả đo tại 10, 20 và 30 cm bằng thước. Kiểm tra mạch hạ mức ECHO và xử lý timeout; nếu cần, thực hiện lọc trung bình hoặc trung vị ở tầng xử lý cao hơn.
7. **Tích hợp với nhóm RTOS:** thống nhất thời hạn hợp lệ của dữ liệu, cơ chế khóa/bảo vệ dữ liệu và tránh trùng callback. Kiểm thử dừng khẩn cấp bằng nhánh an toàn riêng do nhóm 2/3 quản lý.

## 5. Đưa file vào dự án

- Chép `Core/Inc/agv_*.h` vào `Core/Inc/` của dự án STM32CubeIDE.
- Chép `Core/Src/agv_*.c` vào `Core/Src/` của dự án.
- Kiểm tra đường dẫn include tại **Project > Properties**.
- Ví dụ gọi hàm: xem `Docoutput.txt` ở thư mục `hardware/docs`. (File `Examples/main_user_code.c.txt` hiện chưa có.)
- Bộ này **không bao gồm** các hàm khởi tạo phần cứng sinh tự động từ CubeMX.
- Tên hàm và tên driver được đặt tiền tố riêng để hạn chế xung đột với mã của nhóm.

## 6. Lưu ý

- Sử dụng ngắt ngoài để đếm xung FC-03 ở tần số cao có thể làm CPU bận đáng kể. Chế độ Timer Encoder phần cứng cần hai tín hiệu quadrature A/B, nhưng FC-03 một kênh không có đủ hai tín hiệu đó. Nếu xung nhanh, nên cân nhắc Timer External Clock hoặc Input Capture.
- Đo Echo bằng EXTI có sai số do độ trễ phục vụ ngắt. Nếu yêu cầu chính xác cao, nên dùng Input Capture trên một kênh Timer chuyên dụng.
- Bộ này **chưa có** lọc cảm biến tự động, mạch chuyển mức 5 V được lắp sẵn, code buzzer/LED/OLED/HC-05 hoặc tính phần trăm pin. Các hạng mục này thuộc thành viên khác hoặc giai đoạn tích hợp sau.
- Code sử dụng `HAL_GetTick()` để tính thời gian mili giây. Đã giải quyết bằng cách chọn **TIM4 làm timebase của HAL** (mục 2), FreeRTOS giữ SysTick.
- `AGV_Encoder_Sample()` có biến trạng thái bên trong (`prev_*`), nên **chỉ một task được gọi** (SensorTask của Mảng 3).
- Đề xuất cải tiến encoder: trong `AGV_Encoder_OnEXTI` lưu thêm thời điểm theo TIM2 để tính **chu kỳ giữa 2 xung** (`rpm = 60e6 / (period_us × CPWR)`) và bỏ các xung cách nhau dưới khoảng 1 ms (nhiễu LM393). Cách này cho tốc độ mượt ở chu kỳ 10 ms, thay cho việc đếm xung vốn chỉ được 0–1 xung mỗi 10 ms.
