#!/usr/bin/env python3
"""
Radio Bridge 端到端模拟验证：
  1. 启动模拟 FPGA（TCP，接收 40 字节 TX 帧，落盘 JSONL）
  2. 启动 radio_bridge（mock ASIP，后台端口 19100，FPGA 端口 15002）
  3. 模拟后台通过 NDJSON 下发：status / txData / voiceStart / 25 帧 A-law / voiceEnd
  4. 校验 FPGA 收到的 TX 帧：帧头、类型、数据还原、话音包还原、结束标记
"""
import base64
import json
import os
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
BRIDGE_DIR = os.path.dirname(HERE)
BINARY = os.path.join(BRIDGE_DIR, "build", "radio_bridge")

FPGA_PORT = 15002
BACKEND_PORT = 19100

VOICE_END_MARKER = bytes([
    0xAA, 0x55, 0x55, 0xAA, 0xAA, 0x55,
    0x55, 0xAA, 0xAA, 0x55, 0x55, 0xAA,
    0xAA, 0x55, 0x55, 0xAA, 0xAA, 0x55,
])


def alaw_encode_sample(pcm):
    value = max(-32768, min(32767, int(round(pcm))))
    sign = 0x80 if value < 0 else 0
    mag = min(32767, abs(value))
    if mag < 0x100:
        exponent = 0
        mantissa = min(15, max(0, (mag - 8 + 8) // 16))
    else:
        exponent = 1
        while exponent < 7 and mag >= (0x108 << exponent):
            exponent += 1
        scaled = mag if exponent == 1 else (mag + (1 << (exponent - 2))) >> (exponent - 1)
        mantissa = min(15, max(0, (scaled - 264 + 8) // 16))
    return ((sign | (exponent << 4) | mantissa) ^ 0x55) & 0xFF


def alaw_decode_sample(alaw):
    value = (alaw ^ 0x55) & 0xFF
    sign = value & 0x80
    exponent = (value >> 4) & 0x07
    sample = ((value & 0x0F) << 4) + 8
    if exponent != 0:
        sample = (sample + 0x100) << (exponent - 1)
    return -sample if sign else sample


def make_alaw_frames(count=25):
    """440Hz 正弦 -> 25 帧 A-law（160B/20ms），并返回对应的 PCM16 LE 预期字节"""
    frames = []
    pcm_expected = bytearray()
    sample_index = 0
    for _ in range(count):
        frame = bytearray()
        for _ in range(160):
            import math
            value = round(8000 * math.sin(2 * math.pi * 440 * sample_index / 8000))
            sample_index += 1
            alaw = alaw_encode_sample(value)
            frame.append(alaw)
            pcm_expected += struct.pack("<h", alaw_decode_sample(alaw))
        frames.append(bytes(frame))
    return frames, bytes(pcm_expected)


class MockFpga(threading.Thread):
    def __init__(self, port, frame_file):
        super().__init__(daemon=True)
        self.port = port
        self.frame_file = frame_file
        self.server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.server.bind(("127.0.0.1", port))
        self.server.listen(1)
        self.server.settimeout(5)
        self.running = True
        self.frames = []

    def run(self):
        try:
            conn, _ = self.server.accept()
        except socket.timeout:
            return
        conn.settimeout(0.5)
        buffer = b""
        while self.running:
            try:
                chunk = conn.recv(65536)
                if not chunk:
                    break
                buffer += chunk
            except socket.timeout:
                continue
            while len(buffer) >= 40:
                raw = buffer[:40]
                buffer = buffer[40:]
                record = {
                    "header": raw[0:4].hex(),
                    "type": struct.unpack(">H", raw[4:6])[0],
                    "seq": struct.unpack(">H", raw[6:8])[0],
                    "time": raw[8:16].hex(),
                    "freq_word": struct.unpack(">I", raw[16:20])[0],
                    "payload": raw[20:40].hex(),
                }
                self.frames.append(record)
                with open(self.frame_file, "a", encoding="utf-8") as fp:
                    fp.write(json.dumps(record) + "\n")
        conn.close()

    def stop(self):
        self.running = False
        try:
            self.server.close()
        except OSError:
            pass


def connect_with_retry(port, timeout=5.0):
    deadline = time.time() + timeout
    while time.time() < deadline:
        try:
            sock = socket.create_connection(("127.0.0.1", port), timeout=0.5)
            sock.settimeout(5)
            return sock
        except OSError:
            time.sleep(0.1)
    raise RuntimeError(f"cannot connect port {port}")


def send_json(sock, obj):
    sock.sendall((json.dumps(obj, ensure_ascii=False) + "\n").encode("utf-8"))


def read_line(sock):
    data = b""
    while not data.endswith(b"\n"):
        chunk = sock.recv(1)
        if not chunk:
            raise RuntimeError("backend socket closed")
        data += chunk
    return json.loads(data.decode("utf-8"))


def main():
    if not os.path.exists(BINARY):
        print("bridge binary not found, run bridge/build.sh first")
        return 1

    temp_dir = tempfile.mkdtemp(prefix="radio_bridge_sim_")
    frame_file = os.path.join(temp_dir, "frames.jsonl")
    print(f"[sim] temp dir: {temp_dir}")

    fpga = MockFpga(FPGA_PORT, frame_file)
    fpga.start()
    time.sleep(0.2)

    bridge = subprocess.Popen(
        [BINARY, "--listen-port", str(BACKEND_PORT), "--fpga-port", str(FPGA_PORT)],
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
    )

    try:
        sock = connect_with_retry(BACKEND_PORT)

        # 1) status
        send_json(sock, {"type": "status", "id": 1})
        status = read_line(sock)
        print("[sim] status:", json.dumps(status, ensure_ascii=False))

        # 2) txData
        data_bytes = "SINCGARS 数据链路测试-12345".encode("utf-8")
        send_json(sock, {
            "type": "txData",
            "id": 2,
            "payload": base64.b64encode(data_bytes).decode("ascii"),
        })
        tx_result = read_line(sock)
        print("[sim] txDataResult:", json.dumps(tx_result, ensure_ascii=False))

        # 3) voice
        alaw_frames, expected_pcm = make_alaw_frames(25)
        send_json(sock, {"type": "voiceStart", "id": 3, "callId": "call-1", "sampleRate": 8000})
        voice_started = read_line(sock)
        print("[sim] voiceStarted:", json.dumps(voice_started, ensure_ascii=False))

        for seq, frame in enumerate(alaw_frames):
            send_json(sock, {
                "type": "voiceFrame",
                "callId": "call-1",
                "seq": seq,
                "frame": base64.b64encode(frame).decode("ascii"),
            })

        send_json(sock, {"type": "voiceEnd", "id": 4, "callId": "call-1"})
        voice_result = read_line(sock)
        print("[sim] voiceResult:", json.dumps(voice_result, ensure_ascii=False))

        # 4) ping 确认仍在服务
        send_json(sock, {"type": "ping", "id": 5})
        pong = read_line(sock)
        print("[sim] pong:", json.dumps(pong, ensure_ascii=False))

        sock.close()
    finally:
        bridge.terminate()
        try:
            output, _ = bridge.communicate(timeout=3)
            print("[sim] ---- bridge output ----")
            print(output.strip())
        except subprocess.TimeoutExpired:
            bridge.kill()
        time.sleep(0.3)
        fpga.stop()

    # 校验帧
    frames = []
    with open(frame_file, "r", encoding="utf-8") as fp:
        for line in fp:
            frames.append(json.loads(line))

    errors = []
    if not frames:
        errors.append("FPGA 未收到任何帧")
    else:
        for frame in frames:
            if frame["header"] != "7f7f7e7e":
                errors.append(f"帧头错误: {frame['header']}")
                break

        # 解析帧序列：time-set / data... / end / time-set / voice... / end
        index = 0

        def expect_time_set(position):
            if position >= len(frames) or frames[position]["type"] != 0x0005:
                errors.append(f"位置 {position} 预期时间同步帧(0x0005)")
                return position
            return position + 1

        def collect_data(position):
            nonlocal errors
            payload = b""
            count = 0
            while position < len(frames) and frames[position]["type"] == 0x0002:
                payload += bytes.fromhex(frames[position]["payload"])[:18]
                count += 1
                position += 1
            if position >= len(frames) or frames[position]["type"] != 0x0003:
                errors.append(f"数据帧后缺少结束帧(0x0003)，位置 {position}")
            else:
                position += 1
            return payload, count, position

        index = expect_time_set(index)
        data_payload, data_frames, index = collect_data(index)
        if not data_payload.startswith(data_bytes):
            errors.append(
                f"数据还原失败: got={data_payload[:len(data_bytes)]!r} expected={data_bytes!r}"
            )
        print(f"[verify] 数据帧数={data_frames} 还原字节={data_payload[:len(data_bytes)]!r}")

        index = expect_time_set(index)
        voice_stream = b""
        voice_frames = 0
        while index < len(frames) and frames[index]["type"] == 0x0002:
            raw = bytes.fromhex(frames[index]["payload"])[:18]
            if raw == VOICE_END_MARKER:
                break
            voice_stream += raw
            voice_frames += 1
            index += 1

        if index >= len(frames) or bytes.fromhex(frames[index]["payload"])[:18] != VOICE_END_MARKER:
            errors.append("未找到话音结束标记帧 VOICE_END_MARKER")
        else:
            index += 1

        if index >= len(frames) or frames[index]["type"] != 0x0003:
            errors.append(f"话音标记后缺少结束帧(0x0003)，位置 {index}")
        else:
            index += 1

        # 期望的业务流：沿用 Radio_send.cpp 的 SendVoiceSegment，喂给 ASIP 的只有 PCM 负载
        # （AA55 2001 LEN 头仅用于下行校验，不进入 ASIP 输入），每段 1600B，共 8000B
        expected_stream = bytes(expected_pcm)

        if not voice_stream.startswith(expected_stream):
            errors.append(
                f"话音流还原失败: gotLen={len(voice_stream)} expectedLen={len(expected_stream)}"
            )
        else:
            trailing = voice_stream[len(expected_stream):]
            if any(b != 0 for b in trailing):
                errors.append("话音流尾部填充字节非零")
            print(f"[verify] 话音流还原成功: 帧数={voice_frames} PCM字节={len(expected_stream)}")

        print(f"[verify] 总帧数={len(frames)} (time-set/data/end 各阶段已校验)")

        # 结束帧时序检查
        end_frames = [f for f in frames if f["type"] == 0x0003]
        if len(end_frames) != 2:
            errors.append(f"预期 2 个结束帧，实际 {len(end_frames)}")

    print()
    if errors:
        print("[RESULT] FAIL")
        for err in errors:
            print(" -", err)
        return 1

    print("[RESULT] PASS: 后台数据与 A-law 话音已通过 C++ Bridge 按 FPGA 协议发出")
    return 0


if __name__ == "__main__":
    sys.exit(main())
