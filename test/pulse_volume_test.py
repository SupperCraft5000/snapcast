#!/usr/bin/env python3
"""Check the hardware mixer of the Pulse player with a real PulseAudio server.

python3 test/pulse_volume_test.py ./bin/snapserver ./bin/snapclient

PulseAudio plays into a null sink and restores the volume of known streams, as
in a default installation. The client disconnects after 5 s without audio.
"""

import json
import os
from pathlib import Path
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time


# 20 ms of a square wave. Silence would not be sent to the client.
PCM = struct.pack("<hh", 4096, -4096) * 960


def free_port():
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def wait_for(what, condition, timeout=20):
    deadline = time.monotonic() + timeout
    while True:
        try:
            result = condition()
        except OSError:
            result = None
        if result:
            return result
        if time.monotonic() > deadline:
            raise AssertionError(f"Timeout: {what}")
        time.sleep(0.1)


class Source:
    """Sends audio to the TCP source of the server while it's playing."""

    def __init__(self, port):
        self.playing = threading.Event()
        self.stopped = threading.Event()
        self.sock = wait_for("TCP source", lambda: socket.create_connection(("127.0.0.1", port), 1))
        self.thread = threading.Thread(target=self.run, daemon=True)
        self.thread.start()

    def run(self):
        next_chunk = time.monotonic()
        while not self.stopped.is_set():
            if not self.playing.wait(0.1):
                next_chunk = time.monotonic()
                continue
            self.sock.sendall(PCM)
            next_chunk += 0.02
            time.sleep(max(0, next_chunk - time.monotonic()))

    def close(self):
        self.stopped.set()
        self.thread.join(timeout=5)
        self.sock.close()


class Test:
    def __init__(self, env, control_port, source):
        self.env = env
        self.source = source
        self.sock = wait_for("control port", lambda: socket.create_connection(("127.0.0.1", control_port), 5))
        self.reader = self.sock.makefile("rb")
        self.request_id = 0

    def request(self, method, params=None):
        self.request_id += 1
        message = {"id": self.request_id, "jsonrpc": "2.0", "method": method}
        if params is not None:
            message["params"] = params
        self.sock.sendall(json.dumps(message).encode() + b"\r\n")
        while True:
            response = json.loads(self.reader.readline())
            # Skip notifications
            if response.get("id") == self.request_id:
                assert "result" in response, response
                return response["result"]

    def client(self):
        groups = self.request("Server.GetStatus")["server"]["groups"]
        clients = [client for group in groups for client in group["clients"] if client["connected"]]
        return clients[0] if clients else None

    def server_volume(self):
        volume = self.client()["config"]["volume"]
        return volume["percent"], volume["muted"]

    def set_volume(self, percent, muted=False):
        self.request("Client.SetVolume", {"id": self.client()["id"], "volume": {"percent": percent, "muted": muted}})

    def pactl(self, *args):
        return subprocess.run(["pactl", *args], env=self.env, check=True, capture_output=True, text=True, timeout=10).stdout

    def sink_input(self):
        """Index, volume in percent and mute state of the client, or None if it's not connected"""
        inputs = json.loads(self.pactl("--format=json", "list", "sink-inputs"))
        assert len(inputs) <= 1, inputs
        if not inputs:
            return None
        volumes = {channel["value_percent"] for channel in inputs[0]["volume"].values()}
        assert len(volumes) == 1, inputs
        return str(inputs[0]["index"]), int(volumes.pop().rstrip("%")), inputs[0]["mute"]

    def expect_pulse(self, percent, muted=False):
        wait_for(f"PulseAudio volume {percent}, muted: {muted}, is: {self.sink_input()}",
                 lambda: (self.sink_input() or ())[1:] == (percent, muted))

    def play(self):
        self.source.playing.set()
        wait_for("client is connected to PulseAudio", self.sink_input)

    def pause(self):
        self.source.playing.clear()
        wait_for("client is disconnected from PulseAudio", lambda: self.sink_input() is None)

    def expect_stable(self, percent):
        """The volume is right, and stays right on both sides"""
        self.expect_pulse(percent)
        time.sleep(2)
        assert self.sink_input()[1:] == (percent, False), self.sink_input()
        assert self.server_volume() == (percent, False), self.server_volume()

    def run(self):
        wait_for("client is connected to the server", self.client)
        self.play()
        self.set_volume(30)
        self.expect_stable(30)
        print("PASS: volume is set while playing")

        # Issue 1512
        self.pause()
        self.set_volume(80)
        self.play()
        self.expect_stable(80)
        print("PASS: volume that was changed while disconnected")

        # Issue 1161
        self.set_volume(80, True)
        self.expect_pulse(80, True)
        self.pause()
        self.set_volume(80, False)
        self.play()
        self.expect_stable(80)
        print("PASS: mute, disconnect and unmute")

        # Changes on the device are sent to the server, and kept
        self.pactl("set-sink-input-volume", self.sink_input()[0], "50%")
        # The client rounds down
        wait_for("server gets the volume of the device", lambda: self.server_volume() in ((49, False), (50, False)))
        self.pause()
        self.play()
        self.expect_pulse(50)
        time.sleep(2)
        self.expect_pulse(50)
        print("PASS: volume that was changed on the device")

        self.pactl("set-sink-input-mute", self.sink_input()[0], "1")
        wait_for("server gets the mute state of the device", lambda: self.server_volume()[1])
        self.pause()
        self.set_volume(60)
        self.play()
        self.expect_stable(60)
        print("PASS: mute on the device, unmute on the server")


def main(server, client):
    with tempfile.TemporaryDirectory(prefix="snapcast-pulse-") as directory:
        root = Path(directory)
        stream_port, control_port, source_port = free_port(), free_port(), free_port()
        pulse_server = f"unix:{root / 'pulse.sock'}"
        (root / "runtime").mkdir(mode=0o700)
        (root / "state").mkdir(mode=0o700)
        env = dict(os.environ, HOME=str(root), XDG_RUNTIME_DIR=str(root / "runtime"), PULSE_RUNTIME_PATH=str(root / "runtime"),
                   PULSE_STATE_PATH=str(root / "state"), PULSE_SERVER=pulse_server, LC_ALL="C")
        config = root / "server.conf"
        config.write_text(f"""[server]
datadir = {root}
mdns_enabled = false
[http]
enabled = false
[tcp-control]
bind_to_address = 127.0.0.1
port = {control_port}
[tcp-streaming]
bind_to_address = 127.0.0.1
port = {stream_port}
[stream]
source = tcp://127.0.0.1:{source_port}?name=test&codec=pcm&sampleformat=48000:16:2
""")
        pulse_env = {key: value for key, value in env.items() if key != "PULSE_SERVER"}
        commands = {
            "pulseaudio": (["pulseaudio", "-n", "--daemonize=no", "--use-pid-file=no", "--exit-idle-time=-1", "--disable-shm=yes",
                            "-L", f"module-native-protocol-unix socket={root / 'pulse.sock'} auth-anonymous=1",
                            "-L", "module-null-sink sink_name=test",
                            "-L", "module-stream-restore"], pulse_env),
            "snapserver": ([server, "--config", str(config)], env),
            "snapclient": ([client, "--player", f"pulse:server={pulse_server}", "--mixer", "hardware", "--logsink", "stdout",
                            "--logfilter", "*:debug", f"tcp://127.0.0.1:{stream_port}"], env),
        }
        processes = {}
        source = None
        try:
            for name, (command, environment) in commands.items():
                if name == "snapclient":
                    wait_for("PulseAudio", (root / "pulse.sock").exists)
                    source = Source(source_port)
                with (root / f"{name}.log").open("w") as log:
                    processes[name] = subprocess.Popen(command, env=environment, stdout=log, stderr=subprocess.STDOUT)
            Test(env, control_port, source).run()
            for name, process in processes.items():
                assert process.poll() is None, f"{name} has exited"
            processes["snapclient"].terminate()
            assert processes["snapclient"].wait(timeout=10) == 0, "snapclient failed on exit"
        except BaseException:
            for name in processes:
                print(f"===== {name}\n" + (root / f"{name}.log").read_text(errors="replace")[-20000:])
            raise
        finally:
            if source is not None:
                source.close()
            for process in reversed(list(processes.values())):
                if process.poll() is None:
                    process.terminate()
                try:
                    process.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    process.kill()


if __name__ == "__main__":
    main(*(str(Path(path).resolve()) for path in sys.argv[1:3]))
