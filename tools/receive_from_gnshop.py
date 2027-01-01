#!/usr/bin/env python3
import argparse
import hashlib
import socket
import struct
import threading
import time
from pathlib import Path

PORT = 5000
BEACON_PORT = 5001
FORBIDDEN = set('/\\:*?"<>|')


def announce(name, stop):
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as udp:
        udp.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
        while not stop.is_set():
            try:
                udp.sendto(f"GNSHOP1|{name}".encode("ascii"), ("255.255.255.255", BEACON_PORT))
            except OSError:
                pass
            time.sleep(1)


def safe_name(name):
    return (5 <= len(name) < 64 and name.lower().endswith((".nds", ".sav")) and not name.startswith(".")
            and ".." not in name and not FORBIDDEN & set(name) and all(32 <= ord(c) <= 126 for c in name))


def receive(connection, folder):
    stream = connection.makefile("rb")
    magic, version, flags, name_length, size, expected = struct.unpack("<4sBBHI32s", stream.read(44))
    name = stream.read(name_length).decode("ascii", "replace")
    if magic != b"GNSH" or version != 1 or not safe_name(name) or not size:
        connection.sendall(b"\x02")
        return f"rechazado: {name!r}"
    connection.sendall(b"\x00")
    part = folder / f"{name}.part"
    digest = hashlib.sha256()
    left = size
    with part.open("wb") as output:
        while left and (chunk := stream.read(min(left, 16384))):
            output.write(chunk)
            digest.update(chunk)
            left -= len(chunk)
    if left or (flags & 1 and digest.digest() != expected):
        part.unlink()
        if not left:
            connection.sendall(b"\x06")
        return "fallido: incompleto o SHA-256 distinto"
    part.replace(folder / name)
    connection.sendall(b"\x00")
    return f"recibido: {folder / name} ({size} bytes)"


def main():
    parser = argparse.ArgumentParser(description="Simula una DSi receptora de GNShop")
    parser.add_argument("--folder", type=Path, default=Path("received"))
    parser.add_argument("--name", default="PC")
    arguments = parser.parse_args()
    arguments.folder.mkdir(parents=True, exist_ok=True)
    stop = threading.Event()
    threading.Thread(target=announce, args=(arguments.name, stop), daemon=True).start()
    with socket.create_server(("", PORT)) as server:
        server.settimeout(1)
        print(f"Esperando en el puerto {PORT}. Ctrl+C para salir.")
        try:
            while True:
                try:
                    connection, address = server.accept()
                except TimeoutError:
                    continue
                with connection:
                    connection.settimeout(30)
                    try:
                        print(address[0], receive(connection, arguments.folder))
                    except (OSError, struct.error) as error:
                        print(address[0], f"error: {error}")
        except KeyboardInterrupt:
            stop.set()


if __name__ == "__main__":
    main()
