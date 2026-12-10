/*
 * ESP8266-01S MQTT 桥接固件（配合 STM32F103C8T6 面粉厂环境监测系统）
 * ------------------------------------------------------------------
 * 作用：作为"WiFi + MQTT"中转，把 STM32 串口发来的数据发布到云，把云端命令转给 STM32。
 *
 * 接线（与 STM32 现有 USART1 一致，波特率 9600）：
 *   ESP8266 RXD  <-  STM32 PA9  (USART1_TX)
 *   ESP8266 TXD  ->  STM32 PA10 (USART1_RX)   [注意用 3.3V 电平/共地]
 *
 * 串口协议：
 *   STM32 -> ESP8266 : 一行 JSON（以 '\n' 结尾），原样发布到 topic_up
 *   ESP8266 -> STM32 : 下行命令包成 <...> 帧发送
 *
 * 烧录：本固件用硬件串口引脚（TXD/RXD），烧录时请先断开 STM32，用 USB 转串口
 *       按 ESP8266-01S 下载接法（RXD/TXD 交叉、CH_PD 拉高、GPIO0 拉低进下载模式）。
 *
 * 需要安装的 Arduino 库：ESP8266 开发板插件 + PubSubClient 库。
 */
#include <ESP8266WiFi.h>
#include <PubSubClient.h>

// ===== 1. WiFi 热点（改成你的热点名/密码）=====
const char* WIFI_SSID = "OPPO A5";
const char* WIFI_PASS = "123456789";

// ===== 2. MQTT 服务器（公共 broker，免注册）=====
const char* MQTT_HOST = "broker.emqx.io";   // 国内连不上可换 broker-cn.emqx.io
const uint16_t MQTT_PORT = 1883;

// ===== 3. 主题（与网页保持一致）=====
const char* TOPIC_UP   = "flourmill/lyj/data";  // 上行：设备 -> 网页
const char* TOPIC_DOWN = "flourmill/lyj/cmd";   // 下行：网页 -> 设备

WiFiClient   espClient;
PubSubClient mqtt(espClient);

#define RX_BUF_SIZE 256
char rxBuf[RX_BUF_SIZE];
uint16_t rxLen = 0;

// ================= WiFi 连接 =================
void setupWiFi(){
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  uint32_t t = millis();
  while(WiFi.status() != WL_CONNECTED && millis() - t < 30000){
    delay(500);
  }
}

// ================= 收到云端命令 =================
void onMqttMessage(char* topic, byte* payload, unsigned int len){
  (void)topic;
  // 下行帧格式：<json>  例如 <{"d":"fan","v":1}>
  Serial.write('<');
  Serial.write(payload, len);
  Serial.write('>');
}

// ================= 连 MQTT =================
void reconnectMqtt(){
  while(!mqtt.connected()){
    String cid = "fm_esp_" + String(ESP.getChipId(), HEX);
    if(mqtt.connect(cid.c_str())){
      mqtt.subscribe(TOPIC_DOWN);
    } else {
      delay(2000);
    }
  }
}

// ================= 上电 =================
void setup(){
  Serial.begin(9600);  // 与 STM32 通信，9600 匹配 USART1
  setupWiFi();
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onMqttMessage);
}

// ================= 主循环 =================
void loop(){
  if(WiFi.status() != WL_CONNECTED){
    setupWiFi();
  }
  if(!mqtt.connected()){
    reconnectMqtt();
  }
  mqtt.loop();

  // 读 STM32 发来的一行 JSON，以 '\n' 结尾，原样发布到上行主题
  while(Serial.available()){
    char c = (char)Serial.read();
    if(c == '\n' || c == '\r'){
      if(rxLen > 0){
        rxBuf[rxLen] = '\0';
        mqtt.publish(TOPIC_UP, rxBuf);
        rxLen = 0;
      }
    } else if(rxLen < RX_BUF_SIZE - 1){
      rxBuf[rxLen++] = c;
    }
  }
}