// 机智云 AirLink / ESP-TOUCH 配网广播（Node.js 版，与 airlink_sim.py 算法一致）
// 用法: node airlink_sim.js <WiFi密码> [广播地址]
const dgram = require('dgram');
const { execSync } = require('child_process');

const TARGET_PORT = 7001;
const EXTRA_LEN = 40;
const EXTRA_HEAD_LEN = 5;
const INTERVAL = 8;
const GUIDE_TIMEOUT = 2000;
const DATA_TIMEOUT = 4000;
const TOTAL_TIME = 45000;

function mkTable() {
  const t = [];
  for (let d = 0; d < 256; d++) {
    let rem = d;
    for (let i = 0; i < 8; i++) rem = (rem & 1) ? ((rem >> 1) ^ 0x8c) : (rem >> 1);
    t.push(rem & 0xff);
  }
  return t;
}
const CRC_TABLE = mkTable();
function crc8(data, value = 0) {
  for (const b of data) value = CRC_TABLE[(b ^ value) & 0xff];
  return value & 0xff;
}

function dataCode(c, index) {
  const dh = (c >> 4) & 0x0f, dl = c & 0x0f;
  const crcv = crc8([c, index]);
  const ch = (crcv >> 4) & 0x0f, cl = crcv & 0x0f;
  const b = [0x00, (ch << 4) | dh, 0x01, index & 0xff, 0x00, (cl << 4) | dl];
  return [
    EXTRA_LEN + ((b[0] << 8) | b[1]),
    EXTRA_LEN + ((b[2] << 8) | b[3]),
    EXTRA_LEN + ((b[4] << 8) | b[5]),
  ];
}

function buildDatum(ssid, pwd, bssid, ip) {
  const totalLen = EXTRA_HEAD_LEN + ip.length + pwd.length + ssid.length;
  const ssidCrc = crc8(ssid);
  const bssidCrc = crc8(bssid);

  let entries = [];
  let totalXor = 0;

  entries.push([totalLen, 0]); totalXor ^= totalLen;
  entries.push([pwd.length, 1]); totalXor ^= pwd.length;
  entries.push([ssidCrc, 2]); totalXor ^= ssidCrc;
  entries.push([bssidCrc, 3]); totalXor ^= bssidCrc;

  ip.forEach((b, i) => { totalXor ^= b; entries.push([b, EXTRA_HEAD_LEN + i]); });
  pwd.forEach((b, i) => { totalXor ^= b; entries.push([b, EXTRA_HEAD_LEN + ip.length + i]); });
  ssid.forEach((b, i) => { totalXor ^= b; entries.push([b, EXTRA_HEAD_LEN + ip.length + pwd.length + i]); });

  entries.splice(4, 0, [totalXor, 4]);

  let ins = EXTRA_HEAD_LEN;
  for (const b of bssid) {
    const item = [b, totalLen];
    if (ins >= entries.length) entries.push(item); else entries.splice(ins, 0, item);
    ins += 4;
  }

  const u8s = [];
  for (const [c, idx] of entries) u8s.push(...dataCode(c, idx));
  return u8s;
}

const GUIDE_U8S = [515, 514, 513, 512];

function getWifiInfo() {
  const out = execSync('netsh wlan show interfaces', { encoding: 'utf8' });
  const ssid = /^\s*SSID\s*:\s*(\S.*)$/m.exec(out);
  const bssid = /^\s*AP BSSID\s*:\s*([0-9a-fA-F:]{17})/m.exec(out);
  const band = /^\s*Band\s*:\s*(.+)$/m.exec(out);
  const auth = /^\s*Authentication\s*:\s*(.+)$/m.exec(out);
  if (!ssid || !bssid) { console.error('[!] 没读到 WiFi 信息，请确认电脑已连上 WiFi'); process.exit(1); }
  return {
    ssid: ssid[1].trim(),
    bssid: bssid[1].trim(),
    band: band ? band[1].trim() : '?',
    auth: auth ? auth[1].trim() : '?',
  };
}

function getLocalIp(cb) {
  const s = dgram.createSocket('udp4');
  s.connect(80, '223.5.5.5', () => {
    const ip = s.address().address;
    s.close();
    cb(ip);
  });
  s.on('error', () => { s.close(); cb('0.0.0.0'); });
}

const pwdStr = process.argv[2];
if (!pwdStr) { console.log('用法: node airlink_sim.js <WiFi密码> [广播地址]'); process.exit(1); }
const target = process.argv[3] || '255.255.255.255';

const info = getWifiInfo();
getLocalIp((ip) => {
  console.log('='.repeat(52));
  console.log('  SSID     :', info.ssid);
  console.log('  BSSID    :', info.bssid);
  console.log('  频段/加密:', info.band, '/', info.auth);
  console.log('  电脑 IP  :', ip);
  console.log('  广播到   :', target, '端口', TARGET_PORT);
  console.log('='.repeat(52));

  const ssidB = Buffer.from(info.ssid, 'utf8');
  const pwdB = Buffer.from(pwdStr, 'utf8');
  const bssidB = Buffer.from(info.bssid.split(':').map((x) => parseInt(x, 16)));
  const ipB = Buffer.from(ip.split('.').map(Number));

  const datum = buildDatum(ssidB, pwdB, bssidB, ipB);
  console.log('数据码:', Math.floor(datum.length / 3), '个字符 ->', datum.length, '个包');
  console.log('开始广播... 请把模块上电进入 AirLink(一键配网)模式\n');

  const sock = dgram.createSocket('udp4');
  sock.bind(0, ip, () => {
    try { sock.setBroadcast(true); } catch (e) {}
    const cache = {};
    const sendLen = (n) => {
      if (n <= 0) return;
      let p = cache[n] || (cache[n] = Buffer.alloc(n, 0x31));
      sock.send(p, 0, n, TARGET_PORT, target, () => {});
    };
    const start = Date.now();
    const tick = () => {
      if (Date.now() - start > TOTAL_TIME) {
        console.log(`\n[${TOTAL_TIME / 1000} 秒] 本轮广播结束`);
        sock.close();
        return;
      }
      const t0 = Date.now();
      while (Date.now() - t0 < GUIDE_TIMEOUT) {
        for (const n of GUIDE_U8S) sendLen(n);
        const busy = Date.now();
        while (Date.now() - busy < INTERVAL) {}
      }
      console.log(`[${((Date.now() - start) / 1000).toFixed(1)}s] 引导码已发, 开始发数据码...`);
      const t1 = Date.now();
      while (Date.now() - t1 < DATA_TIMEOUT) {
        for (const n of datum) {
          sendLen(n);
          const busy = Date.now();
          while (Date.now() - busy < INTERVAL) {}
          if (Date.now() - start > TOTAL_TIME) break;
        }
      }
      setImmediate(tick);
    };
    tick();
  });
  sock.on('error', (e) => console.error('[!] socket 错误:', e.message));
});
