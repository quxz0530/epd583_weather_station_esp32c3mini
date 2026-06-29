#include <Arduino.h>
#include <Fonts/FreeMonoBold9pt7b.h> // 可选字体
#include <GxEPD2_BW.h>
#include <U8g2_for_Adafruit_GFX.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <esp_task_wdt.h>
#include <Preferences.h>
#include <nvs_flash.h>

#include <weather_data.h>
#include <esp_sleep.h>

#include <MiSans16.h>
#include <MiSans24.h>
#include <MiSans36.h>
#include <MiSans48.h>
#include <MiSans_number64.h>

#include <qweathericon36.h>
#include <Mi_number_96.h>
#include <weatherIcon100.h> //天气图标
#include <map>              //包含C++语言<map>的容器，处理一对一映射

#include <wannianli.h>
#include <time_api.h>

void configureDeepSleep();
void feedWatchdog();
bool connectWiFiWithTimeout();
void enterConfigMode();
void normalMode();
String loadCityFromStorage();
void saveCityToStorage(const String& city);

// 定义休眠时间（30分钟，单位：微秒）
#define SLEEP_TIME_US 30 * 60 * 1000000ULL

// WiFi 连接超时时间 (秒)
#define WIFI_CONNECT_TIMEOUT_SEC 30
// WiFiManager 配置超时时间 (秒)
#define WIFIMANAGER_TIMEOUT_SEC 120
// 看门狗超时时间 (秒)
#define WDT_TIMEOUT_SEC 60

// 按键配置
#define BUTTON_PIN 0  // GPIO 0，低电平触发
#define CONFIG_MODE_TIMEOUT_SEC 300  // 配置模式超时 5 分钟

// 根据ESP32 epd driverboard, 不能更改
#define CS_PIN 15
#define SCK_PIN 13
#define MOSI_PIN 14
#define DC_PIN 27
#define RST_PIN 26
#define BUSY_PIN 25

// 定义 5.83 寸墨水屏驱动
// GxEPD2_BW<GxEPD2_583_T8, GxEPD2_583_T8::HEIGHT> epd(GxEPD2_583_T8(
//     /*CS=*/CS_PIN, /*DC=*/DC_PIN, /*RST=*/RST_PIN, /*BUSY=*/BUSY_PIN));

GxEPD2_BW<GxEPD2_583_GDEQ0583T31, GxEPD2_583_GDEQ0583T31::HEIGHT> epd(GxEPD2_583_GDEQ0583T31(
    /*CS=*/CS_PIN, /*DC=*/DC_PIN, /*RST=*/RST_PIN, /*BUSY=*/BUSY_PIN));
U8G2_FOR_ADAFRUIT_GFX u8g2_for_adafruit_gfx;

// 天气图标和code对应的关系
std::map<String, char> text_map_day0{
    {"0", 'a'},
    {"1", 'b'},
    {"4", 'c'},
    {"5", 'd'},
    {"6", 'e'},
    {"7", 'd'},
    {"8", 'e'},
    {"9", 'f'},
    {"10", 'g'},
    {"11", 'h'},
    {"12", 'h'},
    {"13", 'i'},
    {"14", 'j'},
    {"15", 'k'},
    {"16", 'l'},
    {"17", 'l'},
    {"18", 'l'},
    {"19", 'm'},
    {"20", 'n'},
    {"21", 'o'},
    {"22", 'p'},
    {"23", 'p'},
    {"24", 'p'},
    {"25", 'p'},
    {"26", 'q'},
    {"27", 'q'},
    {"28", 'r'},
    {"29", 'r'},
    {"30", 's'},
    {"31", 't'},
    {"32", 'u'},
    {"33", 'u'},
    {"34", 'v'},
    {"35", 'v'},
    {"36", 'w'},
};

std::map<String, char> text_map_day1{
    {"0", '0'},
    {"1", '5'},
    {"4", '4'},
    {"5", '1'},
    {"6", '6'},
    {"7", '1'},
    {"8", '6'},
    {"9", '4'},
    {"10", '9'},
    {"11", ';'},
    {"12", '<'},
    {"13", '>'},
    {"14", '?'},
    {"15", '@'},
    {"16", 'C'},
    {"17", 'C'},
    {"18", 'C'},
    {"19", 'F'},
    {"20", 'A'},
    {"21", 'V'},
    {"22", 'O'},
    {"23", 'P'},
    {"24", 'Q'},
    {"25", 'R'},
    {"26", 'q'},
    {"27", 'a'},
};

// baidumap city与code对应关系
std::map<String, String> city_code_map{
    {"jincheng", "140500"},
    {"beijing", "110100"},
    {"taiyuan", "140100"},
    {"xiamen", "350200"},
};

WeatherInfo weatherInfo;
TimeInfo timeInfo;
WannianliInfo wanninaliInfo;

// 喂狗函数
void feedWatchdog()
{
  esp_task_wdt_reset();
}

// 带超时的 WiFi 连接
bool connectWiFiWithTimeout()
{
  WiFiManager wifiManager;

  // 设置 WiFiManager 超时时间
  wifiManager.setConfigPortalTimeout(WIFIMANAGER_TIMEOUT_SEC);
  wifiManager.setConnectTimeout(WIFI_CONNECT_TIMEOUT_SEC);

  // 设置回调，在配置模式下喂狗防止复位
  wifiManager.setAPCallback([](WiFiManager *myWiFiManager)
                            {
    Serial.println("进入配网模式...");
    feedWatchdog(); });

  // 尝试自动连接
  bool connected = wifiManager.autoConnect("ESP32-Setup");

  if (!connected)
  {
    Serial.println("配网失败或超时");
    return false;
  }

  Serial.println("WiFi 连接成功");
  return true;
}

// 初始化 NVS
bool initNVS()
{
  esp_err_t ret = nvs_flash_init();
  if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    Serial.println("NVS 需要格式化，正在擦除...");
    ESP_ERROR_CHECK(nvs_flash_erase());
    ret = nvs_flash_init();
  }
  if (ret != ESP_OK) {
    Serial.println("NVS 初始化失败！");
    return false;
  }
  Serial.println("NVS 初始化成功");
  return true;
}

// 从存储中读取城市
String loadCityFromStorage()
{
  // 确保 NVS 已初始化
  initNVS();

  Preferences prefs;
  // 先用读写模式打开（如果不存在会创建）
  bool opened = prefs.begin("weather", false);
  if (!opened) {
    Serial.println("Preferences 打开失败，使用默认城市");
    return "jincheng";
  }
  String city = prefs.getString("city", "jincheng");  // 默认晋城
  prefs.end();
  Serial.println("从存储读取城市: [" + city + "]");
  return city;
}

// 保存城市到存储
void saveCityToStorage(const String& city)
{
  // 确保 NVS 已初始化
  initNVS();

  Preferences prefs;
  bool opened = prefs.begin("weather", false);  // 读写模式
  if (!opened) {
    Serial.println("Preferences 打开失败，无法保存城市");
    return;
  }
  size_t written = prefs.putString("city", city);
  prefs.end();
  if (written > 0) {
    Serial.println("城市已保存: [" + city + "]，写入字节: " + String(written));
  } else {
    Serial.println("城市保存失败！");
  }
}

// 全局变量用于在回调中访问
String g_currentCity;
String g_newCity;
bool g_configSaved = false;
WiFiManagerParameter* g_cityParam = nullptr;

// WiFi 配置保存回调函数
void saveConfigCallback()
{
  Serial.println("\n========== WiFiManager WiFi保存回调触发 ==========");
  g_configSaved = true;
}

// 参数保存回调函数 - 直接保存城市
void saveParamCallback()
{
  Serial.println("\n========== WiFiManager 参数保存回调触发 ==========");
  if (g_cityParam != nullptr) {
    const char* val = g_cityParam->getValue();
    Serial.print("参数值: ");
    Serial.println(val ? val : "NULL");

    String newCity = val ? val : "";
    newCity.trim();

    if (newCity.length() > 0 && newCity != g_currentCity) {
      Serial.println("回调中直接保存城市: [" + newCity + "]");
      saveCityToStorage(newCity);
      g_currentCity = newCity;  // 更新当前城市
      Serial.println("城市已保存，准备重启...");
      delay(1000);
      ESP.restart();  // 立即重启
    } else {
      Serial.println("城市未变化或为空，不保存");
    }
  }
}

// 配置模式 - 通过按键触发
void enterConfigMode()
{
  Serial.println("\n========== 进入配置模式 ==========");
  Serial.println("请连接 WiFi: ESP32-Config");
  Serial.println("然后访问 192.168.4.1 进行配置");

  // 初始化墨水屏显示配置提示
  SPI.begin(SCK_PIN, -1, MOSI_PIN, CS_PIN);
  epd.init(115200, true);
  u8g2_for_adafruit_gfx.begin(epd);
  epd.setRotation(0);
  epd.fillScreen(GxEPD_WHITE);
  epd.setTextColor(GxEPD_BLACK);

  u8g2_for_adafruit_gfx.setForegroundColor(0);
  u8g2_for_adafruit_gfx.setBackgroundColor(1);
  u8g2_for_adafruit_gfx.setFont(MiSans36);

  // 显示配置提示
  const char* configMsg = "配置模式";
  int width = u8g2_for_adafruit_gfx.getUTF8Width(configMsg);
  u8g2_for_adafruit_gfx.setCursor((epd.width() - width) / 2, 150);
  u8g2_for_adafruit_gfx.println(configMsg);

  u8g2_for_adafruit_gfx.setFont(MiSans24);
  const char* wifiMsg = "WiFi: ESP32-Config";
  width = u8g2_for_adafruit_gfx.getUTF8Width(wifiMsg);
  u8g2_for_adafruit_gfx.setCursor((epd.width() - width) / 2, 220);
  u8g2_for_adafruit_gfx.println(wifiMsg);

  const char* ipMsg = "IP: 192.168.4.1";
  width = u8g2_for_adafruit_gfx.getUTF8Width(ipMsg);
  u8g2_for_adafruit_gfx.setCursor((epd.width() - width) / 2, 270);
  u8g2_for_adafruit_gfx.println(ipMsg);

  u8g2_for_adafruit_gfx.setFont(MiSans16);
  const char* hintMsg = "请在浏览器中打开上述IP选择城市";
  width = u8g2_for_adafruit_gfx.getUTF8Width(hintMsg);
  u8g2_for_adafruit_gfx.setCursor((epd.width() - width) / 2, 350);
  u8g2_for_adafruit_gfx.println(hintMsg);

  epd.display();

  // 启动 WiFiManager 配置模式
  WiFiManager wm;
  wm.setConfigPortalTimeout(CONFIG_MODE_TIMEOUT_SEC);

  // 设置保存回调
  wm.setSaveConfigCallback(saveConfigCallback);
  wm.setSaveParamsCallback(saveParamCallback);

  // 添加城市选择参数
  g_currentCity = loadCityFromStorage();
  WiFiManagerParameter cityParam("city", "城市代码 (如: jincheng, beijing)", g_currentCity.c_str(), 20);
  wm.addParameter(&cityParam);
  g_cityParam = &cityParam;

  Serial.println("当前存储的城市: [" + g_currentCity + "]");
  Serial.println("等待用户配置...");

  // 启动配置热点（强制配置模式，不尝试自动连接）
  bool configResult = wm.startConfigPortal("ESP32-Config");

  // 配置结束（用户点击保存或超时）
  Serial.println("\n========== 配置模式结束 ==========");
  Serial.println("配置结果: " + String(configResult ? "成功" : "超时"));
  Serial.println("保存标志: " + String(g_configSaved ? "已保存" : "未保存"));

  // 读取表单中的城市值
  const char* newCityPtr = cityParam.getValue();
  Serial.print("cityParam.getValue() 返回: ");
  Serial.println(newCityPtr ? newCityPtr : "NULL");

  g_newCity = newCityPtr ? newCityPtr : "";
  g_newCity.trim();  // 去除首尾空格

  Serial.println("当前城市: [" + g_currentCity + "]");
  Serial.println("新城市: [" + g_newCity + "]");
  Serial.println("新城市长度: " + String(g_newCity.length()));

  if (g_newCity.length() > 0)
  {
    if (g_newCity != g_currentCity)
    {
      saveCityToStorage(g_newCity);
      // 验证保存是否成功
      String verifyCity = loadCityFromStorage();
      if (verifyCity == g_newCity) {
        Serial.println("验证成功：城市已更新为 [" + g_newCity + "]");
      } else {
        Serial.println("验证失败：保存的城市是 [" + verifyCity + "]，期望是 [" + g_newCity + "]");
      }
    }
    else
    {
      Serial.println("城市未变化，无需保存");
    }
  }
  else
  {
    Serial.println("新城市为空，不保存");
  }

  Serial.println("配置完成，3秒后重启...");
  delay(3000);
  ESP.restart();  // 重启后进入正常模式
}

// 正常模式 - 更新天气并显示
void normalMode()
{
  Serial.println("\n========== 正常模式 ==========");

  // 初始化看门狗
  esp_task_wdt_init(WDT_TIMEOUT_SEC, true);
  esp_task_wdt_add(NULL);

  feedWatchdog();

  /*----------------WiFi相关部分---------------------*/
  if (!connectWiFiWithTimeout())
  {
    Serial.println("WiFi 连接失败，进入深度睡眠后重试...");
    delay(1000);
    configureDeepSleep();
    return;
  }
  feedWatchdog();
  /*----------------WiFi相关部分---------------------*/

  // 读取保存的城市
  String cityStr = loadCityFromStorage();
  Serial.println("使用城市: " + cityStr);

  /*----------------获取时间，万年历相关信息------------------ */
  String payload_time = time_info();
  feedWatchdog();
  Serial.printf("时间API回应： %s\n", payload_time.c_str());
  if (payload_time != "")
  {
    timeInfo = time_Info_Parse(payload_time);
  }
  else
  {
    Serial.println("获取时间失败，使用默认值");
    timeInfo.year = "2025";
    timeInfo.month = "01";
    timeInfo.day = "01";
    timeInfo.hour = "00";
    timeInfo.minute = "00";
  }

  String payload_wannianli = wannianli_Info();
  feedWatchdog();
  Serial.printf("万年历API回应： %s\n", payload_wannianli.c_str());
  if (payload_wannianli != "")
  {
    wanninaliInfo = wannianli_Info_Parse(payload_wannianli);
  }
  else
  {
    Serial.println("获取万年历失败，使用默认值");
    wanninaliInfo.year = "2025";
    wanninaliInfo.month = "1";
    wanninaliInfo.day = "1";
    wanninaliInfo.week = "星期一";
    wanninaliInfo.ganzhi_year = "乙巳年";
    wanninaliInfo.lunar_month = "正月";
    wanninaliInfo.lunar_day = "初一";
    wanninaliInfo.jieqi_msg = "";
  }

  /*----------------获取时间，万年历相关信息------------------ */

  /*----------------获取天气相关信息------------------ */
  // 检查城市是否在映射表中
  String city_id;
  const char* cityCode;
  if (city_code_map.count(cityStr) > 0) {
    city_id = city_code_map[cityStr];
    cityCode = cityStr.c_str();
  } else {
    Serial.println("未知城市: " + cityStr + "，使用默认城市 jincheng");
    city_id = city_code_map["jincheng"];
    cityCode = "jincheng";
  }

  // 获取百度天气 (AQI)
  String payload_baidu = baiduWeather(city_id);
  feedWatchdog();
  if (payload_baidu != "")
  {
    WeatherInfo weatherInfo0 = baiduWeather_Parse(payload_baidu);
    weatherInfo.AQI = weatherInfo0.AQI;
  }
  else
  {
    Serial.println("获取百度天气失败，使用默认值");
    weatherInfo.AQI = 50;
  }

  // 获取心知天气实况
  String payload_seniver_now = seniverseWeather_Now(cityCode);
  feedWatchdog();
  if (payload_seniver_now != "")
  {
    WeatherInfo weatherInfo1 = seniverseWeather_Now_Parse(payload_seniver_now);
    weatherInfo.weatherText = weatherInfo1.weatherText;
    weatherInfo.weatherIconNow = text_map_day0[weatherInfo1.weatherCodeNow];
    weatherInfo.weatherTempNow = weatherInfo1.weatherTempNow;
    weatherInfo.weatherCodeNow = weatherInfo1.weatherCodeNow;
    weatherInfo.update_date = weatherInfo1.update_date;
    weatherInfo.update_time = weatherInfo1.update_time;
    weatherInfo.city = weatherInfo1.city;
  }
  else
  {
    Serial.println("获取心知天气实况失败，使用默认值");
    weatherInfo.weatherText = "未知";
    weatherInfo.weatherIconNow = 'a';
    weatherInfo.weatherTempNow = "--";
    weatherInfo.weatherCodeNow = "0";
    weatherInfo.update_date = "--";
    weatherInfo.update_time = "--:--";
    weatherInfo.city = cityStr;
  }

  // 获取心知天气3天预报
  String payload_seniver_3day = seniverseWeather_3day(cityCode);
  feedWatchdog();
  if (payload_seniver_3day != "")
  {
    WeatherInfo weatherInfo2 = seniverseWeather_3day_Parse(payload_seniver_3day);
    weatherInfo.weatherTempHigh_Day0 = weatherInfo2.weatherTempHigh_Day0;
    weatherInfo.weatherTempLow_Day0 = weatherInfo2.weatherTempLow_Day0;
    weatherInfo.weatherTempHigh_Day1 = weatherInfo2.weatherTempHigh_Day1;
    weatherInfo.weatherTempLow_Day1 = weatherInfo2.weatherTempLow_Day1;
    weatherInfo.weatherCodeDay1 = text_map_day1[weatherInfo2.weatherCodeDay1];
    weatherInfo.weatherText1 = weatherInfo2.weatherText1;
  }
  else
  {
    Serial.println("获取心知天气3天预报失败，使用默认值");
    weatherInfo.weatherTempHigh_Day0 = "--";
    weatherInfo.weatherTempLow_Day0 = "--";
    weatherInfo.weatherTempHigh_Day1 = 0;
    weatherInfo.weatherTempLow_Day1 = 0;
    weatherInfo.weatherCodeDay1 = '0';
    weatherInfo.weatherText1 = "未知";
  }
  /*----------------获取天气相关信息------------------ */

  // 重映射 SPI 引脚（必须在 display.init() 前调用）
  SPI.begin(SCK_PIN, -1, MOSI_PIN, CS_PIN); // MISO 设为 -1（未使用）

  // 初始化墨水屏
  epd.init(115200, true);
  feedWatchdog();

  u8g2_for_adafruit_gfx.begin(epd); // 将epd与u8g2_for_adafruit_gfx相关联

  epd.setRotation(0); // 旋转方向（0~3）

  // 清屏（白色）
  epd.fillScreen(GxEPD_WHITE);
  feedWatchdog();

  // 绘制文本
  epd.setTextColor(GxEPD_BLACK);
  epd.setFont(&FreeMonoBold9pt7b);

  u8g2_for_adafruit_gfx.setForegroundColor(0); // apply Adafruit GFX color
  u8g2_for_adafruit_gfx.setBackgroundColor(1);

  // 当前天气图标

  epd.setFont(&weatherIcon100);
  epd.setCursor(40, 190);
  epd.println(weatherInfo.weatherIconNow);

  epd.setFont(&Mi_number_96);
  // 当前温度, 中心x坐标为230
  int lengthTempNow = (weatherInfo.weatherTempNow).length();
  epd.setCursor((230 - lengthTempNow * 56 / 2), 185);
  epd.println(weatherInfo.weatherTempNow + ":"); //":"在大数字字体是º"

  // 当前空气质量AQI
  u8g2_for_adafruit_gfx.setFont(MiSans24);
  u8g2_for_adafruit_gfx.setCursor(60, 290);
  u8g2_for_adafruit_gfx.println("空气质量");

  // 明天天气低温-高温
  u8g2_for_adafruit_gfx.setCursor(60, 345);
  u8g2_for_adafruit_gfx.println("明 天   ");
  String day1_low_high = String(weatherInfo.weatherTempLow_Day1) + "-" + String(weatherInfo.weatherTempHigh_Day1);
  int day1low_high_width = u8g2_for_adafruit_gfx.getUTF8Width(day1_low_high.c_str());
  u8g2_for_adafruit_gfx.setCursor(90 - day1low_high_width / 2, 390);
  u8g2_for_adafruit_gfx.println(String(weatherInfo.weatherTempLow_Day1) + "-" + String(weatherInfo.weatherTempHigh_Day1) + "\u00B0");

  // 明天天气文字描述
  int daytext1_width = u8g2_for_adafruit_gfx.getUTF8Width((weatherInfo.weatherText1).c_str());
  u8g2_for_adafruit_gfx.setCursor(230 - daytext1_width / 2, 390);
  u8g2_for_adafruit_gfx.println(weatherInfo.weatherText1);

  // 明天天气图标
  u8g2_for_adafruit_gfx.setFont(qweathericon36);
  u8g2_for_adafruit_gfx.setCursor(230 - 18, 355);
  u8g2_for_adafruit_gfx.println(weatherInfo.weatherCodeDay1);

  u8g2_for_adafruit_gfx.setFont(MiSans36);
  // 空气指数
  int aqi_width = u8g2_for_adafruit_gfx.getUTF8Width((String(weatherInfo.AQI)).c_str());
  u8g2_for_adafruit_gfx.setCursor((230 - aqi_width / 2), 292);
  u8g2_for_adafruit_gfx.println(String(weatherInfo.AQI));

  // 当前天气文字描述, 正中位置x坐标为90(正对其天气图标), y坐标241 低于天气图标15
  int day0WeatherText = u8g2_for_adafruit_gfx.getUTF8Width((weatherInfo.weatherText).c_str());
  u8g2_for_adafruit_gfx.setCursor((90 - day0WeatherText / 2), 231);
  u8g2_for_adafruit_gfx.print(weatherInfo.weatherText);

  // 城市名称
  int widthcity = u8g2_for_adafruit_gfx.getUTF8Width((weatherInfo.city).c_str());
  u8g2_for_adafruit_gfx.setCursor((epd.width() - widthcity) / 2, 40);
  u8g2_for_adafruit_gfx.print(weatherInfo.city);

  // 当天低温-高温，中间对其当前温度，高度对其当天天气文字
  String low_high_temp = weatherInfo.weatherTempLow_Day0 + "-" + weatherInfo.weatherTempHigh_Day0;
  int width_low_high_temp = u8g2_for_adafruit_gfx.getUTF8Width((low_high_temp).c_str());
  u8g2_for_adafruit_gfx.setCursor((230 - width_low_high_temp / 2), 231);
  u8g2_for_adafruit_gfx.print(String(weatherInfo.weatherTempLow_Day0) + "-" + String(weatherInfo.weatherTempHigh_Day0) + "\u00B0");

  // 显示农历月日,中央坐标486
  // 处理字体缺失的汉字：正月->一月，腊月->十二月
  String lunar_month_display = wanninaliInfo.lunar_month;
  String nongli_yue_ri = "农历" + lunar_month_display + wanninaliInfo.lunar_day;
  int width_nongliyueri = u8g2_for_adafruit_gfx.getUTF8Width((nongli_yue_ri).c_str());
  u8g2_for_adafruit_gfx.setCursor((486 - width_nongliyueri / 2), 185);
  u8g2_for_adafruit_gfx.println(nongli_yue_ri);

  u8g2_for_adafruit_gfx.setFont(MiSans24);
  // 显示阳历+农历年,中央y坐标486
  String year_lunaryear = wanninaliInfo.year + " " + wanninaliInfo.ganzhi_year + "年";
  int widthyear = u8g2_for_adafruit_gfx.getUTF8Width((year_lunaryear).c_str());
  u8g2_for_adafruit_gfx.setCursor((486 - widthyear / 2), (90 + 34));
  u8g2_for_adafruit_gfx.println(year_lunaryear);

  u8g2_for_adafruit_gfx.setFont(MiSans48);
  // 显示星期
  wanninaliInfo.week = "星期" + wanninaliInfo.week;
  int widthweek = u8g2_for_adafruit_gfx.getUTF8Width((wanninaliInfo.week).c_str());
  u8g2_for_adafruit_gfx.setCursor((486 - widthweek / 2), 370);
  u8g2_for_adafruit_gfx.println(wanninaliInfo.week);

  // 显示月日
  u8g2_for_adafruit_gfx.setFont(MiSans_number64);
  int width_monthday = u8g2_for_adafruit_gfx.getUTF8Width((wanninaliInfo.month + "月" + wanninaliInfo.day + "日").c_str());
  u8g2_for_adafruit_gfx.setCursor((486 - width_monthday / 2), 285);
  u8g2_for_adafruit_gfx.println(wanninaliInfo.month + "月" + wanninaliInfo.day + "日");

  // 显示节气信息
  u8g2_for_adafruit_gfx.setFont(MiSans24);
  int jieqi_width = u8g2_for_adafruit_gfx.getUTF8Width(wanninaliInfo.jieqi_msg.c_str());
  u8g2_for_adafruit_gfx.setCursor((epd.width() - jieqi_width) / 2, 440);
  u8g2_for_adafruit_gfx.println(wanninaliInfo.jieqi_msg);

  // 更新信息
  u8g2_for_adafruit_gfx.setFont(MiSans16);
  u8g2_for_adafruit_gfx.setCursor(535, 20);
  u8g2_for_adafruit_gfx.println("更新时间:" + weatherInfo.update_time);

  // 版本信息
  u8g2_for_adafruit_gfx.setCursor(15, 20);
  u8g2_for_adafruit_gfx.println("Q版天气站V202507");

  // 刷新显示
  epd.display();

  // 配置深度睡眠
  configureDeepSleep();
}

// 配置深度睡眠
void configureDeepSleep()
{
  Serial.println("准备进入深度睡眠模式...");

  // 关闭 WiFi 连接，释放资源
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);

  // 关闭 SPI 总线
  SPI.end();

  // 关闭串口
  Serial.flush();
  Serial.end();

  // 配置定时器唤醒（30分钟）
  esp_sleep_enable_timer_wakeup(SLEEP_TIME_US);

  // 配置按键唤醒（GPIO 0，低电平触发）
  esp_sleep_enable_ext0_wakeup((gpio_num_t)BUTTON_PIN, 0);

  Serial.println("已配置唤醒源：定时器 + 按键");
  Serial.println("按按键可进入配置模式");

  // 短暂延迟确保日志输出完成
  delay(100);

  // 进入深度睡眠
  esp_deep_sleep_start();

  // 程序不会执行到这里，因为已经进入深度睡眠
}

// 主 setup 函数 - 根据唤醒原因选择模式
void setup()
{
  // 初始化串口
  Serial.begin(115200);
  Serial.println("\n\nESP32 天气站启动...");

  // 检查唤醒原因
  esp_sleep_wakeup_cause_t wakeup_reason = esp_sleep_get_wakeup_cause();

  switch (wakeup_reason)
  {
    case ESP_SLEEP_WAKEUP_EXT0:
      Serial.println("唤醒原因: 按键触发");
      enterConfigMode();  // 进入配置模式
      break;

    case ESP_SLEEP_WAKEUP_TIMER:
      Serial.println("唤醒原因: 定时器触发");
      normalMode();  // 进入正常模式
      break;

    default:
      Serial.println("唤醒原因: 首次上电或复位");
      normalMode();  // 首次启动也进入正常模式
      break;
  }
}

void loop()
{
  // 不会执行到这里，因为 setup 中已经进入深度睡眠或重启
}
