# 基于 STM32 与机智云的面粉厂环境监测系统

面向面粉厂车间的粉尘、烟雾、温湿度、光照实时监测与自动处置系统。以 STM32F103C8T6 为主控，通过 DHT11、MQ-2、GP2Y1014AU0F、光敏电阻采集环境数据，OLED 本地显示，超阈值时自动启动风扇/加湿器并声光报警；同时经 ESP8266 接入机智云平台，实现数据上云、手机远程查看与远程控制。

## 功能特性

- **多参数采集**：温度、湿度、烟雾浓度、PM2.5/粉尘浓度、光照强度
- **本地显示**：0.96 寸 OLED 分页显示，自动/手动/设置三种模式
- **自动控制**：粉尘或烟雾超阈值自动开启排风扇，湿度不足自动开启加湿器
- **声光报警**：粉尘超标连续鸣叫，烟雾超标间断鸣叫，RGB 指示灯跟随状态变化
- **阈值可调**：按键现场修改报警阈值，写入 STM32 内部 Flash，掉电不丢失
- **传感器自检**：DHT11 读取出错显示错误码，粉尘探头无输出/饱和时提示清洁
- **数据上云**：ESP8266 + 机智云，2 秒一次上报，手机 App / 网页均可远程查看与控制
- **可靠性**：独立看门狗，ESP8266 通信超时自动判离线并重新初始化

## 系统架构

```
          ┌──────────────┐   USART1 9600   ┌──────────┐    Wi-Fi    ┌──────────┐
 传感器 ──►│ STM32F103C8T6│◄───────────────►│ ESP8266  │◄───────────►│ 机智云云平台 │
          │   OLED 显示   │                 └──────────┘             └────┬─────┘
 执行器 ◄──│  按键/报警    │                                              │
          └──────────────┘                                   手机 App / 网页控制台
```

## 硬件清单

| 器件 | 型号 | 说明 |
| --- | --- | --- |
| 主控 | STM32F103C8T6 | 最小系统板，72 MHz |
| 温湿度 | DHT11 | 单总线数字输出 |
| 烟雾 | MQ-2 | 模拟量输出 |
| 粉尘 | GP2Y1014AU0F | 光学粉尘传感器，模拟量输出 |
| 光照 | 光敏电阻模块 | AO 模拟量 + DO 开关量 |
| 显示 | 0.96" OLED | I2C 接口 SSD1306 |
| 通信 | ESP8266 | 串口 AT 固件，接入机智云 |
| 执行 | 继电器 + 排风扇 / 加湿器 | 高电平触发 |
| 报警 | 有源蜂鸣器 + RGB LED | 声音 + 颜色提示 |
| 输入 | 4 个独立按键 | 模式切换与阈值设置 |

## 引脚分配

| 功能 | 引脚 |
| --- | --- |
| DHT11 DATA | PA0 |
| MQ-2 AO | PA1 (ADC1) |
| 光敏 AO / DO | PA2 (ADC2) / PB5 |
| RGB 灯 R/G/B | PA3 / PA4 / PA5 |
| GP2Y1014AU0F AO / LED | PA6 (ADC6) / PB10 |
| OLED SCL / SDA | PB6 / PB7 |
| 有源蜂鸣器 | PB0 |
| 风扇继电器 IN | PB1 |
| 加湿器继电器 IN | PB3 |
| 按键 KEY1~KEY4 | PB12 / PB13 / PB14 / PB15 |
| ESP8266 TXD / RXD | PA10 / PA9 (USART1, 9600) |

## 代码结构

```
3.适配代码（STM32F103C8T6-Keil工程）/
├── USER/                主程序 main.c、中断服务、Keil 工程文件
├── HARDWARE/            传感器与执行器驱动
│   ├── DHT11/  PM25/  MQ-2/  OLED/  FAN/  MOTOR/  KEY/  LED/  BEEP/
│   └── MODULES/         传感器数据结构与阈值定义
├── Gizwits/             机智云协议栈（数据点定义、协议解析、串口收发）
├── SYSTEM/              延时、ADC、串口、定时器、Flash 读写
├── STM32F10x_FWLib/     ST 标准外设库
└── Utils/               环形缓冲、数据点工具
```

## 编译与烧录

1. Keil MDK5 打开 `3.适配代码（STM32F103C8T6-Keil工程）/USER/STM32_YFCDZ.uvprojx`
2. 编译（F7），确认 0 Error
3. ST-Link / DAP-Link 连接 SWD，下载（F8）
4. 首次上电后通过机智云 App 为 ESP8266 配网（AirLink 一键配网）

## 云端配置

- 在机智云开发者中心创建产品，数据点与 `Gizwits/gizwits_protocol.h` 中的 `PRODUCT_KEY` 对应
- 数据点：温度、湿度、烟雾、PM2.5、光照（只读上报）；风扇、加湿器、模式（可写下发）
- 上报周期 2 s，云端可查看历史曲线并下发控制指令

## 本地运行（网页控制台 / 控制脚本）

电脑端脚本用于不依赖手机 App 查看数据、下发控制指令，需要 Python 3.8+ 和可访问机智云开放接口的网络。

安装依赖：

```bash
pip install -r requirements.txt
```

启动网页控制台（Windows 也可直接双击 `启动网页控制台.bat`）：

```bash
python tools/gizwits_web.py
```

浏览器访问 `http://127.0.0.1:8000`；手机与电脑连同一 WiFi 时访问 `http://<电脑局域网IP>:8000`。

命令行控制（也可双击 `控制设备.bat`）：

```bash
python tools/gizwits_control.py            # 查看一次设备状态
python tools/gizwits_control.py fan on     # 开风扇
python tools/gizwits_control.py led off    # 关 RGB 灯
python tools/gizwits_control.py monitor    # 持续刷新
```

首次运行会提示输入机智云账号密码（也可用环境变量 `GIZWITS_USER` / `GIZWITS_PASSWORD` 提供），登录令牌缓存在 `tools/.gizwits_token.json`，该文件不入库。

## 辅助工具

- `网页控制台/index.html`：本地网页版监控与控制界面
- `tools/gizwits_web.py`：通过机智云 OpenAPI 拉取数据并本地展示
- `tools/airlink_sim.py`：模拟 AirLink 一键配网广播包（调试用）

## 说明

- `PRODUCT_KEY` / `PRODUCT_SECRET` 为设备端接入机智云所需的产品标识，仅对应本产品，不含任何账号与密码。
- 云端功能依赖本项目在机智云平台创建的产品与已绑定设备，他人复现需自建产品并替换上述标识，否则只能本地采集与显示。
- 论文、开题报告等个人文档未包含在本仓库中。
