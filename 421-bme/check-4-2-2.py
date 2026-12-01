"""4.2.2: real serial/I2C measurement; log is written only after success.

Usage: py -3 check-4-2-2.py [--address 0x76|0x77] [--port COM3]
Requires pyserial. Use PYTHONPATH if it was installed without pip.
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

OUTPUT = Path(__file__).with_name("device-4-2-2.log")
VID, PID = 0x2E8A, 0x000A


def locate_pico(port_name=None):
    ports = list(list_ports.comports())
    if port_name is not None:
        candidates = [p for p in ports if p.device.lower() == port_name.lower()]
        if len(candidates) != 1:
            raise RuntimeError("Порт {} не обнаружен; проверь COM-порт Pico".format(port_name))
        return candidates[0]
    candidates = [p for p in ports if p.vid == VID and p.pid == PID]
    if len(candidates) != 1:
        raise RuntimeError("Найдено устройств Pico: {}; задай --port COM3".format(len(candidates)))
    return candidates[0]


class Terminal:
    def __init__(self, stream):
        self.stream = stream
        self.start = time.monotonic()
        self.log = []

    def line(self, direction, message):
        line = "{:9.3f} {} {}".format(time.monotonic() - self.start, direction, message)
        self.log.append(line)
        print(line)

    def command(self, message, expected, timeout=4.0):
        """Return the matching response line; all exchange lines go to log."""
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
                    raise RuntimeError("Для {!r} ожидался {}, получен {!r}".format(
                        message, expected, line))
        raise TimeoutError("Нет ожидаемого ответа на {!r}: {}".format(message, expected))


def parse_bytes(answer, count):
    parts = answer.split()
    if len(parts) != count + 1 or parts[0] != "BME280_OK":
        raise RuntimeError("Неправильный ответ с байтами: " + answer)
    return [int(x, 16) for x in parts[1:]]


def main():
    parser = argparse.ArgumentParser(description="Проверка 4.2.2")
    parser.add_argument("--address", choices=("0x76", "0x77"), default="0x76")
    parser.add_argument("--port", help="Последовательный порт, например COM3")
    args = parser.parse_args()
    board = locate_pico(args.port)
    sn = (board.serial_number or "").strip()
    # Serial number in the log must come from the actual USB enumeration.
    if not re.fullmatch(r"[0-9a-fA-F]{8,}", sn):
        raise RuntimeError("Не удалось определить серийный номер Pico")

    with serial.Serial(board.device, 115200, timeout=0.12, write_timeout=2) as stream:
        time.sleep(1.1)
        stream.reset_input_buffer()
        tm = Terminal(stream)
        tm.command("bme_init " + args.address, r"BME280_OK")
        tm.command("write_reg 0xE0 0xB6", r"BME280_OK")
        for attempt in range(12):
            state = tm.command("read_regs 0xF3 1", r"BME280_OK 0x[0-9A-F]{2}")
            if int(state.split()[-1], 16) == 0:
                break
            time.sleep(0.005)
        else:
            raise RuntimeError("Датчик не завершил сброс (status != 0x00)")
        tm.command("write_reg 0xF2 0x01", r"BME280_OK")
        tm.command("write_reg 0xF4 0x25", r"BME280_OK")
        time.sleep(0.025)
        tm.command("read_regs 0xF3 2", r"BME280_OK 0x00 0x24")
        tm.command("read_regs 0xF4 1", r"BME280_OK 0x24")
        pat8 = r"BME280_OK(?: 0x[0-9A-F]{2}){8}"
        first = parse_bytes(tm.command("read_regs 0xF7 8", pat8), 8)
        second = parse_bytes(tm.command("read_regs 0xF7 8", pat8), 8)
        if first != second:
            raise RuntimeError("Повторное чтение без запуска измерения изменилось")
        if first == [0] * 8 or first == [255] * 8:
            raise RuntimeError("Блок данных не похож на измерение: " + repr(first))
        tm.command("bme_raw", r"BME280_BAD_ARGUMENT")
        tm.command("bme_init " + args.address, r"BME280_OK")
        answer = tm.command("bme_raw", r"BME280_OK [0-9]+ [0-9]+ [0-9]+")
        _, temp, press, hum = answer.split()
        if not (0 <= int(temp) < 2**20 and 0 <= int(press) < 2**20
                and 0 <= int(hum) < 2**16):
            raise RuntimeError("Отсчёты превышают размер разрядных полей")

    header = [
        "задание: 4.2.2",
        "проект: 421-bme",
        "устройство: {:04x}:{:04x}".format(board.vid or VID, board.pid or PID),
        "серийный номер: " + sn,
        "порт: " + board.device,
        "начало: " + datetime.now().isoformat(timespec="seconds"),
    ]
    OUTPUT.write_text("\n".join(header + tm.log) + "\n", encoding="utf-8")
    print("Проверка 4.2.2 пройдена")
    print("Обмен записан в device-4-2-2.log")


if __name__ == "__main__":
    try:
        main()
    except (RuntimeError, TimeoutError, serial.SerialException) as exc:
        print("ПРОВЕРКА НЕ ПРОЙДЕНА:", exc, file=sys.stderr)
        sys.exit(1)
