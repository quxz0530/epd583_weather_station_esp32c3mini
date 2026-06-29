# Function

## 硬件接线

适用于 Waveshare `ESP32-C3 mini`。

```c
#define CS_PIN   8
#define SCK_PIN  7
#define MOSI_PIN 6
#define DC_PIN   5
#define RST_PIN  4
#define BUSY_PIN 3
```

5.83 寸黑白墨水屏驱动定义：

```cpp
GxEPD2_BW<GxEPD2_583_T8, GxEPD2_583_T8::HEIGHT> display(
    GxEPD2_583_T8(/*CS=*/CS_PIN, /*DC=*/DC_PIN, /*RST=*/RST_PIN, /*BUSY=*/BUSY_PIN));
```

## 当前功能

- 天气显示：当前温度、当前天气、AQI、明天预报
- 日历显示：阳历日期、农历、星期、节气
- WiFiManager 配网
- Web 页面下拉选择城市
- NVS 持久化保存城市配置
- 深度睡眠，30 分钟唤醒一次
- `BOOT` 按键触发配置模式
