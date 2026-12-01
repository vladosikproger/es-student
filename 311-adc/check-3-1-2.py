# Задание 3.1.2: спрашивает у платы паспорт, трижды температуру кристалла и напряжение на входе АЦП,
# записывает обмен в файл device-3-1-2.log.

import argparse
import time
from datetime import datetime

import serial
from serial.tools import list_ports

VENDOR_ID = 0x2E8A
PRODUCT_ID = 0x000A

TASK = "3.1.2"
PROJECT = "311-adc"
LOG_NAME = "device-3-1-2.log"
BACKSPACE = "\x7f"
# Кадр команды и сколько секунд слушать ответ.
STEPS = [
    ("\r", 0.5),
    ("help\r", 1.5),
    ("info\r", 1),
    ("get_temp\r", 1),
    ("get_temp\r", 1),
    ("get_temp\r", 1),
    ("get_voltage\r", 1),
]


def find_board(selected_port=None):
    for port in list_ports.comports():
        if selected_port:
            if port.device.lower() == selected_port.lower():
                return port
        elif port.vid == VENDOR_ID and port.pid == PRODUCT_ID:
            return port
    return None


def printable(text):
    return text.replace(BACKSPACE, "<BS>").replace("\b", "<BS>").replace("\r", "").replace("\n", "")


def talk(board):
    exchange = []
    with serial.Serial(board.device, timeout=0.05) as port:
        time.sleep(0.2)
        port.reset_input_buffer()
        started = time.monotonic()
        received = ""
        for frame, listen_s in STEPS:
            port.write(frame.encode("ascii"))
            exchange.append((time.monotonic() - started, "-->", printable(frame)))
            deadline = time.monotonic() + listen_s
            while time.monotonic() < deadline:
                received += port.read(256).decode("ascii", "replace")
                while "\n" in received:
                    line, received = received.split("\n", 1)
                    line = printable(line).strip()
                    if line:
                        exchange.append((time.monotonic() - started, "<--", line))
                        print(line, end="\r\n")
    return exchange


def write_log(board, exchange):
    with open(LOG_NAME, "w", encoding="utf-8") as log:
        log.write("задание: " + TASK + "\n")
        log.write("проект: " + PROJECT + "\n")
        log.write("устройство: %04x:%04x\n" % (board.vid, board.pid))
        log.write("серийный номер: " + str(board.serial_number) + "\n")
        log.write("порт: " + board.device + "\n")
        log.write("начало: " + datetime.now().isoformat(timespec="seconds") + "\n")
        for moment, direction, text in exchange:
            log.write("%8.3f %s %s\n" % (moment, direction, text))
        answers = len(exchange) - len(STEPS)
        log.write("итог: отправлено кадров %d, принято строк %d\n" % (len(STEPS), answers))


def check_exchange(exchange):
    replies = [message for _, direction, message in exchange if direction == "<--"]
    # Ищем именно строки справки, а не только эхо команды help.
    for name in ("help", "info", "uptime"):
        if not any(line.startswith(name + " ") for line in replies):
            raise RuntimeError("В справке отсутствует базовая команда: " + name)
    temperatures = [line for line in replies if line.startswith("temp: ")]
    voltages = [line for line in replies if line.startswith("voltage: ")]
    if len(temperatures) < 3 or not voltages:
        raise RuntimeError("Получено недостаточно ответов get_temp/get_voltage. Проверь прошивку 311-adc.")


def main():
    parser = argparse.ArgumentParser(description="Проверка 3.1.2 и запись реального USB-обмена")
    parser.add_argument("--port", help="COM-порт платы, например COM3")
    args = parser.parse_args()

    board = find_board(args.port)
    if board is None:
        raise SystemExit("Плата не найдена. Проверь USB и порт через py -3 -m serial.tools.list_ports -v")
    print("Плата на порту " + board.device + ", отправляю кадры")
    exchange = talk(board)
    try:
        check_exchange(exchange)
    except RuntimeError as exc:
        raise SystemExit("ПРОВЕРКА НЕ ПРОЙДЕНА: " + str(exc))
    write_log(board, exchange)
    print("Проверка 3.1.2 пройдена")
    print("Обмен записан в " + LOG_NAME)


if __name__ == "__main__":
    main()
