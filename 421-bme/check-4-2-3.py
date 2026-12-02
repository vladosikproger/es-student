"""4.2.3: read compensated T/P/RH on a real BME280 and save a truthful USB log.

Usage: py -3 check-4-2-3.py [--address 0x76|0x77] [--port COM3]
Requires pyserial (set PYTHONPATH if it was installed in an external directory).
Reboot Pico before the test to check the NOT_INITIALIZED state.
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
    raise SystemExit("Не найден pyserial; добавь его папку в PYTHONPATH")

OUTPUT = Path(__file__).with_name("device-4-2-3.log")
VID, PID = 0x2E8A, 0x000A
MEASURE_FORMAT = r"BME280_OK -?\d+\.\d{2} °C, \d+ Pa, \d+\.\d{3} %RH"


def locate_pico(port_name=None):
    ports = list(list_ports.comports())
    if port_name is not None:
        matches = [p for p in ports if p.device.lower() == port_name.lower()]
        if len(matches) != 1:
            raise RuntimeError("Порт {} не обнаружен; проверь подключение Pico".format(port_name))
        return matches[0]
    matches = [p for p in ports if p.vid == VID and p.pid == PID]
    if len(matches) != 1:
        raise RuntimeError("Найдено устройств Pico: {}; укажи --port COM3".format(len(matches)))
    return matches[0]


class Terminal:
    def __init__(self, stream):
        self.stream = stream
        self.start = time.monotonic()
        self.log = []

    def line(self, direction, message):
        line = "{:9.3f} {} {}".format(time.monotonic() - self.start,
                                     direction, message)
        self.log.append(line)
        print(line)

    def command(self, message, expected, timeout=5.0):
        self.stream.reset_input_buffer()
        self.line("-->", message)
        self.stream.write((message + "\r").encode("ascii"))
        self.stream.flush()
        deadline = time.monotonic() + timeout
        pending = ""
        while time.monotonic() < deadline:
            chunk = self.stream.read(512)
            if not chunk:
                continue
            pending += chunk.decode("utf-8", errors="replace")
            while "\n" in pending:
                raw, pending = pending.split("\n", 1)
                line = raw.replace("\r", "").strip()
                if not line:
                    continue
                self.line("<--", line)
                if re.fullmatch(expected, line):
                    return line
                if line.startswith("BME280_"):
                    raise RuntimeError(
                        "На {!r} ожидался {}, получен {!r}".format(
                            message, expected, line))
        raise TimeoutError("Нет ожидаемого ответа на {!r}: {}".format(message, expected))


def validate_sample(answer):
    match = re.fullmatch(
        r"BME280_OK (-?\d+\.\d{2}) °C, (\d+) Pa, (\d+\.\d{3}) %RH", answer)
    if not match:
        raise RuntimeError("Неверный формат измерения: " + answer)
    temp, pressure, humidity = map(float, match.groups())
    # Check the physical ranges supported by BME280, not a guessed room value.
    if not (-40 <= temp <= 85 and 30000 <= pressure <= 110000 and
            0 <= humidity <= 100):
        raise RuntimeError("Некорректные физические величины: " + answer)


def main():
    parser = argparse.ArgumentParser(description="Проверка 4.2.3")
    parser.add_argument("--address", choices=("0x76", "0x77"), default="0x76")
    parser.add_argument("--port", help="Последовательный порт, например COM3")
    args = parser.parse_args()
    board = locate_pico(args.port)
    serial_number = (board.serial_number or "").strip()
    if not re.fullmatch(r"[0-9a-fA-F]{8,}", serial_number):
        raise RuntimeError("Не удалось определить серийный номер Pico")
    bad_address = "0x77" if args.address == "0x76" else "0x76"

    with serial.Serial(board.device, 115200, timeout=0.12, write_timeout=2) as stream:
        time.sleep(1.1)
        stream.reset_input_buffer()
        terminal = Terminal(stream)
        terminal.command("measure", r"BME280_NOT_INITIALIZED")
        terminal.command("bme_init " + args.address, r"BME280_OK")
        validate_sample(terminal.command("measure", MEASURE_FORMAT))
        terminal.command("bme_init " + bad_address, r"BME280_IO_ERROR")
        terminal.command("measure", r"BME280_NOT_INITIALIZED")
        terminal.command("bme_init " + args.address, r"BME280_OK")
        validate_sample(terminal.command("measure", MEASURE_FORMAT))

    header = [
        "задание: 4.2.3",
        "проект: 421-bme",
        "устройство: {:04x}:{:04x}".format(board.vid or VID, board.pid or PID),
        "серийный номер: " + serial_number,
        "порт: " + board.device,
        "начало: " + datetime.now().isoformat(timespec="seconds"),
    ]
    OUTPUT.write_text("\n".join(header + terminal.log) + "\n", encoding="utf-8")
    print("Проверка 4.2.3 пройдена")
    print("Обмен записан в device-4-2-3.log")


if __name__ == "__main__":
    try:
        main()
    except (RuntimeError, TimeoutError, serial.SerialException) as exc:
        print("ПРОВЕРКА НЕ ПРОЙДЕНА:", exc, file=sys.stderr)
        sys.exit(1)
