import tkinter as tk
from tkinter import ttk


class DataCollectionApp:
	def __init__(self, root: tk.Tk) -> None:
		self.root = root
		self.root.title("Data Collection")
		self.root.geometry("360x90")
		self.root.resizable(False, False)

		self.status_text = tk.StringVar(value="Idle")
		self.choice = tk.StringVar(value="None")
		self.current_choice = self.choice.get()
		self.external_status_active = False

		container = ttk.Frame(root, padding=12)
		container.pack(fill="both", expand=True)

		self.status_label = ttk.Label(container, textvariable=self.status_text, width=14, font=("Arial", 16, "bold"))
		self.status_label.pack(side="left", padx=(0, 12))

		self.combo = ttk.Combobox(
			container,
			font=("Arial", 16),
			textvariable=self.choice,
			values=["None", "Walking", "Falling", "Sitting", "Standing"],
			state="readonly",
			width=14, 
		)
		self.combo.pack(side="left")
		self.combo.bind("<<ComboboxSelected>>", self._on_choice_selected)

	def get_choice(self) -> str:
		return self.current_choice

	def _on_choice_selected(self, _event: tk.Event) -> None:
		self.current_choice = self.choice.get()

	def set_status(self, text: str) -> None:
		self.external_status_active = True
		self.status_text.set(text)
		self.status_label.config(foreground="red" if text.lower() == "recording" else "black")

	def update_status(self, text: str) -> None:
		self.root.after(0, self.set_status, text)


def main() -> None:
	root = tk.Tk()
	DataCollectionApp(root)
	root.mainloop()


if __name__ == "__main__":
	main()
