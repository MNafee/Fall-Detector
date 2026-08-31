# Basic TCP client to read data from ESP32
# The message format is expected to be a single line of text ending with a newline character (\n).



import socket

ESP32_IP = "192.168.1.12"  # Change this to your ESP32's IP
ESP32_PORT = 5000

# Create TCP socket
sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)

print(f"Connecting to {ESP32_IP}:{ESP32_PORT}...")

try:
    sock.connect((ESP32_IP, ESP32_PORT))
    print("Connected!")
    print("Waiting for data...\n")

    # TCP is a stream, so we keep a buffer
    buffer = ""

    while True:
        data = sock.recv(4096)

        if not data:
            print("ESP32 disconnected.")
            break

        # Convert bytes → string
        buffer += data.decode("utf-8")

        # Process complete lines
        while "\n" in buffer:
            line, buffer = buffer.split("\n", 1)

            line = line.strip()

            if line:
                print(line)

except KeyboardInterrupt:
    print("\nStopped.")

except ConnectionRefusedError:
    print("Could not connect to ESP32.")
    print("Check the IP address and make sure the ESP32 server is running.")

except Exception as e:
    print(f"Error: {e}")

finally:
    sock.close()