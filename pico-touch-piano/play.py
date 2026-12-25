# /// script
# requires-python = ">=3.10"
# dependencies = ["pyserial"]
# ///
"""Touch piano: passes touches from the Pico to a web page that makes the sound.

Run with:  uv run play.py
"""
import queue
import sys
import threading
import time
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

import serial
from serial.tools import list_ports

PORT = 8765
PICO_VENDOR = 0x2E8A
PAGE = Path(__file__).with_name("index.html")

clients: set[queue.Queue] = set()
lock = threading.Lock()
connected = False


def broadcast(line: str) -> None:
    with lock:
        for q in clients:
            try:
                q.put_nowait(line)
            except queue.Full:
                pass


def read_pico() -> None:
    global connected
    while True:
        port = next((p.device for p in list_ports.comports() if p.vid == PICO_VENDOR), None)
        if port:
            try:
                with serial.Serial(port, 115200, timeout=2) as s:
                    s.reset_input_buffer()
                    while True:
                        line = s.readline().decode("ascii", "ignore").strip()
                        if line and not connected:
                            connected = True
                            print(f"Pico connected on {port}", flush=True)
                            broadcast("C1")
                        if line[:1] in ("D", "U", "L", "B"):
                            broadcast(line)
            except (serial.SerialException, OSError):
                pass
        if connected:
            connected = False
            print("Pico disconnected, waiting for it to come back", flush=True)
            broadcast("C0")
        time.sleep(1)


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path == "/":
            body = PAGE.read_bytes()
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
        elif self.path == "/events":
            self.send_response(200)
            self.send_header("Content-Type", "text/event-stream")
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            q: queue.Queue = queue.Queue(maxsize=500)
            q.put("C1" if connected else "C0")
            with lock:
                clients.add(q)
            try:
                while True:
                    try:
                        line = q.get(timeout=5)
                    except queue.Empty:
                        self.wfile.write(b": still here\n\n")
                    else:
                        self.wfile.write(f"data: {line}\n\n".encode())
                    self.wfile.flush()
            except OSError:
                pass
            finally:
                with lock:
                    clients.discard(q)
        else:
            self.send_error(404)

    def log_message(self, *args):
        pass


if __name__ == "__main__":
    server = ThreadingHTTPServer(("127.0.0.1", PORT), Handler)
    server.daemon_threads = True
    threading.Thread(target=read_pico, daemon=True).start()
    url = f"http://localhost:{PORT}"
    print(f"Touch piano: {url}  (Ctrl+C to stop)", flush=True)
    if "--no-open" not in sys.argv:
        webbrowser.open(url)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
