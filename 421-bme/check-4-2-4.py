"""Проверка 4.2.4: периодическая телеметрия BME280 через USB.

Проверяет периоды 1000/2000 мс, ответы между строками TM, повторные
попытки при неправильном адресе, восстановление и остановку вывода.
Записывает только реальный USB-обмен с Raspberry Pi Pico.

Пример: py -3 check-4-2-4.py --port COM3 [--address 0x76|0x77]
Зависимость: pyserial (если установлена отдельно, задайте PYTHONPATH).
Перед запуском перезапустите Pico без BOOTSEL и закройте другие терминалы.
"""
import argparse
import codecs
import re
import sys
import time
from datetime import datetime
from pathlib import Path

try:
    import serial
    from serial.tools import list_ports
except ImportError:
    raise SystemExit("Не найден pyserial; укажите папку pyserial в PYTHONPATH")

OUTPUT = Path(__file__).with_name("device-4-2-4.log")
VID, PID = 0x2E8A, 0x000A
MEASURE = r"BME280_OK -?\d+\.\d{2} °C, \d+ Pa, \d+\.\d{3} %RH"


def locate_pico(port_name):
    ports = list(list_ports.comports())
    if port_name is not None:
        found = [p for p in ports if p.device.lower() == port_name.lower()]
        if len(found) != 1:
            raise RuntimeError("Порт {} не обнаружен".format(port_name))
        return found[0]
    found = [p for p in ports if p.vid == VID and p.pid == PID]
    if len(found) != 1:
        raise RuntimeError("Найдено Pico: {}; укажи --port COM3".format(len(found)))
    return found[0]


class Terminal:
    def __init__(self, stream):
        self.stream = stream
        self.start = time.monotonic()
        self.log = []
        self.pending = ""
        self.decoded = codecs.getincrementaldecoder("utf-8")("replace")
        self.lines = []

    def record(self, direction, value):
        t = time.monotonic() - self.start
        line = "{:9.3f} {} {}".format(t, direction, value)
        self.log.append(line)
        print(line, flush=True)
        return t

    def read_line(self, timeout):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if self.lines:
                line = self.lines.pop(0)
                if line:
                    return self.record("<--", line), line
            chunk = self.stream.read(512)
            if not chunk:
                continue
            self.pending += self.decoded.decode(chunk)
            while "\n" in self.pending:
                line, self.pending = self.pending.split("\n", 1)
                self.lines.append(line.replace("\r", "").strip())
        if self.lines:
            line = self.lines.pop(0)
            if line:
                return self.record("<--", line), line
        return None

    def expect(self, expression, timeout, description, tm_only=False):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            item = self.read_line(min(0.3, max(0, deadline - time.monotonic())))
            if item is None:
                continue
            timestamp, line = item
            if re.fullmatch(expression, line):
                return timestamp, line
            if line.startswith("TM "):
                if tm_only:
                    raise RuntimeError("Вместо {} получено: {}".format(description, line))
                # Телеметрия может прийти одновременно с ответом на команду.
                continue
            if not tm_only and line.startswith("BME280_"):
                raise RuntimeError("Вместо {} получено: {}".format(description, line))
        raise TimeoutError("Не получен ответ: {}".format(description))

    def command(self, text, expected=r"BME280_OK", timeout=2.0):
        self.record("-->", text)
        self.stream.write((text + "\r").encode("ascii"))
        self.stream.flush()
        return self.expect(expected, timeout, text)

    def tm(self, good, timeout=3.0):
        expected = "TM " + (MEASURE if good else "BME280_IO_ERROR")
        t, line = self.expect(expected, timeout, "строка TM", tm_only=True)
        if good:
            validate_sample(line[3:])
        return t

    def ensure_no_tm(self, duration):
        deadline = time.monotonic() + duration
        while time.monotonic() < deadline:
            item = self.read_line(min(0.2, max(0, deadline - time.monotonic())))
            if item is not None and item[1].startswith("TM "):
                raise RuntimeError("Опрос должен быть выключен: " + item[1])


def validate_sample(answer):
    match = re.fullmatch(
        r"BME280_OK (-?\d+\.\d{2}) °C, (\d+) Pa, (\d+\.\d{3}) %RH",
        answer,
    )
    if match is None:
        raise RuntimeError("Неверный формат измерения: " + answer)
    temp, pressure, humidity = map(float, match.groups())
    if not (-40 <= temp <= 85 and 30000 <= pressure <= 110000 and
            0 <= humidity <= 100):
        raise RuntimeError("Значения вне диапазона BME280: " + answer)


def assert_interval(before, after, expected):
    delta = after - before
    if abs(delta - expected) > 0.35:
        raise RuntimeError(
            "Период {:.3f} с, требуется {:.3f} ± 0.350 с".format(
                delta, expected))


def main():
    parser = argparse.ArgumentParser(description="Проверка телеметрии 4.2.4")
    parser.add_argument("--address", choices=("0x76", "0x77"), default="0x76")
    parser.add_argument("--port", help="COM-порт Pico, например COM3")
    args = parser.parse_args()
    board = locate_pico(args.port)
    serial_number = (board.serial_number or "").strip()
    if not re.fullmatch(r"[0-9A-Fa-f]{8,}", serial_number):
        raise RuntimeError("Не удалось определить серийный номер Pico")

    bad_address = "0x77" if args.address == "0x76" else "0x76"

    with serial.Serial(board.device, 115200, timeout=0.05, write_timeout=2) as stream:
        time.sleep(1.1)
        stream.reset_input_buffer()  # Только один раз, до начала опыта.
        terminal = Terminal(stream)
        terminal.ensure_no_tm(1.15)  # Сервер требует >= 1 с до первой команды.

        terminal.command("bme_init " + args.address)
        terminal.command("bme_tm 1000")
        first = terminal.tm(True, 2.0)
        terminal.command("bme_id")
        second = terminal.tm(True, 1.8)
        assert_interval(first, second, 1.0)

        _, _ = terminal.command("bme_tm 2000")
        third = terminal.tm(True, 3.0)
        terminal.command("bme_id")
        fourth = terminal.tm(True, 2.8)
        assert_interval(third, fourth, 2.0)

        terminal.command("bme_tm 1000")
        terminal.command("bme_init " + bad_address,
                         expected=r"BME280_IO_ERROR")
        error_one = terminal.tm(False, 2.0)
        error_two = terminal.tm(False, 1.8)
        assert_interval(error_one, error_two, 1.0)

        # Эти строки диагностики доказывают, что инициализация
        # действительно повторялась на каждом сроке после отказа.
        diagnostic_count = sum(
            "<-- Не удалось прочитать регистр ID" in line
            for line in terminal.log
        )
        if diagnostic_count < 3:  # Ручная init + две автоматические.
            raise RuntimeError("Нет диагностики повторных инициализаций")

        terminal.command("bme_init " + args.address)
        terminal.tm(True, 2.0)
        terminal.command("bme_tm 0")
        terminal.ensure_no_tm(2.25)
        _, measured = terminal.command("measure", MEASURE)
        validate_sample(measured)
        terminal.command("bme_tm 0")

    header = [
        "задание: 4.2.4",
        "проект: 421-bme",
        "устройство: {:04x}:{:04x}".format(board.vid or VID, board.pid or PID),
        "серийный номер: " + serial_number,
        "порт: " + board.device,
        "начало: " + datetime.now().isoformat(timespec="seconds"),
    ]
    OUTPUT.write_text("\n".join(header + terminal.log) + "\n", encoding="utf-8")
    print("Проверка 4.2.4 пройдена")
    print("Обмен записан в device-4-2-4.log")


if __name__ == "__main__":
    try:
        main()
    except (RuntimeError, TimeoutError, serial.SerialException) as exc:
        print("ПРОВЕРКА НЕ ПРОЙДЕНА:", exc, file=sys.stderr)
        sys.exit(1)
