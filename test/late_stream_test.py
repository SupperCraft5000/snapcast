#!/usr/bin/env python3
"""Check that short delays of a source are not audible.

Usage: python3 test/late_stream_test.py /path/to/snapserver /path/to/snapclient

A sender pauses several times for 60 ms and then catches up. The clients of the
source and of a meta stream have enough audio in their buffer, so that they must
not synchronize again.
"""

import http.client
import json
from pathlib import Path
import re
import socket
import subprocess
import sys
import tempfile
import time

RATE = 48000
CHUNK = b"\x00\x10\x00\xf0" * (RATE // 50)  # 20 ms
WARMUP = 8.0
PAUSES = 4
INTERVAL = 4.0
# Messages of the client before a hard sync
HARD_SYNC = re.compile(r"Buffer->full\(\)|abs\(age > 500\)")


def free_port():
    with socket.socket() as reservation:
        reservation.bind(("127.0.0.1", 0))
        return reservation.getsockname()[1]


def rpc(port, method, params=None):
    connection = http.client.HTTPConnection("127.0.0.1", port, timeout=3)
    try:
        connection.request("POST", "/jsonrpc", json.dumps({"id": 1, "jsonrpc": "2.0", "method": method, "params": params or {}}),
                           {"Content-Type": "application/json"})
        response = json.loads(connection.getresponse().read())
        assert "error" not in response, response
        return response["result"]
    finally:
        connection.close()


def wait_for(condition, message, timeout=15):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        try:
            if condition():
                return
        except OSError:
            pass
        time.sleep(0.05)
    raise AssertionError(message)


def run(server_binary, client_binary):
    with tempfile.TemporaryDirectory(prefix="snapcast-late-") as directory:
        root = Path(directory)
        source_port, stream_port, http_port = free_port(), free_port(), free_port()
        config = root / "server.conf"
        config.write_text(f"""[server]
datadir = {root}
mdns_enabled = false
[http]
bind_to_address = 127.0.0.1
port = {http_port}
[tcp-control]
enabled = false
[tcp-streaming]
bind_to_address = 127.0.0.1
port = {stream_port}
[stream]
buffer = 1000
codec = pcm
sampleformat = {RATE}:16:2
source = tcp://127.0.0.1:{source_port}?name=source
source = meta:///source?name=meta
""")
        streams = ["source", "meta"]
        logs = {name: root / f"{name}.log" for name in ["server"] + streams}
        processes = []

        def start(name, command):
            with logs[name].open("w") as log:
                processes.append(subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT))

        def groups():
            return rpc(http_port, "Server.GetStatus")["server"]["groups"]

        try:
            start("server", [server_binary, "--config", str(config), "--logging.sink=stdout"])
            wait_for(lambda: groups() == [], "The server did not start")
            for stream in streams:
                start(stream, [client_binary, "--hostID", stream, "--logsink", "stdout", "--player", "file:filename=null",
                               f"tcp://127.0.0.1:{stream_port}"])
            wait_for(lambda: len(groups()) == 2, "The clients did not connect")
            for group in groups():
                rpc(http_port, "Group.SetStream", {"id": group["id"], "stream_id": group["clients"][0]["id"]})

            with socket.create_connection(("127.0.0.1", source_port), timeout=3) as audio:
                begin = time.monotonic()
                chunks = 0
                positions = None
                next_pause = WARMUP
                end = WARMUP + PAUSES * INTERVAL
                while time.monotonic() - begin < end:
                    if time.monotonic() - begin >= next_pause:
                        if positions is None:
                            # Starting up and synchronizing for the first time is not part of the test
                            positions = {name: log.stat().st_size for name, log in logs.items()}
                        next_pause += INTERVAL
                        time.sleep(0.06)
                    while begin + chunks * 0.02 <= time.monotonic():
                        audio.sendall(CHUNK)
                        chunks += 1
                    time.sleep(max(0.0, begin + chunks * 0.02 - time.monotonic()))

            assert all(process.poll() is None for process in processes), "A process has ended"
            texts = {name: log.read_bytes()[positions[name]:].decode(errors="replace") for name, log in logs.items()}
            print("\n".join(f"--- {name}\n{text}" for name, text in texts.items()))
            resyncs = texts["server"].count("onResync")
            hard_syncs = {name: len(HARD_SYNC.findall(texts[name])) for name in streams}
            print(f"{PAUSES} pauses, resyncs: {resyncs}, hard syncs: {hard_syncs}")
            assert resyncs == 0 and not any(hard_syncs.values()), "A short pause is audible"
        except BaseException:
            for name, log in logs.items():
                if log.exists():
                    print(f"--- end of {name}\n{log.read_text(errors='replace')[-3000:]}")
            raise
        finally:
            for process in processes:
                process.terminate()
            for process in processes:
                try:
                    process.wait(5)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    run(sys.argv[1], sys.argv[2])
    print("OK")
