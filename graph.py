#importing library

import serial
import re
import time
import matplotlib.pyplot as plt
import matplotlib.ticker as ticker
import matplotlib
matplotlib.use('TkAgg')

#Config
SERIAL_PORT =  'Com6'
BAUD_RATE = 115200

#Data storing
loadcell_force1 = []
loadcell_force2 = []
duration_times_ms = []
is_session_active = False

#plot
plt.ion()
fig,ax = plt.subplots(figsize=(8,6))


def parse_force_and_time(raw:str):
    parts = raw.strip()
    raw = raw.split(',')
    if len(parts) == 3:
        try:
            timestamp_ms = float(parts[0])
            force1_N = float(parts[1])
            force2_N = float(parts[2])
            time_s = timestamp_ms/1000
            return time_s, force1_N, force2_N
        except ValueError:
            return None
    return None

ser = serial.Serial(SERIAL_PORT, BAUD_RATE, timeout=1, dsrdtr=True)
time.sleep(2)

print("Đã kết nối. Hãy tác động lực...")

while True:
    try:
        line = ser.readline().decode('utf-8', errors='ignore').strip()
        if line == '':
            continue

        result = parse_force_and_time(line)
        if result:
            time_s, force1_N, force2_N = result
            duration_times_ms.append(time_s)
            loadcell_force1.append(force1_N)
            loadcell_force2.append(force2_N)

            ax.cla() #clear the axis before redrawing
            plot_line = ax.plot([], [], 'g-o', markersize=8, linewidth=2)
            ax.set_title('Biến thiên lực sit-to-stand')
            ax.set_xlabel('Time (s)')
            ax.set_ylabel('Force (N)')
            ax.grid(True)
            ax.set_xlim([0, max(duration_times_ms) + 5])
            ax.set_ylim([0, 100])
            ax.xaxis.set_major_locator(ticker.MultipleLocator(10))
            ax.yaxis.set_major_locator(ticker.MultipleLocator(10))
            ax.plot(duration_times_ms, loadcell_force1, 'g-o', markersize=8, linewidth=2)
            ax.plot(duration_times_ms, loadcell_force2, 'g-o', markersize=8, linewidth=2)
            ax.legend()
            plt.pause(0.01)
        else:
            print("Info:", line)

    except KeyboardInterrupt:
        print("Người dùng dừng thiết bị.")
        ser.close()
        break
    except Exception as e:
        print("Lỗi:", e)
    except:
            ser.close()
            print("Đã đóng kết nối.")
            plt.show(block=True)
            break





