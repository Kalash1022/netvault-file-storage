#!/usr/bin/env python3
"""Optional Windows TCP relay: expose a localhost-only WSL port on the LAN.

TLS terminates in the C server. This relay only copies encrypted TCP bytes.
Run manually: py scripts/lan_bridge.py --listen-port 5501 --target-port 5500
"""
import argparse
import select
import socket
import threading


def relay(source, target_host, target_port, slots):
    target = None
    try:
        target = socket.create_connection((target_host, target_port), timeout=10)
        source.settimeout(10)
        target.settimeout(10)
        while True:
            readable, _, _ = select.select([source, target], [], [], 300)
            if not readable:
                break
            for incoming in readable:
                block = incoming.recv(65536)
                if not block:
                    return
                outgoing = target if incoming is source else source
                outgoing.sendall(block)
    except OSError:
        pass
    finally:
        for sock in (source, target):
            if sock:
                try:
                    sock.shutdown(socket.SHUT_RDWR)
                except OSError:
                    pass
                sock.close()
        slots.release()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--listen-host", default="0.0.0.0")
    parser.add_argument("--listen-port", type=int, default=5501)
    parser.add_argument("--target-host", default="127.0.0.1")
    parser.add_argument("--target-port", type=int, default=5500)
    args = parser.parse_args()
    for port in (args.listen_port, args.target_port):
        if not 1 <= port <= 65535:
            parser.error("Ports must be between 1 and 65535")
    slots = threading.BoundedSemaphore(64)
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as listener:
        listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        listener.bind((args.listen_host, args.listen_port))
        listener.listen(32)
        print(f"TCP relay {args.listen_host}:{args.listen_port} -> {args.target_host}:{args.target_port}", flush=True)
        print("TLS remains end-to-end with the C server. Ctrl+C stops the relay.", flush=True)
        try:
            while True:
                source, _ = listener.accept()
                if slots.acquire(blocking=False):
                    threading.Thread(target=relay, args=(source, args.target_host, args.target_port, slots), daemon=True).start()
                else:
                    source.close()
        except KeyboardInterrupt:
            pass


if __name__ == "__main__":
    main()
