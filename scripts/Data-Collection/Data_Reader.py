import socket
import threading
from typing import Callable, Optional


class ESP32Reader:
	def __init__(
		self,
		host: str,
		port: int,
		update_ui: Callable[[str], None],
		choice_getter: Optional[Callable[[], str]] = None,
	) -> None:
		self.host = host
		self.port = port
		self.update_ui = update_ui
		self.choice_getter = choice_getter
		self._stop_event = threading.Event()
		self._thread: Optional[threading.Thread] = None

	def start(self) -> None:
		if self._thread and self._thread.is_alive():
			return
		self._thread = threading.Thread(target=self._run, daemon=True)
		self._thread.start()

	def stop(self) -> None:
		self._stop_event.set()

	def _run(self) -> None:
		sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
		buffer = ""

		try:
			print(f"Connecting to {self.host}:{self.port}...")
			sock.connect((self.host, self.port))
			print("Connected!")

			while not self._stop_event.is_set():
				data = sock.recv(4096)
				if not data:
					print("ESP32 disconnected.")
					break

				buffer += data.decode("utf-8")

				while "\n" in buffer:
					line, buffer = buffer.split("\n", 1)
					line = line.strip()
					if not line:
						continue
					print(f"ESP32: {line}")
					if self.choice_getter is not None:
						current_choice = self.choice_getter()
						print(f"ESP32: {line} | Choice: {current_choice}")

					if line == "Recording" or line == "idle":
						self.update_ui(line)
					else:
						pass # will implement data saving later





		except ConnectionRefusedError:
			print("Could not connect to ESP32.")
			print("Check the IP address and make sure the ESP32 server is running.")
		except Exception as exc:
			print(f"Error: {exc}")
		finally:
			sock.close()


if __name__ == "__main__":
	from UI import DataCollectionApp
	import tkinter as tk

	ESP32_IP = "192.168.1.12"
	ESP32_PORT = 5000

	root = tk.Tk()
	app = DataCollectionApp(root)
	reader = ESP32Reader(ESP32_IP, ESP32_PORT, app.update_status, app.get_choice)
	reader.start()
	root.mainloop()