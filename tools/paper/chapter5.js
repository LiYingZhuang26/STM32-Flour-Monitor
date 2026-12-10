const { run, bodyPara, h1, h2, h3, emptyLine } = require('./styles');

function chapter5() {
  const pages = [];
  pages.push(h1("5 系统软件设计与开发"));

  pages.push(h2("5.1 软件总体架构"));
  pages.push(bodyPara("本系统软件基于 Keil MDK 5 开发环境，使用标准 C 语言编写，编译生成 .hex 固件后通过 ST-Link 烧录至 STM32F103C8T6 内部 Flash。软件采用裸机轮询架构，未引入 FreeRTOS 等实时操作系统，通过主循环配合定时器中断实现多任务调度，结构清晰、运行高效、易于调试。"));
  pages.push(bodyPara("软件工程按功能分层组织为以下目录和文件：SYSTEM 目录存放系统底层功能模块，包括 delay.c（延时）、adcx.c（ADC 采样）、TIM2/3/4.c（定时器中断）、Flash.c（Flash 读写）、usart/usart2/usart3.c（多串口）；HARDWARE 目录按外设分文件夹存放各硬件驱动模块，包括 OLED（oled.c/h + oledfont.h 字库）、DHT11（dht11.c/h）、MQ-2（mq2.c/h）、PM25（PM25.c/h）、BEEP（beep.c/h）、FAN（fan.c/h）、JSQ（jsq.c/h）、KEY（key.c/h）、LED（led.c/h）、Modules（Modules.c/h 传感器数据结构体封装）；Gizwits 目录存放机智云协议解析层，包括 gizwits_protocol.c/h（协议帧解析与生成）和 gizwits_product.c/h（产品逻辑实现）；Utils 目录存放 ringbuffer.c（环形缓冲区）、dataPointTools.c（数据点工具）等通用工具函数；USER 目录存放主函数 main.c、芯片启动文件和 STM32 标准外设库配置文件。"));

  pages.push(h2("5.2 主程序设计"));
  pages.push(bodyPara("主程序入口位于 USER/main.c 的 main() 函数，执行流程为：首先完成所有硬件外设初始化（时钟、GPIO、ADC、定时器、串口、I2C）→ 初始化 OLED 显示 → 读取 Flash 中保存的阈值参数 → 初始化各传感器模块 → 开启独立看门狗 → 进入主循环。"));
  pages.push(bodyPara("主循环按以下固定时序依次执行各任务模块，每个任务模块均设置了独立的执行间隔和计数器："));
  pages.push(bodyPara("（1）DHT11 读取：每 2 秒执行一次，调用 dht11_read() 函数，成功则更新全局 temp/humi 变量，失败则保留上次有效值，连续失败 3 次置 E1 错误码标志。"));
  pages.push(bodyPara("（2）PM2.5 粉尘采样：每 1 秒执行一次，先驱动 PB10 点亮探头红外 LED → ADC 采样 PA6 电压 → 乘以 11 还原分压 → 换算浓度 → 31 点中值滤波 → 一阶低通滤波（50% 新值 / 50% 旧值）→ 更新 dustVol（探头电压 mV）和 dust 浓度（μg/m³）。"));
  pages.push(bodyPara("（3）MQ-2 烟雾采样与光敏采样：每轮主循环都执行，ADC 分别采样 PA1 和 PA2 → 滤波 → 更新 smokeVol 和 lightRaw 数值。"));
  pages.push(bodyPara("（4）自动控制逻辑：每轮主循环执行一次（自动模式下），先清零所有执行机构状态（driveData 结构体），然后按优先级顺序判断：烟雾/粉尘超标（最高）→ 置风扇 + 蜂鸣器 + 加湿器（烟雾超标时加湿器保持关）→ 温度超标 → 置风扇 → 湿度异常 → 置加湿器或风扇 → 将判断结果输出到各 GPIO 引脚。手动模式下跳过此步。"));
  pages.push(bodyPara("（5）OLED 屏幕刷新：每轮主循环都执行，但仅在数值发生变化（temp/humi/dust/smoke 等变量与上次不同）或用户切换页面时才真正重绘屏幕，避免无意义的持续刷新消耗资源。"));
  pages.push(bodyPara("（6）ESP8266 串口中断与协议解析：USART1 接收中断持续将 ESP8266 发来的字节存入环形缓冲区 ring_buffer，主循环中轮询检查缓冲区是否有完整协议帧，有则调用 gizwits_protocol.c 中的解析函数处理，若解析到云端下发的控制指令则立即执行对应的设备开关操作。"));
  pages.push(bodyPara("（7）数据上报机智云：每 6 秒执行一次（与机智云平台的上报频率限制匹配，短于 6 秒会被云端丢弃），按定长协议格式（动作码 0x04）完整打包四字段（温度、湿度、PM2.5、烟雾）发送，避免分字段上报导致的云端数据拼接错位。开关状态变化时单独上报，每包仅含一个开关字段。"));
  pages.push(bodyPara("（8）按键事件处理：每轮主循环扫描 KEY1~KEY4 引脚状态，检测到低电平则记录按键编号和持续时间（长按 ≥1 秒判定为 KEY1 长按），执行对应的功能（模式切换、页面切换、阈值调整等）。主循环末尾清空按键事件残留，防止一次按键触发多次。"));
  pages.push(bodyPara("（9）看门狗喂狗：主循环末尾执行 IWDG_Feed()，若主循环因意外跑飞卡住超过看门狗超时时间，STM32 将自动复位，保证系统长期运行的可靠性。"));

  pages.push(h2("5.3 自动控制逻辑设计"));
  pages.push(bodyPara("自动控制逻辑是本系统的核心决策模块，负责根据实时传感器数据和阈值判断结果，生成执行机构（风扇、加湿器、蜂鸣器）的联动控制决策。控制逻辑采用\"先清零后按序置位\"的优先级模式，解决多条件同时满足时的执行机构互斥问题。"));
  pages.push(bodyPara("决策优先级从高到低依次为："));
  pages.push(bodyPara("优先级 1（最高）——烟雾浓度超标（超过烟雾阈值）：驱动风扇排风、蜂鸣器间断鸣叫（响 0.5s 停 0.5s）、加湿器保持关闭（避免水蒸汽与烟雾同时扩散）。"));
  pages.push(bodyPara("优先级 2（次高）——PM2.5 粉尘浓度超标（超过粉尘阈值）：驱动风扇排风、蜂鸣器连续长鸣、加湿器开启（喷雾可吸附沉降空气中的粉尘颗粒）。"));
  pages.push(bodyPara("优先级 3——温度超限（超过温度上限）：驱动风扇排风降温。"));
  pages.push(bodyPara("优先级 4——湿度过低（低于湿度下限）：驱动加湿器喷雾增湿。"));
  pages.push(bodyPara("优先级 5（最低）——湿度过高（超过湿度上限）：驱动风扇排风除湿。"));
  pages.push(bodyPara("实际执行时，每轮控制周期内先将 driveData 结构体所有设备标志清零，然后按上述优先级从高到低依次判断每个条件是否成立，成立则置位对应设备标志。这样当多个条件同时满足时，高优先级条件的置位会覆盖低优先级的清零，确保安全类功能（烟雾/粉尘报警）始终被优先执行。"));
  pages.push(bodyPara("此外，系统设置了报警解除的回差值，避免数值在阈值附近波动导致执行机构频繁开关：粉尘阈值为 75 μg/m³，报警解除点约为 60 μg/m³（回差 15）；烟雾阈值为 20 AD，报警解除点约为 10 AD（回差 10）。回差在代码中通过单独的变量管理，避免反复触发。"));

  pages.push(h2("5.4 传感器驱动软件设计"));

  pages.push(h3("5.4.1 DHT11 驱动"));
  pages.push(bodyPara("DHT11 驱动位于 HARDWARE/DHT11/dht11.c，核心函数为 u8 DHT11_Read(void)。函数实现了完整的单总线通信时序：主机 PA0 配置为输出 → 拉低 20ms 发送起始信号 → 释放等待 DHT11 响应 → PA0 切换为输入 → 等待 DHT11 拉低 80μs 表示响应 → 拉高 80μs → 依次读取 40 位数据（每位数据先等待 50μs 低电平 → 延时 30μs → 若此时仍为高则数据位为 '1'，否则为 '0' → 等待剩余时间）。读完 40 位后校验和校验成功则更新全局 temp、humi 变量。读取失败返回 1，主循环根据返回值决定是否保留旧值。"));

  pages.push(h3("5.4.2 GP2Y1014AU0F 粉尘传感器驱动"));
  pages.push(bodyPara("粉尘传感器驱动位于 HARDWARE/PM25/PM25.c，核心处理流程：（1）驱动 PB10 输出高电平点亮探头红外 LED；（2）延时 200ms 让 LED 稳定；（3）调用 ADC 采样函数读取 PA6 电压；（4）乘以 11 还原分压电路；（5）换算浓度：(还原电压 mV − ZERO_MV) × UG_PER_MV，其中 ZERO_MV=800、UG_PER_MV=0.2；（6）存入采样缓冲区；（7）每 31 个采样点做一次中值滤波（排序取中间值）；（8）一阶低通滤波：filtered = 0.5 × new_median + 0.5 × old_filtered，响应速度约数秒；（9）判断是否超过报警阈值和零点漂移告警。驱动文件中还定义了 PM25_ResetCleanTimer() 函数用于清零积尘计时。"));

  pages.push(h3("5.4.3 MQ-2 和光敏 ADC 采样"));
  pages.push(bodyPara("MQ-2 和光敏传感器均通过 STM32 ADC1 采样，配置 ADC1 的通道 1（PA1）、通道 2（PA2）和通道 6（PA6），单次转换模式，12 位分辨率，参考电压 3.3V。ADC 采样函数位于 SYSTEM/adc/adcx.c，返回值为 0~4095 的整数值。MQ-2 的浓度换算公式需使用 3.3V 作为参考电压（而非常见的 5V）：浓度（ppm）= (AD_RAW / 4095) × 3.3V / 参考电阻比例系数。光敏传感器的光强数值通过 ADC 原始值取反计算：光照强度 = 4095 − ADC_RAW，数值越大表示光线越强。"));

  pages.push(h2("5.5 机智云协议设计"));
  pages.push(h3("5.5.1 STM32 与 ESP8266 的通信方式"));
  pages.push(bodyPara("STM32 通过 USART1（PA9/PA10）与 ESP8266-01S 进行 UART 串口通信，波特率 9600。STM32 是主控，负责发起数据上报和处理接收的控制指令；ESP8266 是通信协处理器，内部运行机智云 GAgent 固件，负责处理 Wi-Fi 连接、MQTT 协议、机智云平台绑定等全部网络层工作。STM32 端无需实现任何 TCP/IP 或 MQTT 协议栈，只需按照 GAgent 固件约定的协议格式与 ESP8266 交互。"));

  pages.push(h3("5.5.2 机智云数据点定义"));
  pages.push(bodyPara("在机智云开发者平台上创建产品后，定义以下数据点：（1）只读数据点——温度（temperature，数值类型）、湿度（humidity，数值类型）、PM2.5 浓度（PM25，数值类型）、烟雾浓度（smoke，数值类型）、探头电压（dv，数值类型）；（2）可写数据点——LED 灯（Led，布尔类型）、风扇（FAN，布尔类型）、加湿器（JSQ，布尔类型）、控制模式（control_mode，数值类型，范围 0~1）。数据点标识名的大小写必须与 STM32 端代码中 gizwits_protocol.h 的定义完全一致，如 Led 的 L 必须大写、FAN 全大写、JSQ 全大写，否则云端无法正确解析。"));

  pages.push(h3("5.5.3 数据上报协议"));
  pages.push(bodyPara("本系统采用机智云定长协议进行数据上报。定长协议每个数据包固定 15 字节：帧头 0xFFFF（2 字节）、命令字 0x01（1 字节）、动作码 0x04（1 字节，表示主动上报）、数据载荷 9 字节、CRC 校验 2 字节。数据载荷按顺序依次包含：1 字节校验和、1 字节标志位（flags）、温度（1 字节整数）、湿度（1 字节整数）、PM2.5 浓度（2 字节 16 位整数）、烟雾（1 字节整数）、探头电压 dv（2 字节 16 位整数）。"));
  pages.push(bodyPara("数据上报频率限制为不短于 6 秒（机智云平台对定长协议的上报频率限制），实际代码中设置为每 6 秒执行一次完整上报。所有只读数据点（温度、湿度、PM2.5、烟雾）在同一包内完整上报，避免分字段上报导致的云端数据拼接错位问题。开关状态变化时单独上报，每包仅含一个开关字段。"));

  pages.push(h3("5.5.4 控制指令下发解析"));
  pages.push(bodyPara("机智云云端下发的控制命令存在定长和变长两种协议格式，代码需按载荷长度自动识别。定长协议每个数据包固定 15 字节，变长协议数据载荷长度根据具体下发的数据点不同而变化。两种格式的控制指令共用相同的标志位定义：Led 对应 bit0、FAN 对应 bit1、JSQ 对应 bit2、control_mode 对应 bit3。"));
  pages.push(bodyPara("协议解析代码位于 Gizwits/gizwits_protocol.c，核心解析流程：（1）从环形缓冲区中查找帧头 0xFFFF；（2）识别命令字（0x01 数据上报回应、0x02 控制指令、0x03 状态读取回应）；（3）对于命令字 0x02 的控制指令，按载荷长度判断是定长还是变长格式，然后按固定位定义解析各数据点的值（0 表示关闭，1 表示开启）；（4）解析完成后回调 gizwits_product.c 中的设备控制函数，执行对应的 GPIO 输出操作。"));
  pages.push(bodyPara("读状态应答（命令字 0x01）仅返回温度、湿度、PM2.5、烟雾四个只读数据点，不可携带可写开关字段，否则会导致云端解析时整体数据错位，出现 App 显示的开关状态丢失的问题。应答包长度必须按实际数据长度发送，不可按结构体 sizeof 长度发送。"));

  pages.push(h2("5.6 阈值设置与 Flash 存储"));
  pages.push(bodyPara("系统的四个阈值参数（温度上限 temp_high、湿度下限 humi_low、PM2.5 报警阈值 pm25_warn、烟雾报警阈值 smoke_warn）均存储在 STM32F103C8T6 的内部 Flash 中，地址为 0x0800F000（位于固件末尾的最后一页，Flash 擦除按页进行，每页 2KB）。Flash 擦除和写入的时序函数位于 SYSTEM/flash/Flash.c。"));
  pages.push(bodyPara("阈值设置模式的操作流程：长按 KEY1（≥1 秒）进入设置模式 → OLED 切换到阈值设置页面，第一行显示 TEMP_H，第二行显示 HUMI_L，第三行显示 PM25_W，第四行显示 SMOKE_W → KEY2 切换当前设置项 → KEY3 调整数值（长按快速调整，短按微调）→ 短按 KEY1 保存设置并返回主界面。保存时执行 Flash 擦除（Flash_ErasePage(ADDR)）→ 写入四字节整数数组（Flash_WriteData(ADDR, ptr, 4)）→ 校验读回值是否一致，确保断电后参数不丢失。"));

  pages.push(h2("5.7 网页控制台与 Python 控制脚本"));
  pages.push(bodyPara("为弥补手机 APP 在调试场景下的不足，本设计额外开发了两个辅助工具：（1）基于 Python Flask + MQTT 协议的网页控制台（tools/gizwits_web.py + 网页控制台/index.html），可在本地局域网或公网访问，提供更丰富的传感器实时数值展示（含探头电压 mV 和 CLEAN DUST 积尘告警提示）、设备离线状态提示和指令送达校验功能；（2）基于 Python 的独立控制脚本（tools/gizwits_control.py + 控制设备.bat 批处理文件），可一键选择控制功能（开灯/关灯/开风扇/关风扇/切换模式/读取数据），方便答辩演示。"));
  pages.push(bodyPara("网页控制台的核心功能包括：实时数据卡片显示（每 1.5 秒刷新一次）、设备在线状态指示（数据延迟超过 45 秒显示离线）、云端兜底取数（每 4 秒从机智云拉一次数据）、远程控制按钮（支持 10 秒本地回显保持，避免云端旧快照覆盖）、串口控制台页面展示 ESP8266 原始通信日志。两个工具均已适配机智云测试沙箱环境（stage.gizwits.com），与开发阶段使用的产品环境一致。"));

  pages.push(emptyLine());
  return pages;
}

module.exports = { chapter5 };
