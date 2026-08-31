# Record the data from the ESP32 and save it to a CSV file in the data/raw folder.
# Start recording when the ESP32 sends "Recording" and stop when it sends "Idle".
# The data is saved to a CSV file named after the current choice in the UI (e.g., "Walking.csv").

import socket
import threading
from pathlib import Path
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
		self.recording = False
		self.data: list[str] = []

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
					else:
						current_choice = ""

					if line in ("Recording", "Idle"):
						self.update_ui(line)
						self.recording = line == "Recording"
						if line == "Idle" and self.data:
							self.save_data(current_choice)
					elif self.recording:
						self.data.append(line)

		except ConnectionRefusedError:
			print("Could not connect to ESP32.")
			print("Check the IP address and make sure the ESP32 server is running.")
		except Exception as exc:
			print(f"Error: {exc}")
		finally:
			sock.close()

	def save_data(self, class_name: str) -> None:
		if not self.data:
			print("No data to save.")
			return

		class_name = class_name.strip() or "unknown"
		project_root = Path(__file__).resolve().parents[2]
		raw_folder = project_root / "data" / "raw"
		raw_folder.mkdir(parents=True, exist_ok=True)

		csv_path = raw_folder / f"{class_name}.csv"
		try:
			with csv_path.open("a", encoding="utf-8") as csv_file:
				for line in self.data:
					csv_file.write(f"{line}\n")
			print(f"Saved {len(self.data)} lines to {csv_path}")
			self.data.clear()
		except Exception as exc:
			print(f"Error saving data: {exc}")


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