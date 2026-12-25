# /// script
# requires-python = ">=3.10"
# dependencies = ["pyserial"]
# ///
"""Pico DOOM: passes the picture from the Pico to a web page, and keys back.

Run with:  uv run play.py
"""
import os
import queue
import sys
import threading
import time
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

import serial
from serial.tools import list_ports

PORT = 8766
PICO_VENDOR = 0x2E8A
PAGE = Path(__file__).with_name("index.html")

clients: set[queue.Queue] = set()
lock = threading.Lock()
pico: serial.Serial | None = None


def broadcast(data: bytes) -> None:
    with lock:
        for q in clients:
            try:
                q.put_nowait(data)
            except queue.Full:      # page asleep: drop everything, it re-syncs at the next frame
                while not q.empty():
                    q.get_nowait()


def find_port() -> str | None:
    if os.environ.get("PICO_PORT"):
        return os.environ["PICO_PORT"]
    return next((p.device for p in list_ports.comports() if p.vid == PICO_VENDOR), None)


def read_pico() -> None:
    global pico
    while True:
        port = find_port()
        if port:
            try:
                with serial.Serial(port, 115200, timeout=0.5, write_timeout=1) as s:
                    s.write(b"p")
                    pico = s
                    print(f"Pico connected on {port}", flush=True)
                    while True:
                        data = s.read(1)
                        if data:
                            data += s.read(s.in_waiting)
                            broadcast(data)
            except (serial.SerialException, OSError):
                pass
            if pico:
                pico = None
                print("Pico disconnected, waiting for it to come back", flush=True)
        time.sleep(1)


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def do_GET(self):
        if self.path == "/":
            body = PAGE.read_bytes()
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
        elif self.path == "/stream":
            self.send_response(200)
            self.send_header("Content-Type", "application/octet-stream")
            self.send_header("Cache-Control", "no-store")
            self.send_header("Connection", "close")
            self.end_headers()
            self.close_connection = True
            q: queue.Queue = queue.Queue(maxsize=2000)
            with lock:
                clients.add(q)
            try:
                while True:
                    try:
                        self.wfile.write(q.get(timeout=2))
                    except queue.Empty:
                        self.wfile.write(b"\0")     # notices a closed page; skipped by the parser
            except OSError:
                pass
            finally:
                with lock:
                    clients.discard(q)
        else:
            self.send_error(404)

    def do_POST(self):
        body = self.rfile.read(min(int(self.headers.get("Content-Length") or 0), 64))
        ok = self.path == "/keys" and self.headers.get("Sec-Fetch-Site") in (None, "same-origin")
        if ok and pico:
            try:
                pico.write(body)
            except (serial.SerialException, OSError):
                pass
        self.send_response(204 if ok else 404)
        self.send_header("Content-Length", "0")
        self.end_headers()

    def log_message(self, *args):
        pass


if __name__ == "__main__":
    server = ThreadingHTTPServer(("127.0.0.1", PORT), Handler)
    server.daemon_threads = True
    threading.Thread(target=read_pico, daemon=True).start()
    url = f"http://localhost:{PORT}"
    print(f"Pico DOOM: {url}  (Ctrl+C to stop)", flush=True)
    if "--no-open" not in sys.argv:
        webbrowser.open(url)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
