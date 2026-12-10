# -*- coding: utf-8 -*-
"""
PC 模拟 ESP-TOUCH / 机智云 AirLink 配网广播
原理: SSID/密码的每个字节的数值, 变成一个个 UDP 数据包的长度
"""
import socket
import sys
import time
import subprocess
import re

TARGET_PORT = 7001
EXTRA_LEN = 40
EXTRA_HEAD_LEN = 5
INTERVAL = 0.008          # 8ms
GUIDE_TIMEOUT = 2.0       # 引导码持续 2 秒
DATA_TIMEOUT = 4.0        # 数据码持续 4 秒
TOTAL_TIME = 45.0


# ---------------- CRC8 (poly 0x8C, init 0, 反射) ----------------
def _mk_table():
    t = []
    for dividend in range(256):
        rem = dividend
        for _ in range(8):
            if rem & 1:
                rem = (rem >> 1) ^ 0x8C
            else:
                rem >>= 1
        t.append(rem & 0xFF)
    return t


CRC_TABLE = _mk_table()


def crc8(data, value=0):
    for b in data:
        value = CRC_TABLE[(b ^ value) & 0xFF]
    return value & 0xFF


def split_u8(u):
    return ((u >> 4) & 0x0F, u & 0x0F)


# ---------------- DataCode: 1 个字符 -> 3 个包长度 ----------------
def data_code_u8s(c, index):
    dh, dl = split_u8(c)
    crcv = crc8([c, index])
    ch, cl = split_u8(crcv)
    b = [0x00, (ch << 4) | dh, 0x01, index & 0xFF, 0x00, (cl << 4) | dl]
    return [
        EXTRA_LEN + ((b[0] << 8) | b[1]),
        EXTRA_LEN + ((b[2] << 8) | b[3]),
        EXTRA_LEN + ((b[4] << 8) | b[5]),
    ]


# ---------------- DatumCode: 整串数据 ----------------
def build_datum(ssid, pwd, bssid_bytes, ip_bytes):
    total_len = EXTRA_HEAD_LEN + len(ip_bytes) + len(pwd) + len(ssid)
    ssid_crc = crc8(ssid)
    bssid_crc = crc8(bssid_bytes)

    entries = []
    total_xor = 0

    entries.append((total_len, 0));  total_xor ^= total_len
    entries.append((len(pwd), 1));   total_xor ^= len(pwd)
    entries.append((ssid_crc, 2));   total_xor ^= ssid_crc
    entries.append((bssid_crc, 3));  total_xor ^= bssid_crc

    for i, b in enumerate(ip_bytes):
        total_xor ^= b
        entries.append((b, EXTRA_HEAD_LEN + i))

    for i, b in enumerate(pwd):
        total_xor ^= b
        entries.append((b, EXTRA_HEAD_LEN + len(ip_bytes) + i))

    for i, b in enumerate(ssid):
        total_xor ^= b
        entries.append((b, EXTRA_HEAD_LEN + len(ip_bytes) + len(pwd) + i))

    entries.insert(4, (total_xor, 4))

    # bssid 每 4 个位置插一个
    ins = EXTRA_HEAD_LEN
    for i, b in enumerate(bssid_bytes):
        item = (b, total_len + i)
        if ins >= len(entries):
            entries.append(item)
        else:
            entries.insert(ins, item)
        ins += 4

    u8s = []
    for c, idx in entries:
        u8s.extend(data_code_u8s(c, idx))
    return u8s


GUIDE_U8S = [515, 514, 513, 512]


def get_wifi_info():
    out = subprocess.run(
        ["netsh", "wlan", "show", "interfaces"],
        capture_output=True, text=True, encoding="utf-8", errors="ignore"
    ).stdout
    ssid = re.search(r"^\s*SSID\s*:\s*(\S.*)$", out, re.M)
    bssid = re.search(r"^\s*AP BSSID\s*:\s*([0-9a-fA-F:]{17})", out, re.M)
    if not ssid or not bssid:
        print("[!] 没读到 WiFi 信息, 请确认电脑已连上 WiFi")
        sys.exit(1)
    return ssid.group(1).strip(), bssid.group(1).strip()


def get_wlan_ip():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.connect(("223.5.5.5", 80))
        return s.getsockname()[0]
    except Exception:
        return "0.0.0.0"
    finally:
        s.close()


def main():
    if len(sys.argv) < 2:
        print("用法: python airlink_sim.py <WiFi密码> [广播地址]")
        sys.exit(1)

    pwd = sys.argv[1].encode("utf-8")
    target = sys.argv[2] if len(sys.argv) > 2 else "255.255.255.255"

    ssid_str, bssid_str = get_wifi_info()
    ssid = ssid_str.encode("utf-8")
    bssid = bytes(int(x, 16) for x in bssid_str.split(":"))
    ip_str = get_wlan_ip()
    ip_bytes = bytes(int(x) for x in ip_str.split("."))

    print("=" * 52)
    print("  SSID     :", ssid_str)
    print("  BSSID    :", bssid_str)
    print("  电脑 IP  :", ip_str)
    print("  广播到   :", target, "端口", TARGET_PORT)
    print("=" * 52)

    datum_u8s = build_datum(ssid, pwd, bssid, ip_bytes)
    print("数据码: %d 个字符 -> %d 个包" % (len(datum_u8s) // 3, len(datum_u8s)))
    print("前 12 个包长度:", datum_u8s[:12])
    print("开始广播... 请把模块上电进入 AirLink(一键配网)模式\n")

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
    try:
        sock.bind((ip_str, 0))
    except Exception as e:
        print("[!] 绑定本机 IP 失败, 用默认:", e)

    payloads = {}

    def send_len(n):
        if n <= 0:
            return
        p = payloads.get(n)
        if p is None:
            p = b"1" * n
            payloads[n] = p
        try:
            sock.sendto(p, (target, TARGET_PORT))
        except OSError:
            pass

    start = time.time()
    try:
        while time.time() - start <= TOTAL_TIME:
            t0 = time.time()
            while time.time() - t0 < GUIDE_TIMEOUT:
                for n in GUIDE_U8S:
                    send_len(n)
                    time.sleep(INTERVAL)

            print("[%5.1fs] 引导码已发, 开始发数据码..." % (time.time() - start))

            t1 = time.time()
            while time.time() - t1 < DATA_TIMEOUT:
                for n in datum_u8s:
                    send_len(n)
                    time.sleep(INTERVAL)
                    if time.time() - start > TOTAL_TIME:
                        break
        print("\n[%.0f 秒] 本轮广播结束" % TOTAL_TIME)
    except KeyboardInterrupt:
        print("\n已手动停止")
    finally:
        sock.close()


if __name__ == "__main__":
    main()
