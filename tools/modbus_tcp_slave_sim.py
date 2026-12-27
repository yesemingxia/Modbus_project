import argparse
import socket


def hexs(b):
    return " ".join("%02X" % x for x in b)


def exception_resp(frame, code):
    trans = frame[0:2]
    unit = frame[6:7]
    func = frame[7]
    pdu = bytes([0x80 | func, code])
    return trans + b"\x00\x00" + (1 + len(pdu)).to_bytes(2, "big") + unit + pdu


def handle(frame, regs, mode):
    trans = frame[0:2]
    unit = frame[6:7]
    func = frame[7]
    if mode == "silent":
        return None
    if mode == "exception":
        return exception_resp(frame, 0x02)
    if func == 0x03:
        if len(frame) < 12:
            return exception_resp(frame, 0x03)
        start = int.from_bytes(frame[8:10], "big")
        count = int.from_bytes(frame[10:12], "big")
        if count < 1 or count > 125 or start + count > len(regs):
            return exception_resp(frame, 0x02)
        payload = b"".join(v.to_bytes(2, "big") for v in regs[start:start + count])
        pdu = bytes([0x03, len(payload)]) + payload
        return trans + b"\x00\x00" + (1 + len(pdu)).to_bytes(2, "big") + unit + pdu
    if func == 0x06:
        if len(frame) < 12:
            return exception_resp(frame, 0x03)
        addr = int.from_bytes(frame[8:10], "big")
        value = int.from_bytes(frame[10:12], "big")
        if addr >= len(regs):
            return exception_resp(frame, 0x02)
        regs[addr] = value
        return frame
    return exception_resp(frame, 0x01)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, default=5020)
    ap.add_argument("--mode", choices=["normal", "exception", "silent"], default="normal")
    args = ap.parse_args()

    regs = [250, 1000, 1, 0]

    srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind((args.host, args.port))
    srv.listen(1)
    print("Modbus TCP slave sim started: %s:%d, mode=%s (Ctrl+C to stop)" % (args.host, args.port, args.mode), flush=True)
    print("Holding registers: " + " / ".join(str(v) for v in regs), flush=True)

    try:
        while True:
            conn, peer = srv.accept()
            print("%s client connected: %s:%d" % (stamp(), peer[0], peer[1]), flush=True)
            buf = b""
            try:
                while True:
                    data = conn.recv(4096)
                    if not data:
                        break
                    buf += data
                    print("%s RX %s" % (stamp(), hexs(data)), flush=True)
                    while len(buf) >= 6:
                        length = int.from_bytes(buf[4:6], "big")
                        total = 6 + length
                        if len(buf) < total:
                            break
                        frame = buf[:total]
                        buf = buf[total:]
                        resp = handle(frame, regs, args.mode)
                        if resp:
                            conn.sendall(resp)
                            print("%s TX %s" % (stamp(), hexs(resp)), flush=True)
                            if resp == frame and len(frame) >= 8 and frame[7] == 0x06:
                                print("%s regs: %s" % (stamp(), " / ".join(str(v) for v in regs)), flush=True)
            except (ConnectionResetError, BrokenPipeError):
                pass
            finally:
                conn.close()
            print("%s client disconnected" % stamp(), flush=True)
    except KeyboardInterrupt:
        pass
    finally:
        srv.close()
        print("slave sim stopped", flush=True)


def stamp():
    import time
    return time.strftime("%H:%M:%S")


if __name__ == "__main__":
    main()