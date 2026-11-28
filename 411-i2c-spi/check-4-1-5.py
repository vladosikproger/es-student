"""Local check for practice 4.1.5; records actual USB replies only."""
import argparse
import re
import sys
import time
from pathlib import Path

repo = Path(__file__).resolve().parent.parent
for candidate in (
    repo / '331-uart' / 'Lib' / 'site-packages',
    repo / '331-uart' / 'Lib',
    Path.home() / 'pico-python-libs',
):
    if candidate.is_dir():
        sys.path.insert(0, str(candidate))
try:
    import serial
    from serial.tools import list_ports
except ImportError:
    raise SystemExit('Не найден pyserial. Используй прежнюю настройку PYTHONPATH для 4.1.2.')

def find_pico(port_name):
    matches = [p for p in list_ports.comports()
               if p.vid == 0x2E8A and p.pid == 0x000A]
    if port_name:
        matches = [p for p in matches if p.device.upper() == port_name.upper()]
    if len(matches) != 1:
        raise RuntimeError(f'Нужна одна Pico с USB CDC, найдено {len(matches)}. '
                           'При необходимости используй --port COM3.')
    return matches[0]



def exchange(port, log, command, expected):
    def record(line):
        print(line)
        log.write(f'{time.monotonic():.3f} {line}' + '\n')
        log.flush()

    record('--> ' + command)
    port.write((command + '\r').encode('ascii'))
    port.flush()
    deadline = time.monotonic() + 5
    pending = b''
    found = set()
    while time.monotonic() < deadline:
        pending += port.read(512)
        while b'\n' in pending:
            raw, pending = pending.split(b'\n', 1)
            line = raw.decode('utf-8', 'replace').strip().replace('\r', '')
            if not line:
                continue
            record('<-- ' + line)
            for i, pattern in enumerate(expected):
                if re.fullmatch(pattern, line, re.IGNORECASE):
                    found.add(i)
        if len(found) == len(expected):
            return
    raise RuntimeError('Нет ожидаемого ответа на ' + command + ': ' +
                       ', '.join(p for i, p in enumerate(expected) if i not in found))


def main():
    parser = argparse.ArgumentParser(description='Проверка I2C / SPI 4.1.5')
    parser.add_argument('--port', help='например COM3')
    parser.add_argument('--address', type=lambda s: int(s, 0),
                        choices=(0x76, 0x77), default=0x76)
    args = parser.parse_args()
    board = find_pico(args.port)
    path = Path(__file__).resolve().with_name('device-4-1-5.log')
    print('Плата:', board.device)
    with serial.Serial(board.device, 115200, timeout=0.15, write_timeout=2) as port, \
            path.open('w', encoding='utf-8', newline='\n') as log:
        if not board.serial_number or not re.fullmatch(r'[0-9A-Fa-f]{8,}', board.serial_number):
            raise RuntimeError('Плата не сообщила корректный серийный номер USB')
        log.write('задание: 4.1.5\nпроект: 411-i2c-spi\n')
        log.write(f'устройство: {board.vid:04x}:{board.pid:04x}\n')
        log.write(f'серийный номер: {board.serial_number}\n')
        log.flush()
        time.sleep(1)
        port.reset_input_buffer()
        exchange(port, log, 'help', [
            r'help\s+list of commands',
            r'i2c_write_reg\s+<address> <register> <value>',
            r'i2c_read_reg\s+<address> <register>',
            r'spi_write\s+<cs> <command> <value>',
            r'spi_read\s+<cs> <command> \[pause_us\]',
        ])
        address = f'0x{args.address:02X}'
        exchange(port, log, f'i2c_read_reg {address} 0xD0',
                 [f'i2c: addr {address} reg 0xD0 value 0x60'])
        exchange(port, log, 'i2c_read_reg 0x43 0x01',
                 ['error: i2c transfer'])
        exchange(port, log, 'spi_write 0x01 0x00 0x65',
                 ['spi: cs 0x01 command 0x00 sent 0x65'])
        exchange(port, log, 'i2c_read_reg 0x42 0x01',
                 ['i2c: addr 0x42 reg 0x01 value 0x01'])
        time.sleep(1)
        exchange(port, log, 'i2c_write_reg 0x42 0x01 0x00',
                 ['i2c: addr 0x42 reg 0x01 sent 0x00'])
        exchange(port, log, 'spi_read 0x01 0x81 0x64',
                 ['spi: cs 0x01 command 0x81 value 0x00'])
        time.sleep(1)
        exchange(port, log, 'i2c_write_reg 0x42 0x00 0x65',
                 ['i2c: addr 0x42 reg 0x00 sent 0x65'])
        exchange(port, log, 'spi_read 0x01 0x81 0x64',
                 ['spi: cs 0x01 command 0x81 value 0x01'])
        time.sleep(1)
        # Leave the LED off after the required checks.
        exchange(port, log, 'i2c_write_reg 0x42 0x01 0x00',
                 ['i2c: addr 0x42 reg 0x01 sent 0x00'])
        exchange(port, log, 'spi_read 0x01 0x81 0x64',
                 ['spi: cs 0x01 command 0x81 value 0x00'])
    print('Обмен записан в', path.name)
    print('ПРОВЕРКА ПРОЙДЕНА')


if __name__ == '__main__':
    try:
        main()
    except (RuntimeError, serial.SerialException, OSError) as error:
        print('ПРОВЕРКА НЕ ПРОЙДЕНА:', error, file=sys.stderr)
        sys.exit(1)
