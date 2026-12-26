#!/usr/bin/python3
"""Tells the Pico's light what Claude Code is doing, for all sessions on this Mac together:
steady while any is working, fast blinking while any needs an answer, off otherwise.

It reads the status each session keeps in ~/.claude/sessions. `light.py status` prints it and exits.
Run by a login item: see light.sh. Only the standard library, so that it needs no setup.
"""
import glob, json, os, re, subprocess, sys, termios, time

SESSIONS = os.path.expanduser("~/.claude/sessions/*.json")
POLL, RESEND, RETRY = 0.2, 2, 3     # seconds
NAMES = {"W": "working", "N": "needs you", "O": "nothing running"}


def alive(pid):
    try:
        os.kill(pid, 0)
    except ProcessLookupError:
        return False
    except PermissionError:
        pass
    return True


def sessions():
    for f in glob.glob(SESSIONS):
        try:
            with open(f) as h:
                d = json.load(h)
            if alive(d["pid"]):     # a session that crashed leaves its last status behind
                yield d
        except (OSError, ValueError, KeyError, TypeError):
            pass                    # just being rewritten, or gone


def state():
    s = [d.get("status") for d in sessions()]
    # "shell" is a finished session that has left a command running, which can go on for days
    return "N" if "waiting" in s else "W" if "busy" in s else "O"


def find_pico():
    """The port of the shortcut program only: other Pico programs would take these letters as commands."""
    out = subprocess.run(["/usr/sbin/ioreg", "-r", "-c", "IOUSBHostDevice", "-n", "Pico Shortcut", "-l", "-w0"],
                         capture_output=True, text=True).stdout
    m = re.search(r'"IOCalloutDevice" = "([^"]+)"', out)
    return m and m.group(1)


def connect():
    port = find_pico()
    if not port:
        return None
    fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    a = termios.tcgetattr(fd)
    a[0] = a[1] = a[3] = 0
    a[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
    a[4] = a[5] = termios.B115200
    termios.tcsetattr(fd, termios.TCSANOW, a)
    return fd


def main():
    fd, sent, sent_at, tried = None, None, 0, -RETRY
    while True:
        now = time.monotonic()
        try:
            if fd is None and now - tried >= RETRY:
                tried, sent = now, None
                fd = connect()
            if fd is not None:
                s = state()
                if s != sent or now - sent_at >= RESEND:
                    os.write(fd, s.encode())
                    if s != sent:
                        print(time.strftime("%H:%M:%S"), NAMES[s], flush=True)
                    sent, sent_at = s, now
        except (OSError, termios.error):    # unplugged
            if fd is not None:
                try:
                    os.close(fd)
                except OSError:
                    pass
            fd = None
        time.sleep(POLL)


if __name__ == "__main__":
    if sys.argv[1:] == ["status"]:
        for d in sessions():
            print(d["pid"], d.get("status"), d.get("waitingFor", ""))
        print("light:", NAMES[state()])
    else:
        main()
