# import library for bluetooth connection and plotting
import serial
import re
import time
import matplotlib.pyplot as plt
import matplotlib.ticker as ticker
import matplotlib
matplotlib.use('TkAgg')

# --- Cấu hình ---
SERIAL_PORT = 'COM6'
BAUD_RATE = 115200

# Lưu trữ dữ liệu
rep_history_avg_speed = []   # Only stand-up reps (odd clicks)
total_rep_count       = 0    # Counts every click (stand + sit)
session_angles = []
session_times_ms = []     # Timestamps từ ESP (millis), đơn vị ms
is_session_active = False

# --- Thiết lập đồ thị ---
plt.ion()
fig, ax = plt.subplots(figsize=(8, 6)) #fig scale

# FIX #1: Renamed from 'line' to 'plot_line' to avoid collision with serial line variable
plot_line, = ax.plot([], [], 'g-o', markersize=8, linewidth=2) #fig scale + green line and dot
ax.set_title('Tiến trình: Vận tốc trung bình mỗi lần đứng lên')
ax.set_xlabel('Lần đứng lên (Stand)')
ax.set_ylabel('Vận tốc trung bình (Độ/s)')
ax.grid(True) #displaying grid for easier coordinates analysis
# FIX PLOT: Removed MaxNLocator — it initializes axis to float range (-0.05, 0.05) on empty plot
# Set a sensible integer starting range instead; autoscale will expand it as reps come in
ax.set_xlim(0.5, 10.5)
ax.set_ylim(0, 100)
ax.yaxis.set_major_locator(ticker.MultipleLocator(10))
#setting limits for 2 axis, y-axis is multiplier of 10

def parse_angle_and_time(raw: str):
    """
    FIX #5: Robust regex-based parser.
    Expects format: "Góc: 45.0° T:1234"
    Returns (angle_float, timestamp_ms_int) or (None, None) on failure.
    """
    angle_match = re.search(r"G[oó]c:\s*([\d.]+)", raw) #search for Góc/ Goc + spacing between + degree
    time_match  = re.search(r"T:(\d+)", raw) #same as above except spacing

    if angle_match and time_match:
        try:
            return float(angle_match.group(1)), int(time_match.group(1))
        except ValueError:
            return None, None
    return None, None


def compute_avg_velocity(angles, times_ms):
    """
    Computes average angular velocity across the session.
    Uses ESP millis() timestamps for accurate timing.
    """
    velocities = []
    for i in range(1, len(times_ms)):
        dt_s = (times_ms[i] - times_ms[i - 1]) / 1000.0   # ms → seconds
        da   = abs(angles[i] - angles[i - 1])

        # Wrap-around correction
        if da > 180:
            da = 360 - da

        if dt_s > 0:
            velocities.append(da / dt_s)

    return sum(velocities) / len(velocities) if velocities else None


try:
    ser = serial.Serial(SERIAL_PORT, BAUD_RATE, timeout=1, dsrdtr=True) #timeout: prevent program freezing when signals being slow, dsrdtr ensuring compatibilty
    print(f"Đã kết nối với {SERIAL_PORT}. Hãy xoay encoder...")

    while True:
        raw_bytes = ser.readline()
        line_raw  = raw_bytes.decode('utf-8', errors='ignore').strip() #decoding raw bytes into readable strings

        if not line_raw:
            plt.pause(0.01)
            continue

        print(f"Nhận được: {line_raw}")

        # --- Bắt đầu phiên ---
        if "Chuyển động bắt đầu" in line_raw:
            session_angles    = []
            session_times_ms  = []
            is_session_active = True
            # FIX #4: start_wall_time removed — we now rely on ESP timestamps
            print(">>> Đang ghi...")

        # --- Dữ liệu góc ---
        if "Góc:" in line_raw and is_session_active:
            angle, ts_ms = parse_angle_and_time(line_raw)
            # FIX #6: Log parse failures instead of silently swallowing them
            if angle is not None and ts_ms is not None:
                session_angles.append(angle)
                session_times_ms.append(ts_ms)
            else:
                print(f"  [WARN] Không thể parse dòng: {line_raw!r}")

        # --- Kết thúc phiên ---
        # FIX #7: Also match dashes surrounding "Kết luận" to avoid false triggers
        if re.search(r"[-–]+\s*Kết luận\s*[-–]+", line_raw) or "summary" in line_raw:
            is_session_active = False
            total_rep_count  += 1   # increment every click (stand + sit)

            # Even clicks = sitting down → skip
            if total_rep_count % 2 == 0: #divisible by 2
                print(f"Lần {total_rep_count}: Ngồi xuống — bỏ qua.")
            elif len(session_times_ms) > 2:
                avg_v = compute_avg_velocity(session_angles, session_times_ms)

                if avg_v is not None:
                    rep_history_avg_speed.append(avg_v)
                    stand_num = len(rep_history_avg_speed)   # 1, 2, 3...

                    # Cập nhật đồ thị
                    x_data = list(range(1, stand_num + 1))
                    plot_line.set_data(x_data, rep_history_avg_speed)
                    ax.set_xlim(0.5, max(stand_num + 0.5, 10.5))
                    ax.relim()
                    ax.autoscale_view(scalex=False, scaley=True)
                    fig.canvas.draw()
                    fig.canvas.flush_events()

                    print(f"Lần đứng {stand_num}: Vận tốc trung bình = {avg_v:.2f}°/s")

                    # Auto-save chart after every stand rep
                    fig.savefig("session_results.png", dpi=150)
            else:
                print("  [INFO] Không đủ dữ liệu để tính vận tốc.")

        plt.pause(0.01)

# FIX #8: Distinguish serial errors from keyboard interrupt for cleaner UX
except KeyboardInterrupt:
    print("\nDừng chương trình theo yêu cầu người dùng.")
except serial.SerialException as e:
    print(f"\n[LỖI SERIAL / BLUETOOTH] Mất kết nối hoặc sai cổng: {e}")
except Exception as e:
    print(f"\n[LỖI KHÔNG XÁC ĐỊNH] {e}")
finally:
    if 'ser' in locals() and ser.is_open:
        ser.close()
        print("Đã đóng cổng serial.")
    plt.show(block=True)