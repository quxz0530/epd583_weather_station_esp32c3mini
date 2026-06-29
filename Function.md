// for waveshare C3mini
#define CS_PIN 8
#define SCK_PIN 7
#define MOSI_PIN 6
#define DC_PIN 5
#define RST_PIN 4
#define BUSY_PIN 3 

// 定义 5.83 寸墨水屏驱动
// GxEPD2_BW<GxEPD2_583_T8, GxEPD2_583_T8::HEIGHT> display(GxEPD2_583_T8(
//     /*CS=*/CS_PIN, /*DC=*/DC_PIN, /*RST=*/RST_PIN, /*BUSY=*/BUSY_PIN));


                                                                                       
  功能：
  - 天气显示：当前温度/天气、AQI、明天预报
  - 日历显示：阳历日期、农历、星期、节气                                                     
  - WiFiManager 配网 + Web 界面选择城市 
  - NVS 持久化存储城市                                                                   
  - 深度睡眠 30 分钟唤醒一次
  - 按键触发配置模式 
  



codex resume 019f0c26-59b9-79e0-9abc-d1efb5a52dcf
