"""Start the local C server if needed, then open the native desktop client."""
from pathlib import Path
import os
import socket
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "client"))
from protocol import VaultClient


def ready():
    c = VaultClient()
    try:
        c.connect("localhost", 5550, timeout=.7)
        return True
    except (OSError, ValueError):
        return False
    finally:
        c.close()


def main():
    import tkinter  # fail early before opening a server window
    if not ready():
        if not (ROOT / "bin" / "server-simple").exists():
            raise SystemExit("Missing bin/server-simple. Build with make on Linux first.")
        try:
            with socket.create_connection(("localhost", 5550), timeout=1):
                raise SystemExit("Port 5550 is occupied by an incompatible server. See README.md.")
        except OSError:
            pass
        if os.name == "nt":
            command = ["wsl.exe", "-d", "docker-desktop", "--cd", str(ROOT), "--exec", "./bin/server-simple", "--port", "5550"]
            subprocess.Popen(command, cwd=ROOT, creationflags=subprocess.CREATE_NEW_CONSOLE)
        else:
            raise SystemExit("Start ./bin/server-simple --port 5550 in another terminal, then run the client.")
        for _ in range(120):
            if ready():
                break
            time.sleep(.2)
        else:
            raise SystemExit("Server not ready. Open CHAY_SERVER.cmd to inspect the error.")
    from app import NetVaultApp
    NetVaultApp().mainloop()


if __name__ == "__main__":
    main()
