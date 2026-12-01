"""Stage 4.2.1: verify real USB/I2C exchange; write a log only on success.

Run: py -3 check-4-2-1.py [--address 0x76|0x77] [--port COM3]
Requires: pyserial, real RP2040 Pico flashed with 421_bme.uf2.
"""
import argparse
import re
import sys
import time
from datetime import datetime
from pathlib import Path

try:
    import serial
    from serial.tools import list_ports
except ImportError:
    raise SystemExit("Не найден pyserial; используй Python с библиотекой из практики 4.1")

OUTPUT = Path(__file__).with_name("device-4-2-1.log")
VID, PID = 0x2E8A, 0x000A


def locate_pico(port_name=None):
    boards = [p for p in list_ports.comports() if p.vid == VID and p.pid == PID]
    if port_name:
        boards = [p for p in boards if p.device.lower() == port_name.lower()]
    if len(boards) != 1:
        raise RuntimeError(f"Найдено устройств Pico: {len(boards)}; уточни порт через --port COM3")
    return boards[0]


class Terminal:
    def __init__(self, stream):
        self.stream = stream
        self.start = time.monotonic()
        self.log = []

    def line(self, direction, message):
        line = f"{time.monotonic() - self.start:9.3f} {direction} {message}"
        self.log.append(line)
        print(line)

    def command(self, message, expected, timeout=4.0):
        """Send one command, collect all echoes/diagnostics until exact reply."""
        self.stream.reset_input_buffer()
        self.line("-->", message)
        self.stream.write((message + "\r").encode("ascii"))
        self.stream.flush()
        deadline = time.monotonic() + timeout
        buffer = ""
        while time.monotonic() < deadline:
            chunk = self.stream.read(512)
            if not chunk:
                continue
            buffer += chunk.decode("utf-8", errors="replace")
            while "\n" in buffer:
                raw, buffer = buffer.split("\n", 1)
                line = raw.replace("\r", "").strip()
                if not line:
                    continue
                self.line("<--", line)
                if line == expected:
                    return
                if line.startswith("BME280_") and line != expected:
                    raise RuntimeError(f"Команда {message}: ожидали {expected!r}, получили {line!r}")
        raise TimeoutError(f"Команда {message}: нет ответа {expected!r}")


def main():
    parser = argparse.ArgumentParser(description="Аппаратная проверка 4.2.1")
    parser.add_argument("--address", default="0x76", choices=("0x76", "0x77"))
    parser.add_argument("--port", help="Порт USB CDC, например COM3")
    args = parser.parse_args()
    good = args.address
    bad = "0x77" if good == "0x76" else "0x76"
    board = locate_pico(args.port)
    sn = (board.serial_number or "").strip()
    if not re.fullmatch(r"[0-9a-fA-F]{8,}", sn):
        raise RuntimeError("Не удалось определить серийный номер Pico")

    with serial.Serial(board.device, 115200, timeout=0.12, write_timeout=2) as stream:
        # Reset Pico by unplugging/replugging before this script.
        time.sleep(1.1)
        stream.reset_input_buffer()
        tm = Terminal(stream)
        tm.command("bme_id", "BME280_NOT_INITIALIZED")
        tm.command("read_regs 0xD0 1", "BME280_NOT_INITIALIZED")
        tm.command(f"bme_init {good}", "BME280_OK")
        tm.command("bme_id", "BME280_OK")
        tm.command("read_regs 0xD0 1", "BME280_OK 0x60")
        tm.command(f"bme_init {bad}", "BME280_IO_ERROR")
        tm.command("read_regs 0xD0 1", "BME280_NOT_INITIALIZED")
        tm.command(f"bme_init {good}", "BME280_OK")
        tm.command("read_regs 0xD0 1", "BME280_OK 0x60")

    header = [
        "задание: 4.2.1",
        "проект: 421-bme",
        "устройство: 2e8a:000a",
        "серийный номер: " + sn,
        "порт: " + board.device,
        "начало: " + datetime.now().isoformat(timespec="seconds"),
    ]
    tm.line("", "Проверка 4.2.1 пройдена")
    OUTPUT.write_text("\n".join(header + tm.log) + "\n", encoding="utf-8")
    print("Проверка 4.2.1 пройдена")
    print("Обмен записан в device-4-2-1.log")


if __name__ == "__main__":
    try:
        main()
    except (RuntimeError, TimeoutError, serial.SerialException) as exc:
        print("ПРОВЕРКА НЕ ПРОЙДЕНА:", exc, file=sys.stderr)
        sys.exit(1)
