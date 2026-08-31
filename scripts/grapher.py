# Basic TCP client to read data from ESP32
# the data is expected to be a single line of text ending with a newline character (\n).
# the data format is expected to be: timestamp, ax, ay, az, gx, gy, gz



import socket
from collections import deque
from math import sqrt

import matplotlib.pyplot as plt
from matplotlib.animation import FuncAnimation


# ============================================================
# Configuration
# ============================================================

ESP32_IP = "192.168.1.12"   # Change this
ESP32_PORT = 5000

SAMPLE_RATE = 100           # ESP32 is sending at 100 Hz
WINDOW_SECONDS = 5

MAX_POINTS = SAMPLE_RATE * WINDOW_SECONDS


# ============================================================
# Data storage
# ============================================================

timestamps = deque(maxlen=MAX_POINTS)

ax_data = deque(maxlen=MAX_POINTS)
ay_data = deque(maxlen=MAX_POINTS)
az_data = deque(maxlen=MAX_POINTS)

gx_data = deque(maxlen=MAX_POINTS)
gy_data = deque(maxlen=MAX_POINTS)
gz_data = deque(maxlen=MAX_POINTS)


# ============================================================
# TCP connection
# ============================================================

sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)

print(f"Connecting to {ESP32_IP}:{ESP32_PORT}...")

sock.connect((ESP32_IP, ESP32_PORT))

print("Connected to ESP32!")


# ============================================================
# Receive data
# ============================================================

buffer = ""


def read_sensor_data():
    """
    Read everything currently available from the TCP stream
    and add complete sensor readings to our data buffers.
    """

    global buffer

    try:
        data = sock.recv(4096)

        if not data:
            print("ESP32 disconnected.")
            return

        buffer += data.decode("utf-8")

        # Process every complete line
        while "\n" in buffer:

            line, buffer = buffer.split("\n", 1)

            line = line.strip()

            if not line:
                continue

            # Ignore the header
            if line.startswith("timestamp"):
                continue

            try:
                values = line.split(",")

                if len(values) != 7:
                    continue

                timestamp = int(values[0])

                ax = float(values[1])
                ay = float(values[2])
                az = float(values[3])

                gx = float(values[4])
                gy = float(values[5])
                gz = float(values[6])

                # Convert milliseconds → seconds
                timestamp = timestamp / 1000.0

                # Store data
                timestamps.append(timestamp)

                ax_data.append(ax)
                ay_data.append(ay)
                az_data.append(az)

                gx_data.append(gx)
                gy_data.append(gy)
                gz_data.append(gz)

            except ValueError:
                print("Could not parse:", line)

    except BlockingIOError:
        pass


# ============================================================
# Matplotlib setup
# ============================================================

plt.ion()

fig, (ax_accel, ax_gyro) = plt.subplots(2, 1, figsize=(10, 7))


# Accelerometer magnitude line
# accel_x_line, = ax_accel.plot([], [], label="X")
# accel_y_line, = ax_accel.plot([], [], label="Y")
# accel_z_line, = ax_accel.plot([], [], label="Z")
accel_magnitude_line, = ax_accel.plot([], [], label="Magnitude")

ax_accel.set_title("Accelerometer")
ax_accel.set_ylabel("Acceleration (m/s²)")
ax_accel.legend()
ax_accel.grid()


# Gyroscope magnitude line
# gyro_x_line, = ax_gyro.plot([], [], label="X")
# gyro_y_line, = ax_gyro.plot([], [], label="Y")
# gyro_z_line, = ax_gyro.plot([], [], label="Z")
gyro_magnitude_line, = ax_gyro.plot([], [], label="Magnitude")

ax_gyro.set_title("Gyroscope")
ax_gyro.set_xlabel("Time (s)")
ax_gyro.set_ylabel("Angular velocity (rad/s)")
ax_gyro.legend()
ax_gyro.grid()


# ============================================================
# Animation update
# ============================================================

def update(frame):

    read_sensor_data()

    if len(timestamps) < 2:
        return

    # Convert timestamps so the graph starts at zero
    t0 = timestamps[0]
    time = [t - t0 for t in timestamps]

    # # Accelerometer
    # accel_x_line.set_data(time, ax_data)
    # accel_y_line.set_data(time, ay_data)
    # accel_z_line.set_data(time, az_data)

    # # Gyroscope
    # gyro_x_line.set_data(time, gx_data)
    # gyro_y_line.set_data(time, gy_data)
    # gyro_z_line.set_data(time, gz_data)


    # Plot vector magnitudes: sqrt(x² + y² + z²).
    accel_magnitude = [
        sqrt(x * x + y * y + z * z)
        for x, y, z in zip(ax_data, ay_data, az_data)
    ]
    gyro_magnitude = [
        sqrt(x * x + y * y + z * z)
        for x, y, z in zip(gx_data, gy_data, gz_data)
    ]

    accel_magnitude_line.set_data(time, accel_magnitude)
    gyro_magnitude_line.set_data(time, gyro_magnitude)

    # Automatically adjust axes
    ax_accel.relim()
    ax_accel.autoscale_view()

    ax_gyro.relim()
    ax_gyro.autoscale_view()

    # Keep the x-axis fixed to the current window
    ax_accel.set_xlim(
        max(0, time[-1] - WINDOW_SECONDS),
        max(WINDOW_SECONDS, time[-1])
    )

    ax_gyro.set_xlim(
        max(0, time[-1] - WINDOW_SECONDS),
        max(WINDOW_SECONDS, time[-1])
    )


# Update graph approximately 20 times/sec
animation = FuncAnimation(
    fig,
    update,
    interval=50,
    cache_frame_data=False
)

plt.tight_layout()
plt.show(block=True)


# ============================================================
# Cleanup
# ============================================================

sock.close()
