"""Local UDP endpoints for the Skirmball lab when WSL starts without a network adapter."""
import os
import selectors
import socket
import struct
import sys

HEADER = struct.Struct("!BH")
ECHO = 255
BUFFER_LIMIT = 256 * 1024


def run(port: int = 17777) -> None:
    if not 1 <= port <= 65535:
        raise ValueError("Invalid referee port")
    referee = ("127.0.0.1", port)
    sockets: dict[int, socket.socket] = {}
    incoming = bytearray()
    outgoing = bytearray()
    drops = 0
    with selectors.DefaultSelector() as selector:
        selector.register(0, selectors.EVENT_READ, "input")
        os.set_blocking(1, False)

        def post(seat: int, data: bytes) -> None:
            nonlocal drops
            if len(outgoing) + HEADER.size + len(data) > BUFFER_LIMIT:
                drops += 1
                return
            if not outgoing:
                selector.register(1, selectors.EVENT_WRITE, "output")
            outgoing.extend(HEADER.pack(seat, len(data)))
            outgoing.extend(data)

        try:
            while True:
                for key, _ in selector.select():
                    if key.data == "input":
                        chunk = os.read(0, 65536)
                        if not chunk:
                            return
                        incoming.extend(chunk)
                        while len(incoming) >= HEADER.size:
                            seat, size = HEADER.unpack_from(incoming)
                            end = HEADER.size + size
                            if len(incoming) < end:
                                break
                            data = bytes(incoming[HEADER.size:end])
                            del incoming[:end]
                            if seat == ECHO:
                                post(seat, data)
                                continue
                            if seat >= 8 or size > 65507:
                                raise ValueError("Invalid local game datagram")
                            if seat not in sockets:
                                endpoint = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
                                endpoint.bind(("127.0.0.1", 0))
                                endpoint.connect(referee)
                                endpoint.setblocking(False)
                                sockets[seat] = endpoint
                                selector.register(endpoint, selectors.EVENT_READ, seat)
                            try:
                                sockets[seat].send(data)
                            except (BlockingIOError, ConnectionRefusedError):
                                drops += 1
                    elif key.data == "output":
                        try:
                            delivered = os.write(1, outgoing)
                        except BlockingIOError:
                            continue
                        del outgoing[:delivered]
                        if not outgoing:
                            selector.unregister(1)
                    else:
                        seat = int(key.data)
                        try:
                            post(seat, sockets[seat].recv(65535))
                        except (BlockingIOError, ConnectionRefusedError):
                            continue
        finally:
            for endpoint in sockets.values():
                endpoint.close()
            print(f"relay_drops={drops}", file=sys.stderr)


if __name__ == "__main__":
    run(int(sys.argv[1]) if len(sys.argv) > 1 else 17777)
