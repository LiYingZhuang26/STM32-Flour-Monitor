const { Paragraph, TextRun, AlignmentType, PageBreak, Header, Footer, PageNumber } = require('docx');
const { run, bodyPara, h1, h2, h3, emptyLine, FONT_CJK, FONT_EN } = require('./styles');

function coverAndFrontPages() {
  const pages = [];

  // ========== 封面 ==========
  pages.push(emptyLine());
  pages.push(emptyLine());
  pages.push(emptyLine());
  pages.push(emptyLine());
  pages.push(new Paragraph({
    alignment: AlignmentType.CENTER,
    children: [run("2026 届本科生毕业设计", { size: 28, bold: true })],
  }));
  pages.push(emptyLine());
  pages.push(new Paragraph({
    alignment: AlignmentType.CENTER,
    children: [run("基于 STM32 与机智云的面粉厂环境监测系统的设计与实现", { size: 36, bold: true })],
  }));
  pages.push(new Paragraph({
    alignment: AlignmentType.CENTER,
    children: [run("Design and Implementation of Flour Mill Environmental Monitoring System Based on STM32 and Gizwits Cloud Platform", { size: 22 })],
  }));
  pages.push(emptyLine());
  pages.push(emptyLine());

  const infoItems = [
    ["学生姓名：", "李映粧"],
    ["学    院：", "计算机工程学院"],
    ["行政班级：", "23 级物联网工程 01 班"],
    ["学    号：", "2023108380116"],
    ["指导教师：", "邹  怡"],
    ["完成时间：", "2026 年 05 月 10 日"],
  ];
  for (const [label, value] of infoItems) {
    pages.push(new Paragraph({
      alignment: AlignmentType.CENTER,
      children: [run(label, { size: 24 }), run(value, { size: 24, bold: true })],
    }));
  }
  pages.push(new Paragraph({ children: [new PageBreak()] }));

  // ========== 独创性声明 ==========
  pages.push(new Paragraph({
    alignment: AlignmentType.CENTER,
    spacing: { before: 600, after: 300 },
    children: [run("湛江科技学院毕业论文（设计）", { size: 28, bold: true })],
  }));
  pages.push(new Paragraph({
    alignment: AlignmentType.CENTER,
    spacing: { after: 200 },
    children: [run("学位论文独创性声明", { size: 26, bold: true })],
  }));
  pages.push(bodyPara("本人郑重声明：所呈交的学位论文，是本人在导师的指导下，独立进行研究工作所取得的成果。所有数据、图片资料均真实可靠。除文中已经注明引用的内容外，本论文不含任何其他个人或集体已经发表或撰写过的作品或成果。对本文的研究做出重要贡献的个人和集体，均已在文中以明确方式标明。本人完全意识到本声明的法律后果由本人承担。"));
  pages.push(emptyLine());
  pages.push(new Paragraph({
    spacing: { before: 200, after: 100 },
    children: [run("论文作者签名：__________________    日期：2026 年 05 月 10 日", { size: 22 })],
  }));
  pages.push(emptyLine());
  pages.push(new Paragraph({
    alignment: AlignmentType.CENTER,
    spacing: { before: 400, after: 200 },
    children: [run("学位论文版权使用授权书", { size: 26, bold: true })],
  }));
  pages.push(bodyPara("本学位论文作者完全了解学校有关保留、使用学位论文的规定，即：学校有权保留并向国家有关部门或机构送交论文的复印件和电子版，允许论文被查阅和借阅。本人授权湛江科技学院可以将本论文的全部或部分内容编入有关数据库进行检索，可以采用影印、缩印或扫描等复制手段保存和汇编本学位论文。"));
  pages.push(emptyLine());
  pages.push(new Paragraph({
    spacing: { before: 200, after: 100 },
    children: [run("论文作者签名：__________________    日期：2026 年 05 月 10 日", { size: 22 })],
  }));
  pages.push(new Paragraph({
    spacing: { after: 100 },
    children: [run("指导教师签名：__________________    日期：2026 年 05 月 10 日", { size: 22 })],
  }));
  pages.push(new Paragraph({ children: [new PageBreak()] }));

  // ========== 中文摘要 ==========
  pages.push(new Paragraph({
    alignment: AlignmentType.CENTER,
    spacing: { before: 300, after: 200 },
    children: [run("摘要", { size: 32, bold: true })],
  }));
  pages.push(bodyPara("面粉在生产加工过程中会产生大量可燃粉尘，当粉尘浓度达到爆炸极限并遇到点火源时，极易发生粉尘爆炸事故。同时，车间温湿度异常也会影响面粉品质与生产安全。针对传统面粉厂环境监测存在的实时性差、数据难以追溯、无法远程监控等问题，本设计以 STM32F103C8T6 单片机为核心，融合 DHT11 温湿度传感器、MQ-2 烟雾传感器、GP2Y1014AU0F 粉尘传感器和光敏传感器，构建一套面粉厂环境监测系统。"));
  pages.push(bodyPara("系统采用模块化设计，感知层实时采集车间温度、湿度、PM2.5 粉尘浓度、烟雾浓度和光照强度五类环境参数；决策层根据预设阈值在自动模式下联动风扇、加湿器、蜂鸣器等执行机构，实现粉尘超标自动降尘、烟雾超标声光报警、温湿度异常自动调节等功能，阈值可通过本地按键设置并保存至 STM32 内部 Flash；执行层支持 OLED 本地实时显示和多设备联动控制；通信层通过 ESP8266 Wi-Fi 模块接入机智云平台，实现数据远程上报和手机 APP 下发控制指令，支持手动/自动双模式切换，断网时本地监测与报警功能不受影响。"));
  pages.push(bodyPara("在粉尘传感器处理方面，本设计完成了 GP2Y1014AU0F 的零点标定实验（实测零点 800mV）、灵敏度校准和多级中值滤波+一阶低通滤波的抗干扰算法设计，并实现了探头积尘检测与清洁提醒功能。系统经测试，能够稳定运行 72 小时以上，传感器数据采集周期约 1 秒，数据上云延迟约 3~6 秒，本地联动响应小于 1 秒，各项功能指标满足面粉厂环境监测与预警的实际需求。"));
  pages.push(emptyLine());
  pages.push(new Paragraph({
    children: [run("关键词：", { size: 24, bold: true }), run("STM32F103C8T6; 面粉厂环境监测; 机智云; ESP8266; 粉尘防爆; 物联网", { size: 24 })],
  }));
  pages.push(new Paragraph({ children: [new PageBreak()] }));

  // ========== 英文摘要 ==========
  pages.push(new Paragraph({
    alignment: AlignmentType.CENTER,
    spacing: { before: 300, after: 200 },
    children: [run("Abstract", { size: 32, bold: true, font: { ascii: FONT_EN, hAnsi: FONT_EN, eastAsia: FONT_CJK } })],
  }));
  pages.push(new Paragraph({
    indent: { firstLine: 480 },
    spacing: { before: 60, after: 60, line: 360 },
    children: [run("During the flour production process, large amounts of combustible flour dust are generated. When the dust concentration reaches the explosive limit and encounters an ignition source, dust explosion accidents are highly likely to occur. Meanwhile, abnormal temperature and humidity in workshops can also affect flour quality and production safety. To address the problems of poor real-time performance, difficult data tracing, and lack of remote monitoring in traditional flour mill environmental monitoring, this design uses the STM32F103C8T6 microcontroller as the core and integrates a DHT11 temperature-humidity sensor, MQ-2 smoke sensor, GP2Y1014AU0F dust sensor, and light sensor to construct a flour mill environmental monitoring system.", { size: 22, font: { ascii: FONT_EN, hAnsi: FONT_EN, eastAsia: FONT_CJK } })],
  }));
  pages.push(new Paragraph({
    indent: { firstLine: 480 },
    spacing: { before: 60, after: 60, line: 360 },
    children: [run("The system adopts a modular design. The perception layer collects five types of environmental parameters in real time: temperature, humidity, PM2.5 dust concentration, smoke concentration, and light intensity. The decision-making layer links actuators such as fans, humidifiers, and buzzers according to preset thresholds in automatic mode, realizing functions such as automatic dust reduction when dust exceeds standards, acousto-optic alarm when smoke exceeds standards, and automatic adjustment when temperature-humidity is abnormal. Thresholds can be set via local buttons and saved to the internal Flash of the STM32. The execution layer supports real-time local OLED display and multi-device linkage control. The communication layer connects to the Gizwits cloud platform through an ESP8266 Wi-Fi module, enabling remote data upload and mobile APP control command dispatch. The system supports manual/automatic dual mode switching, and local monitoring and alarm functions are not affected when the network is disconnected.", { size: 22, font: { ascii: FONT_EN, hAnsi: FONT_EN, eastAsia: FONT_CJK } })],
  }));
  pages.push(new Paragraph({
    indent: { firstLine: 480 },
    spacing: { before: 60, after: 60, line: 360 },
    children: [run("In terms of dust sensor processing, this design completes the zero-point calibration experiment of GP2Y1014AU0F (measured zero-point 800mV), sensitivity calibration, and the anti-interference algorithm design of multi-level median filtering plus first-order low-pass filtering, and realizes the functions of probe dust accumulation detection and cleaning reminder. After testing, the system can run stably for more than 72 hours, the sensor data collection period is about 1 second, the cloud upload delay is about 3~6 seconds, and the local linkage response is less than 1 second. All functional indicators meet the practical needs of flour mill environmental monitoring and early warning.", { size: 22, font: { ascii: FONT_EN, hAnsi: FONT_EN, eastAsia: FONT_CJK } })],
  }));
  pages.push(emptyLine());
  pages.push(new Paragraph({
    children: [run("Keywords: ", { size: 22, bold: true, font: { ascii: FONT_EN, hAnsi: FONT_EN, eastAsia: FONT_CJK } }),
      run("STM32F103C8T6; Flour Mill Environmental Monitoring; Gizwits Cloud; ESP8266; Dust Explosion Prevention; Internet of Things", { size: 22, font: { ascii: FONT_EN, hAnsi: FONT_EN, eastAsia: FONT_CJK } })],
  }));
  pages.push(new Paragraph({ children: [new PageBreak()] }));

  return pages;
}

module.exports = { coverAndFrontPages };
