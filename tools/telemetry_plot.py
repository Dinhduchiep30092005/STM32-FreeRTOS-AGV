#!/usr/bin/env python3
"""
Vẽ đồ thị telemetry của xe AGV theo thời gian thực, qua Bluetooth HC-05 trên laptop.

Xe gửi mỗi 100 ms một dòng (xem rtos/docs/05_giao_thuc_bluetooth.md, mục 5):
    T,<tick>,<mode>,<bits>,<err10>,<rpmL>,<rpmR>,<pwmL>,<pwmR>,<cm>

Cách dùng:
    python telemetry_plot.py                  tự tìm cổng COM của HC-05
    python telemetry_plot.py --port COM7      chỉ định cổng
    python telemetry_plot.py --list           liệt kê các cổng COM
    python telemetry_plot.py --ble            module BLE (HM-10/HC-08/AT-09 in tên "HC-05"):
                                              kết nối thẳng qua BLE, không cần cổng COM
    python telemetry_plot.py --ble 99:0B:4B:6C:F8:12   chỉ định tên hoặc địa chỉ BLE
    python telemetry_plot.py --ble-scan       liệt kê thiết bị BLE xung quanh
    python telemetry_plot.py --demo           chạy với dữ liệu giả, không cần xe
    python telemetry_plot.py --replay logs/x.csv --save hinh.png
                                              vẽ lại file log đã ghi (để đưa vào báo cáo)

Khi chạy trực tiếp, mọi dòng telemetry được ghi vào tools/logs/telemetry_<thời gian>.csv.

Điều khiển trong cửa sổ đồ thị:
    Nút M1 / M2 / M0 / STOP, hoặc phím 1 / 2 / 0 / Space (Space = dừng khẩn cấp)
    Ô "Lệnh": gõ lệnh bất kỳ (KP1 50, VB 100, GET, ...) rồi Enter

Cần: pip install pyserial matplotlib      (thêm bleak nếu dùng --ble)
"""

import argparse
import csv
import datetime
import math
import os
import random
import sys
import threading
import time
from collections import deque

FIELDS = ["tick", "mode", "bits", "err10", "rpmL", "rpmR", "pwmL", "pwmR", "cm"]
MODE_NAMES = {0: "IDLE", 1: "LINE", 2: "FOLLOW", 3: "STOP"}
LINE_LOST = 99              # err10 = 99 khi mất line
OBSTACLE_CM_LINE = 15       # app_config.h: OBSTACLE_CM_LINE
FOLLOW_TARGET_CM = 7        # FOLLOW_STOP_CM: gần hơn thì đứng yên ở chế độ FOLLOW
PWM_MAX = 999               # TIM3 Period
BAUD_DEFAULT = 38400        # usart.c: huart1.Init.BaudRate (module BLE của nhóm chạy 38400)

HERE = os.path.dirname(os.path.abspath(__file__))


# ---------------------------------------------------------------- Phân tích dòng
def parse_line(text):
    """'T,15230,1,4,0,118,121,520,535,-1' -> dict, hoặc None nếu không phải telemetry."""
    parts = text.strip().split(",")
    if len(parts) != len(FIELDS) + 1 or parts[0] != "T":
        return None
    try:
        vals = [int(p) for p in parts[1:]]
    except ValueError:
        return None
    return dict(zip(FIELDS, vals))


def bits_to_str(bits):
    """5 mắt dò line, bit 4 = mắt trái -> '○○●○○' đọc từ trái sang phải."""
    return "".join("●" if bits & (1 << (4 - i)) else "○" for i in range(5))


# ---------------------------------------------------------------- Bộ đệm dữ liệu
class TelemetryBuffer:
    """Giữ các mẫu gần nhất; luồng đọc serial ghi vào, luồng vẽ đọc ra."""

    def __init__(self, maxlen):
        self.lock = threading.Lock()
        self.maxlen = maxlen
        self.count = 0
        self.rate_times = deque(maxlen=50)
        self._clear()

    def _clear(self):
        self.cols = {k: deque(maxlen=self.maxlen) for k in
                     ("t", "mode", "err", "lost", "rpmL", "rpmR", "pwmL", "pwmR", "cm")}
        self.last = None

    def add(self, s):
        with self.lock:
            # tick giảm nghĩa là xe vừa khởi động lại: bắt đầu đồ thị mới
            if self.last is not None and s["tick"] < self.last["tick"]:
                self._clear()
            lost = s["err10"] == LINE_LOST
            c = self.cols
            c["t"].append(s["tick"] / 1000.0)
            c["mode"].append(s["mode"])
            c["err"].append(math.nan if lost else s["err10"] / 10.0)
            # Chỉ đánh dấu mất line khi đang dò line; FOLLOW không dùng line
            c["lost"].append(0.0 if lost and s["mode"] == 1 else math.nan)
            c["rpmL"].append(s["rpmL"])
            c["rpmR"].append(s["rpmR"])
            c["pwmL"].append(s["pwmL"])
            c["pwmR"].append(s["pwmR"])
            c["cm"].append(s["cm"] if s["cm"] >= 0 else math.nan)
            self.last = s
            self.count += 1
            self.rate_times.append(time.monotonic())

    def snapshot(self):
        with self.lock:
            return {k: list(v) for k, v in self.cols.items()}, self.last, self.rate()

    def rate(self):
        if len(self.rate_times) < 2:
            return 0.0
        span = self.rate_times[-1] - self.rate_times[0]
        return (len(self.rate_times) - 1) / span if span > 0 else 0.0


# ---------------------------------------------------------------- Nguồn dữ liệu
class FakeSerial:
    """Giả lập xe để thử script khi chưa có phần cứng (--demo)."""

    def __init__(self):
        self.mode = 0
        self.t0 = time.monotonic()
        self.next_t = self.t0
        self.out = b"AGV READY\r\n"
        self.lock = threading.Lock()
        self.is_open = True

    def write(self, data):
        cmd = data.decode().strip().upper()
        modes = {"M0": 0, "M1": 1, "M2": 2, "S": 0}
        with self.lock:
            if cmd in modes:
                self.mode = modes[cmd]
                self.out += ("OK STOP" if cmd == "S" else "OK " + cmd).encode() + b"\r\n"
            else:
                self.out += b"OK (demo)\r\n"

    def read(self, n=1):
        now = time.monotonic()
        if now < self.next_t:
            time.sleep(min(0.01, self.next_t - now))
        with self.lock:
            if time.monotonic() >= self.next_t:
                self.next_t += 0.1
                self.out += self._sample().encode()
            data, self.out = self.out, b""
        return data

    @property
    def in_waiting(self):
        return 0

    def _sample(self):
        t = time.monotonic() - self.t0
        tick = int(t * 1000)
        dist = 40 + 30 * math.sin(t / 3)
        mode = self.mode
        if mode == 1 and dist < OBSTACLE_CM_LINE + 5:
            mode = 3
        if mode == 1:
            err = 1.5 * math.sin(t * 1.3) + random.gauss(0, 0.2)
            err10 = LINE_LOST if abs(err) > 2.1 else int(max(-20, min(20, err * 10)))
            pos = 2 + max(-2, min(2, round(err)))
            bits = 0 if err10 == LINE_LOST else 1 << (4 - pos)
            rpmL = 120 + 25 * err + random.gauss(0, 4)
            rpmR = 120 - 25 * err + random.gauss(0, 4)
        elif mode == 2:
            bits, err10 = 0, LINE_LOST
            rpmL = rpmR = max(0, 3 * (dist - FOLLOW_TARGET_CM)) + random.gauss(0, 3)
        else:
            bits, err10, rpmL, rpmR = 4, 0, 0, 0
        pwmL, pwmR = int(4.5 * max(0, rpmL)), int(4.5 * max(0, rpmR))
        cm = int(dist) if random.random() > 0.05 else -1
        return (f"T,{tick},{mode},{bits},{err10},{int(rpmL)},{int(rpmR)},"
                f"{min(pwmL, PWM_MAX)},{min(pwmR, PWM_MAX)},{cm}\r\n")

    def close(self):
        self.is_open = False


def list_ports():
    from serial.tools import list_ports as lp
    return sorted(lp.comports(), key=lambda p: p.device)


def find_hc05_port():
    """
    Windows tạo 2 cổng COM cho HC-05 đã ghép nối: "Outgoing" (laptop chủ động kết nối,
    cổng cần dùng) và "Incoming". Cổng Incoming có địa chỉ MAC toàn số 0 trong hwid.
    """
    bt = [p for p in list_ports()
          if "BTHENUM" in (p.hwid or "").upper() or "BLUETOOTH" in (p.description or "").upper()]
    outgoing = [p for p in bt if "000000000000" not in (p.hwid or "")]
    candidates = outgoing or bt
    if len(candidates) == 1:
        return candidates[0].device
    return None


BLE_UART_SERVICE = "0000ffe0-0000-1000-8000-00805f9b34fb"
BLE_UART_CHAR = "0000ffe1-0000-1000-8000-00805f9b34fb"   # notify (xe -> laptop) + write


def _looks_like_address(s):
    return len(s) == 17 and s.count(":") == 5


class BleSerial:
    """
    Giả cổng serial qua BLE UART (dịch vụ FFE0, đặc tính FFE1) của các module HM-10/HC-08/AT-09.
    bleak chạy asyncio trong một luồng riêng; read()/write() dùng được từ luồng thường như pyserial.
    """

    def __init__(self, target, timeout=10.0):
        import asyncio
        import queue
        self._asyncio = asyncio
        self._queue = queue
        self.rx = queue.Queue()
        self.connected = False
        self.closing = False
        self.client = None
        self.target, self.timeout = target, timeout
        self._next_retry = 0.0
        self.loop = asyncio.new_event_loop()
        threading.Thread(target=self.loop.run_forever, daemon=True).start()
        fut = asyncio.run_coroutine_threadsafe(self._connect(target, timeout), self.loop)
        fut.result(timeout + 20)

    async def _connect(self, target, timeout):
        from bleak import BleakClient, BleakScanner
        if _looks_like_address(target):
            dev = await BleakScanner.find_device_by_address(target, timeout=timeout)
        else:
            def match(d, adv):
                name = d.name or adv.local_name or ""
                return name == target
            dev = await BleakScanner.find_device_by_filter(match, timeout=timeout)
        if dev is None:
            raise RuntimeError(f"Không tìm thấy thiết bị BLE '{target}'. Xe đã bật chưa? "
                               "Chạy --ble-scan để xem các thiết bị quanh đây.")
        if self.client is not None:                 # kết nối cũ (đã rớt): dọn trước khi nối lại
            try:
                await self.client.disconnect()
            except Exception:
                pass
        self.client = BleakClient(dev, disconnected_callback=self._on_disconnect)
        await self.client.connect()
        char = self.client.services.get_characteristic(BLE_UART_CHAR)
        if char is None:
            raise RuntimeError(f"{dev.address} không có đặc tính FFE1 (không phải module BLE UART)")
        # Đặc tính chỉ khai 'write' thì phải ghi có phản hồi
        self._write_response = "write-without-response" not in char.properties
        await self.client.start_notify(BLE_UART_CHAR, self._on_data)
        self.connected = True
        self.address = dev.address

    def _on_data(self, _char, data):
        self.rx.put(bytes(data))

    def _on_disconnect(self, _client):
        self.connected = False

    @property
    def in_waiting(self):
        return 0

    def _try_reconnect(self):
        """Gọi từ luồng đọc: mất kết nối thì thử nối lại, mỗi 3 s một lần."""
        if self.closing or time.monotonic() < self._next_retry:
            return
        self._next_retry = time.monotonic() + 3.0
        print("Mất kết nối BLE, đang kết nối lại...")
        fut = self._asyncio.run_coroutine_threadsafe(self._connect(self.target, self.timeout), self.loop)
        try:
            fut.result(self.timeout + 20)
            print("Đã kết nối lại BLE.")
        except Exception as e:
            print(f"Chưa kết nối lại được ({e!r}). Thử lại sau 3 s.")

    def read(self, n=1):
        try:
            chunks = [self.rx.get(timeout=0.2)]
        except self._queue.Empty:
            if not self.connected:
                self._try_reconnect()
            return b""
        while True:
            try:
                chunks.append(self.rx.get_nowait())
            except self._queue.Empty:
                return b"".join(chunks)

    def write(self, data):
        if not self.connected:
            raise ConnectionError("BLE đang mất kết nối, script đang tự kết nối lại; gửi lại sau vài giây")
        for i in range(0, len(data), 20):      # gói BLE mặc định tối đa 20 byte
            fut = self._asyncio.run_coroutine_threadsafe(
                self.client.write_gatt_char(BLE_UART_CHAR, data[i:i + 20],
                                            response=self._write_response), self.loop)
            try:
                fut.result(5)
            except TimeoutError:
                fut.cancel()
                raise TimeoutError("module BLE không xác nhận lệnh trong 5 s") from None

    @property
    def is_open(self):
        return not self.closing

    def close(self):
        self.closing = True
        if self.client is not None and self.connected:
            fut = self._asyncio.run_coroutine_threadsafe(self.client.disconnect(), self.loop)
            try:
                fut.result(5)
            except Exception:
                pass
        self.connected = False
        self.loop.call_soon_threadsafe(self.loop.stop)


def ble_scan(timeout=8.0):
    import asyncio
    from bleak import BleakScanner

    async def scan():
        return await BleakScanner.discover(timeout=timeout, return_adv=True)

    print(f"Quét BLE {timeout:.0f} giây...")
    found = asyncio.run(scan())
    rows = sorted(found.values(), key=lambda da: -da[1].rssi)
    for dev, adv in rows:
        name = dev.name or adv.local_name
        if name:
            print(f"  {dev.address}  rssi={adv.rssi:4}  {name}")
    print("Dùng: --ble <tên> hoặc --ble <địa chỉ>")


def open_serial(args):
    if args.demo:
        print("Chế độ demo: dữ liệu giả, không cần xe. Bấm M1 / M2 để đổi chế độ.")
        return FakeSerial()
    if args.ble:
        try:
            import bleak  # noqa: F401
        except ImportError:
            print("Chưa cài bleak: chạy  python -m pip install bleak")
            sys.exit(1)
        print(f"Đang tìm và kết nối BLE '{args.ble}'...")
        try:
            ser = BleSerial(args.ble)
        except Exception as e:
            print(f"Không kết nối được BLE: {e}")
            sys.exit(1)
        print(f"Đã kết nối BLE {ser.address}. Đèn trên module phải chuyển sang sáng đứng.")
        return ser
    import serial
    port = args.port or find_hc05_port()
    if not port:
        print("Không tự tìm được cổng HC-05. Các cổng COM hiện có:")
        for p in list_ports():
            print(f"  {p.device:8} {p.description}")
        print("\nChạy lại với --port COMx. Với HC-05, chọn cổng Bluetooth 'Outgoing' "
              "(Settings → Bluetooth → More Bluetooth settings → tab COM Ports).")
        sys.exit(1)
    print(f"Đang mở {port} ở {args.baud} baud (HC-05 có thể mất vài giây để kết nối)...")
    try:
        ser = serial.Serial(port, args.baud, timeout=0.2, write_timeout=1)
    except serial.SerialException as e:
        print(f"Không mở được {port}: {e}")
        print("Kiểm tra: xe đã bật, HC-05 đã ghép nối, không app nào khác đang mở cổng này.")
        sys.exit(1)
    print("Đã kết nối. Đèn HC-05 phải chuyển sang nháy chậm.")
    return ser


# ---------------------------------------------------------------- Luồng đọc serial
class Reader(threading.Thread):
    def __init__(self, ser, buf, log_path):
        super().__init__(daemon=True)
        self.ser, self.buf = ser, buf
        self.stop_evt = threading.Event()
        self.log_file = None
        self.log = None
        if log_path:
            os.makedirs(os.path.dirname(log_path), exist_ok=True)
            self.log_file = open(log_path, "w", newline="", encoding="utf-8")
            self.log = csv.writer(self.log_file)
            self.log.writerow(["pc_time"] + FIELDS)
            print(f"Ghi log vào {log_path}")

    def run(self):
        pending = b""
        while not self.stop_evt.is_set():
            try:
                data = self.ser.read(max(1, self.ser.in_waiting))
            except Exception as e:  # mất kết nối Bluetooth
                print(f"\nMất kết nối: {e}")
                break
            if not data:
                continue
            pending += data
            while b"\n" in pending:
                raw, pending = pending.split(b"\n", 1)
                self._on_line(raw.decode("ascii", errors="replace").strip())
            if len(pending) > 256:   # rác không có xuống dòng
                pending = b""
        self.close()

    def _on_line(self, text):
        if not text:
            return
        s = parse_line(text)
        if s is None:
            print(f"<< {text}")          # OK ..., ERR ..., P ..., STK ...
            return
        self.buf.add(s)
        if self.log:
            self.log.writerow([datetime.datetime.now().isoformat(timespec="milliseconds")]
                              + [s[k] for k in FIELDS])
            if self.buf.count % 20 == 0:
                self.log_file.flush()

    def close(self):
        if self.log_file and not self.log_file.closed:
            self.log_file.close()


# ---------------------------------------------------------------- Vẽ đồ thị
def build_figure(interactive):
    import matplotlib.pyplot as plt
    fig, axes = plt.subplots(
        5, 1, sharex=True, figsize=(12, 9),
        gridspec_kw={"height_ratios": [0.55, 1, 1, 1, 1]})
    fig.subplots_adjust(left=0.08, right=0.97, top=0.93,
                        bottom=0.13 if interactive else 0.06, hspace=0.12)
    ax_mode, ax_err, ax_rpm, ax_pwm, ax_cm = axes

    L = {}
    L["mode"], = ax_mode.step([], [], where="post", color="tab:purple", lw=1.8)
    ax_mode.set_ylim(-0.5, 3.5)
    ax_mode.set_yticks(list(MODE_NAMES))
    ax_mode.set_yticklabels(list(MODE_NAMES.values()), fontsize=8)
    ax_mode.set_ylabel("Chế độ")

    L["err"], = ax_err.plot([], [], color="tab:blue", lw=1.4, label="sai số line")
    L["lost"], = ax_err.plot([], [], "x", color="tab:red", ms=5, label="mất line")
    ax_err.axhline(0, color="gray", lw=0.8)
    ax_err.set_ylim(-2.4, 2.4)
    ax_err.set_ylabel("Sai số line\n(−2 trái … +2 phải)")
    ax_err.legend(loc="upper left", fontsize=8)

    L["rpmL"], = ax_rpm.plot([], [], color="tab:green", lw=1.4, label="trái")
    L["rpmR"], = ax_rpm.plot([], [], color="tab:orange", lw=1.4, label="phải")
    ax_rpm.set_ylabel("Tốc độ (rpm)")
    ax_rpm.legend(loc="upper left", fontsize=8)

    L["pwmL"], = ax_pwm.plot([], [], color="tab:green", lw=1.4, label="trái")
    L["pwmR"], = ax_pwm.plot([], [], color="tab:orange", lw=1.4, label="phải")
    ax_pwm.set_ylim(-PWM_MAX * 1.05, PWM_MAX * 1.05)
    ax_pwm.set_ylabel("PWM")
    ax_pwm.legend(loc="upper left", fontsize=8)

    L["cm"], = ax_cm.plot([], [], color="tab:brown", lw=1.4)
    ax_cm.axhline(OBSTACLE_CM_LINE, color="tab:red", ls="--", lw=0.9,
                  label=f"dừng khi dò line ({OBSTACLE_CM_LINE} cm)")
    ax_cm.axhline(FOLLOW_TARGET_CM, color="tab:gray", ls=":", lw=0.9,
                  label=f"đứng yên khi FOLLOW ({FOLLOW_TARGET_CM} cm)")
    ax_cm.set_ylim(0, 80)
    ax_cm.set_ylabel("Siêu âm (cm)")
    ax_cm.set_xlabel("Thời gian từ lúc xe khởi động (s)")
    ax_cm.legend(loc="upper left", fontsize=8)

    for ax in axes:
        ax.grid(True, alpha=0.3)

    # Consolas có đủ dấu tiếng Việt; DejaVu Sans Mono bù các ký tự ●○
    status = fig.text(0.08, 0.955, "Đang chờ dữ liệu...", fontsize=11,
                      family=["Consolas", "Courier New", "DejaVu Sans Mono"])
    return fig, axes, L, status


def draw_data(axes, L, status, cols, last, rate, window):
    t = cols["t"]
    for k in ("mode", "err", "lost", "rpmL", "rpmR", "pwmL", "pwmR", "cm"):
        L[k].set_data(t, cols[k])
    if not t:
        return
    t_end = t[-1]
    t_start = t_end - window if window else t[0]
    axes[0].set_xlim(t_start, max(t_end, t_start + 1))

    # Trục rpm tự co giãn theo dữ liệu đang hiển thị
    vis = [v for tt, a, b in zip(t, cols["rpmL"], cols["rpmR"]) if tt >= t_start for v in (a, b)]
    if vis:
        lo, hi = min(vis + [0]), max(vis + [10])
        pad = 0.1 * (hi - lo) + 5
        axes[2].set_ylim(lo - pad, hi + pad)
    cm_vis = [v for tt, v in zip(t, cols["cm"]) if tt >= t_start and not math.isnan(v)]
    axes[4].set_ylim(0, max(80, max(cm_vis, default=0) * 1.1))

    if last:
        err = "MẤT LINE" if last["err10"] == LINE_LOST else f"{last['err10'] / 10:+.1f}"
        cm = f"{last['cm']} cm" if last["cm"] >= 0 else "-- cm"
        status.set_text(
            f"Chế độ: {MODE_NAMES.get(last['mode'], '?'):6}  Mắt line: {bits_to_str(last['bits'])}"
            f"  Sai số: {err:>8}  rpm: {last['rpmL']:4}/{last['rpmR']:<4}"
            f"  Siêu âm: {cm:>6}  ({rate:.1f} dòng/s)")


def add_controls(fig, send):
    from matplotlib.widgets import Button, TextBox
    widgets = []
    specs = [("M1  Dò line", "M1", "#cfe8cf"), ("M2  Bám vật", "M2", "#cfe0f5"),
             ("M0  IDLE", "M0", "#eeeeee"), ("STOP (Space)", "S", "#f5b5b5")]
    x = 0.08
    for label, cmd, color in specs:
        ax = fig.add_axes([x, 0.025, 0.12, 0.045])
        b = Button(ax, label, color=color, hovercolor="white")
        b.on_clicked(lambda _evt, c=cmd: send(c))
        widgets.append(b)
        x += 0.13
    tb_ax = fig.add_axes([x + 0.06, 0.025, 0.25, 0.045])
    tb = TextBox(tb_ax, "Lệnh ", initial="")

    def on_submit(text):
        if text.strip():
            send(text.strip())
        tb.set_val("")
    tb.on_submit(on_submit)
    widgets.append(tb)

    def on_key(event):
        if tb.capturekeystrokes:      # đang gõ trong ô lệnh: không coi là phím tắt
            return
        keymap = {"1": "M1", "2": "M2", "0": "M0", " ": "S"}
        if event.key in keymap:
            send(keymap[event.key])
    fig.canvas.mpl_connect("key_press_event", on_key)
    return widgets


# ---------------------------------------------------------------- Các chế độ chạy
def run_live(args):
    import matplotlib
    if args.save:
        matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.animation import FuncAnimation

    ser = open_serial(args)
    buf = TelemetryBuffer(maxlen=max(50, int(args.window * 12)) if not args.save else 100000)
    log_path = None
    if not args.no_log and not args.demo:
        stamp = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
        log_path = os.path.join(HERE, "logs", f"telemetry_{stamp}.csv")
    reader = Reader(ser, buf, log_path)
    reader.start()

    write_lock = threading.Lock()

    def send(cmd):
        print(f">> {cmd}")
        try:
            with write_lock:
                ser.write((cmd + "\n").encode("ascii", errors="replace"))
        except Exception as e:
            print(f"Gửi lệnh lỗi: {e!r}")

    try:
        if args.save:   # ghi trong --duration giây rồi lưu hình, không mở cửa sổ
            for c in args.cmd or []:
                send(c)
            time.sleep(args.duration)
            fig, axes, L, status = build_figure(interactive=False)
            cols, last, rate = buf.snapshot()
            draw_data(axes, L, status, cols, last, rate, window=None)
            fig.savefig(args.save, dpi=130)
            print(f"Đã lưu {args.save} ({buf.count} mẫu)")
            return

        fig, axes, L, status = build_figure(interactive=True)
        fig.canvas.manager.set_window_title("AGV telemetry")
        widgets = add_controls(fig, send)  # giữ tham chiếu để nút không bị thu hồi
        for c in args.cmd or []:
            send(c)

        def update(_frame):
            cols, last, rate = buf.snapshot()
            draw_data(axes, L, status, cols, last, rate, args.window)
            return []

        anim = FuncAnimation(fig, update, interval=100, cache_frame_data=False)
        plt.show()
        del anim, widgets
    finally:
        reader.stop_evt.set()
        reader.join(timeout=1)
        reader.close()
        ser.close()
        if log_path and os.path.exists(log_path):
            print(f"Log đã lưu: {log_path}")


def run_replay(args):
    import matplotlib
    if args.save:
        matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    buf = TelemetryBuffer(maxlen=10**7)
    with open(args.replay, newline="", encoding="utf-8") as f:
        for row in csv.DictReader(f):
            try:
                buf.add({k: int(row[k]) for k in FIELDS})
            except (KeyError, ValueError):
                continue
    if buf.count == 0:
        print(f"Không có dòng telemetry hợp lệ trong {args.replay}")
        sys.exit(1)

    fig, axes, L, status = build_figure(interactive=False)
    cols, last, _ = buf.snapshot()
    span = cols["t"][-1] - cols["t"][0]
    draw_data(axes, L, status, cols, last, buf.count / span if span > 0 else 0, window=None)
    status.set_text(f"{os.path.basename(args.replay)}: {buf.count} mẫu, {span:.1f} s")
    if args.save:
        fig.savefig(args.save, dpi=130)
        print(f"Đã lưu {args.save}")
    else:
        plt.show()


def main():
    ap = argparse.ArgumentParser(description="Vẽ telemetry xe AGV qua Bluetooth HC-05.")
    ap.add_argument("--port", help="cổng COM của HC-05, ví dụ COM7 (mặc định: tự tìm)")
    ap.add_argument("--baud", type=int, default=BAUD_DEFAULT, help="mặc định 38400")
    ap.add_argument("--window", type=float, default=20, help="số giây hiển thị (mặc định 20)")
    ap.add_argument("--list", action="store_true", help="liệt kê cổng COM rồi thoát")
    ap.add_argument("--ble", nargs="?", const="HC-05", metavar="TÊN|ĐỊA_CHỈ",
                    help="kết nối module BLE UART (FFE0/FFE1); mặc định tên HC-05")
    ap.add_argument("--ble-scan", action="store_true", help="liệt kê thiết bị BLE rồi thoát")
    ap.add_argument("--demo", action="store_true", help="dùng dữ liệu giả, không cần xe")
    ap.add_argument("--no-log", action="store_true", help="không ghi file CSV")
    ap.add_argument("--replay", metavar="CSV", help="vẽ lại một file log đã ghi")
    ap.add_argument("--save", metavar="PNG", help="lưu hình thay vì mở cửa sổ")
    ap.add_argument("--duration", type=float, default=10,
                    help="với --save khi đang kết nối: ghi bao nhiêu giây (mặc định 10)")
    ap.add_argument("--cmd", action="append",
                    help="lệnh gửi ngay khi kết nối, dùng nhiều lần được: --cmd T1 --cmd M1")
    args = ap.parse_args()

    if args.list:
        for p in list_ports():
            print(f"{p.device:8} {p.description}   [{p.hwid}]")
        return
    if args.ble_scan:
        ble_scan()
        return
    if args.replay:
        run_replay(args)
    else:
        run_live(args)


if __name__ == "__main__":
    main()
