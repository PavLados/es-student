"""Слушает Raspberry Pi Pico десять секунд и сохраняет реальные строки USB COM."""

import sys
import time
from datetime import datetime
from pathlib import Path

import serial
from serial.tools import list_ports

VENDOR_ID = 0x2E8A
PRODUCT_ID = 0x000A
TASK = "1.3.1"
PROJECT = "131-hello-usb"
LOG_PATH = Path(__file__).resolve().with_name("device-1-3-1.log")
DURATION_S = 10


def find_board():
    boards = [
        port for port in list_ports.comports()
        if port.vid == VENDOR_ID and port.pid == PRODUCT_ID
    ]
    if len(boards) > 1:
        raise RuntimeError("Найдено несколько Pico. Оставьте подключённой одну плату.")
    if not boards:
        raise RuntimeError("Плата не найдена. Проверьте кабель и запишите прошивку задания.")
    return boards[0]


def listen(board):
    lines = []
    pending = b""
    with serial.Serial(board.device, timeout=1) as port:
        time.sleep(0.2)
        port.reset_input_buffer()
        started_at = datetime.now().astimezone()
        started = time.monotonic()
        while True:
            remaining = DURATION_S - (time.monotonic() - started)
            if remaining <= 0:
                break
            port.timeout = min(1, remaining)
            pending += port.readline()
            if pending.endswith(b"\n"):
                line = pending.decode("ascii", "replace").rstrip("\r\n")
                lines.append((time.monotonic() - started, line))
                pending = b""
    return started_at, lines


def write_log(board, started_at, lines):
    with LOG_PATH.open("w", encoding="utf-8") as log:
        log.write("задание: " + TASK + "\n")
        log.write("проект: " + PROJECT + "\n")
        log.write("устройство: %04x:%04x\n" % (board.vid, board.pid))
        log.write("серийный номер: " + str(board.serial_number) + "\n")
        log.write("порт: " + board.device + "\n")
        log.write("начало: " + started_at.isoformat(timespec="seconds") + "\n")
        for moment, line in lines:
            log.write("%8.3f <-- %s\n" % (moment, line))
        log.write("итог: принято строк %d за %.1f с\n" % (len(lines), DURATION_S))


def main():
    try:
        board = find_board()
        print("Плата на порту %s, слушаю %d секунд" % (board.device, DURATION_S))
        started_at, lines = listen(board)
        write_log(board, started_at, lines)
    except (OSError, serial.SerialException, RuntimeError) as error:
        print(str(error), file=sys.stderr)
        return 1
    print("Принято строк: %d, лог записан в %s" % (len(lines), LOG_PATH))
    if not lines or any(line != "Hello, world!" for _, line in lines):
        print("Проверка не пройдена: ожидались строки Hello, world!", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
