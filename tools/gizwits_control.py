# -*- coding: utf-8 -*-
"""
机智云 电脑端控制脚本
--------------------------------------------------
不依赖手机 App，直接用机智云开放接口：
  读设备状态 / 下发控制指令 / 持续监控

用法（在项目根目录执行）：
  python tools/gizwits_control.py              只看一次状态
  python tools/gizwits_control.py fan on       开风扇
  python tools/gizwits_control.py fan off      关风扇
  python tools/gizwits_control.py led on       开 RGB 灯
  python tools/gizwits_control.py humi on      开加湿器
  python tools/gizwits_control.py mode manual  切手动模式
  python tools/gizwits_control.py mode auto    切自动模式
  python tools/gizwits_control.py monitor      持续刷新状态（Ctrl+C 退出）
  python tools/gizwits_control.py bind         强制重新绑定设备

首次使用只需要改下面 APP_ID 一行。
"""

import getpass
import json
import os
import ssl
import sys
import time
import urllib.error
import urllib.request

# 机智云服务器只接受 TLS1.2，这里显式指定，否则 Python 会握手失败
SSL_CTX = ssl.create_default_context()
SSL_CTX.set_ciphers("DEFAULT@SECLEVEL=1")
SSL_CTX.maximum_version = ssl.TLSVersion.TLSv1_2

# ==================== 只需要改这里 ====================
APP_ID = "42a7563f305342ae805cbb21d968a0ce"          # 开发者中心 -> 产品信息 -> 应用ID(AppID)
# 下面两个默认已经填好，一般不用改
PRODUCT_KEY = "4be4c57caf4d41d5bcc2588516cf18d8"
MAC = "40f520337cd9"

# 账号密码不写进代码：优先读环境变量，没设置就在运行时提示输入
USERNAME = os.environ.get("GIZWITS_USER", "")
PASSWORD = os.environ.get("GIZWITS_PASSWORD", "")
# =====================================================

BASE = "https://api.gizwits.com"
TOKEN_FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)), ".gizwits_token.json")

NAME_CN = {
    "temp": "温度(℃)",
    "humi": "湿度(%)",
    "pm25": "PM2.5",
    "smoge": "烟雾",
    "FAN": "风扇",
    "Led": "RGB灯",
    "JSQ": "加湿器",
    "control_mode": "控制模式",
}


def http(method, path, headers=None, body=None):
    """发一个 HTTP 请求，返回 (状态码, JSON字典)"""
    url = BASE + path
    data = json.dumps(body).encode("utf-8") if body is not None else None
    req = urllib.request.Request(url, data=data, method=method)
    req.add_header("Content-Type", "application/json")
    for k, v in (headers or {}).items():
        req.add_header(k, v)
    try:
        with urllib.request.urlopen(req, timeout=20, context=SSL_CTX) as r:
            raw = r.read().decode("utf-8", errors="ignore")
            return r.status, (json.loads(raw) if raw.strip() else {})
    except urllib.error.HTTPError as e:
        raw = e.read().decode("utf-8", errors="ignore")
        try:
            return e.code, json.loads(raw) if raw.strip() else {}
        except Exception:
            return e.code, {"raw": raw}
    except Exception as e:
        print("[!] 网络错误：%s" % e)
        return 0, {}


def save_token(token, uid=None):
    try:
        with open(TOKEN_FILE, "w", encoding="utf-8") as f:
            json.dump({"token": token, "uid": uid, "app_id": APP_ID, "ts": time.time()}, f)
    except Exception:
        pass


def load_uid():
    """读取缓存里的用户 uid（WebSocket 登录要用）"""
    try:
        with open(TOKEN_FILE, "r", encoding="utf-8") as f:
            d = json.load(f)
        if d.get("app_id") == APP_ID:
            return d.get("uid")
    except Exception:
        pass
    return None


def load_token():
    try:
        with open(TOKEN_FILE, "r", encoding="utf-8") as f:
            d = json.load(f)
        if d.get("app_id") == APP_ID and d.get("token"):
            return d["token"]
    except Exception:
        pass
    return None


def login():
    """登录，拿 User-Token"""
    global USERNAME, PASSWORD

    token = load_token()
    if token:
        return token

    if not USERNAME:
        USERNAME = input("机智云账号: ").strip()
    if not PASSWORD:
        PASSWORD = getpass.getpass("机智云密码: ")

    print("[*] 账号 %s 登录中 ..." % USERNAME)
    st, js = http("POST", "/app/login",
                  {"X-Gizwits-Application-Id": APP_ID},
                  {"username": USERNAME, "password": PASSWORD, "lang": "zh-cn"})

    token = js.get("token")
    if not token:
        print("[X] 登录失败，返回：%s" % json.dumps(js, ensure_ascii=False))
        print("    检查 APP_ID，以及机智云账号密码（环境变量或运行时输入）")
        sys.exit(1)

    save_token(token, js.get("uid"))
    print("[√] 登录成功")
    return token


def auth_headers(token):
    return {"X-Gizwits-Application-Id": APP_ID, "X-Gizwits-User-token": token}


def list_devices(token):
    st, js = http("GET", "/app/bindings", auth_headers(token))
    if st != 200:
        print("[X] 获取设备列表失败：%s" % json.dumps(js, ensure_ascii=False))
        return None
    return js.get("devices", [])


def find_device(token):
    devices = list_devices(token)
    if devices is None:
        sys.exit(1)
    for d in devices:
        if str(d.get("mac", "")).upper() == MAC.upper():
            return d
    return None


def bind_device(token):
    print("[!] 接口绑定需要签名，这里不做。请用手机 App 绑定：")
    print("    1) App 退出登录，改用你自己的机智云账号登录")
    print("    2) 在 App 里绑定设备 %s" % MAC)
    print("    3) 回来再运行本脚本")
    return False


def show_status(dev):
    if not dev:
        print("[!] 云端还没有这台设备，先运行：python tools/gizwits_control.py bind")
        return
    online = "在线" if dev.get("is_online") else "离线"
    print("=" * 46)
    print(" 设备：%s    MAC：%s" % (dev.get("product_name", "面粉厂环境监测"), dev.get("mac")))
    print(" 状态：%s    DID：%s" % (online, dev.get("did")))
    print("-" * 46)
    attr = dev.get("attr") or {}
    if not attr:
        print(" （云端暂无数据，等设备下一次上报后再看）")
    for key, cn in NAME_CN.items():
        if key in attr:
            v = attr[key]
            if isinstance(v, bool):
                v = "开" if v else "关"
            print("  %-10s : %s" % (cn, v))
    print("=" * 46)


def do_control(token, did, attrs):
    st, js = http("POST", "/app/control/%s" % did, auth_headers(token), {"attrs": attrs})
    if st == 200:
        print("[√] 下发成功：%s" % json.dumps(attrs, ensure_ascii=False))
        return True
    print("[X] 下发失败：%s" % json.dumps(js, ensure_ascii=False))
    return False


def parse_onoff(s):
    s = (s or "").lower()
    if s in ("on", "1", "open", "kai", "开"):
        return True
    if s in ("off", "0", "close", "guan", "关"):
        return False
    print("[!] 参数只能是 on 或 off")
    sys.exit(1)


def main():
    if "填" in APP_ID or len(APP_ID) != 32:
        print("[!] 请先把脚本开头的 APP_ID 改成你的 32 位 AppID")
        print("    位置：开发者中心 -> 产品信息 -> 应用ID(AppID)")
        sys.exit(1)

    args = [a.lower() for a in sys.argv[1:]]
    cmd = args[0] if args else "status"

    token = login()

    if cmd == "bind":
        bind_device(token)
        show_status(find_device(token))
        return

    dev = find_device(token)

    if cmd == "status":
        show_status(dev)
        return

    if cmd == "monitor":
        try:
            while True:
                os.system("cls" if os.name == "nt" else "clear")
                print("持续监控中，Ctrl+C 退出 ...")
                show_status(find_device(token))
                time.sleep(3)
        except KeyboardInterrupt:
            print("\n已退出")
        return

    if dev is None:
        print("[!] 云端找不到这台设备，先运行：python tools/gizwits_control.py bind")
        sys.exit(1)
    did = dev["did"]

    if cmd in ("fan", "led", "humi"):
        if len(args) < 2:
            print("[!] 用法：python tools/gizwits_control.py %s on|off" % cmd)
            sys.exit(1)
        key = {"fan": "FAN", "led": "Led", "humi": "JSQ"}[cmd]
        do_control(token, did, {key: parse_onoff(args[1])})
    elif cmd == "mode":
        if len(args) < 2 or args[1] not in ("auto", "manual"):
            print("[!] 用法：python tools/gizwits_control.py mode auto|manual")
            sys.exit(1)
        do_control(token, did, {"control_mode": 0 if args[1] == "auto" else 1})
    else:
        print("[!] 不认识的命令：%s" % cmd)
        print("    可用：status / fan on|off / led on|off / humi on|off / mode auto|manual / monitor / bind")
        sys.exit(1)

    time.sleep(1.5)
    show_status(find_device(token))


if __name__ == "__main__":
    main()
