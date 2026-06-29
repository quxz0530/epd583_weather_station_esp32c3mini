#include "ip_location.h"
#include <esp_http_client.h>
#include <esp_crt_bundle.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <nvs_flash.h>
#include <map>

// 外部声明 city_code_map（定义在 main.cpp）
extern std::map<String, String> city_code_map;

// HTTP 请求超时时间 (毫秒)
#define HTTP_TIMEOUT_MS 4000
// 最大重试次数
#define MAX_RETRY_COUNT 2
// 重试间隔 (毫秒)
#define RETRY_DELAY_MS 500

// 带超时和重试的 HTTP GET 请求
static String httpGetWithTimeout(const char* url)
{
    String payload = "";

    esp_http_client_config_t config = {};
    config.url = url;
    config.timeout_ms = HTTP_TIMEOUT_MS;
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.keep_alive_enable = false;

    for (int retry = 0; retry < MAX_RETRY_COUNT; retry++)
    {
        esp_http_client_handle_t client = esp_http_client_init(&config);
        if (client == nullptr)
        {
            Serial.println("HTTP客户端初始化失败");
            break;
        }

        esp_http_client_set_header(client, "User-Agent", "Mozilla/5.0 ESP32-C3 WeatherStation");
        esp_http_client_set_header(client, "Accept", "application/json,text/plain,*/*");
        esp_http_client_set_header(client, "Connection", "close");

        esp_err_t err = esp_http_client_open(client, 0);
        int httpCode = err == ESP_OK ? esp_http_client_fetch_headers(client) : -1;

        if (err == ESP_OK)
        {
            httpCode = esp_http_client_get_status_code(client);
            if (httpCode == 200)
            {
                std::string response;
                char buffer[256];
                int read_len = 0;
                while ((read_len = esp_http_client_read(client, buffer, sizeof(buffer))) > 0)
                {
                    response.append(buffer, read_len);
                }
                payload = String(response.c_str());
            }
        }

        esp_http_client_close(client);
        esp_http_client_cleanup(client);

        if (httpCode == 200 && payload.length() > 0)
        {
            break;
        }
        else
        {
            Serial.printf("HTTP请求失败，错误码: %d，重试次数: %d/%d\n", httpCode, retry + 1, MAX_RETRY_COUNT);
            if (retry < MAX_RETRY_COUNT - 1)
            {
                delay(RETRY_DELAY_MS);
            }
        }
    }

    return payload;
}

// 初始化 NVS
static bool initNVS()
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

// 从 NVS 读取城市
static String loadCityFromNVS()
{
  initNVS();
  Preferences prefs;
  prefs.begin("weather", false);
  String city = prefs.getString("city", "");
  prefs.end();
  return city;
}

// 保存城市到 NVS
static void saveCityToNVS(const String& city)
{
  initNVS();
  Preferences prefs;
  prefs.begin("weather", false);
  prefs.putString("city", city);
  prefs.end();
  Serial.println("城市已保存: [" + city + "]");
}

// 获取首次使用标记
static bool isFirstUse()
{
  initNVS();
  Preferences prefs;
  prefs.begin("weather", false);
  bool first = prefs.getBool("first_use", true);
  if (first) {
    prefs.putBool("first_use", false);
    Serial.println("检测到首次使用");
  } else {
    Serial.println("非首次使用");
  }
  prefs.end();
  return first;
}

// 使用 IP-API.com 查询地理位置
// 不再先取公网 IP，直接让服务端按请求来源 IP 定位，避免额外的 TLS 失败点。
IpLocationResult getLocationByIP() {
    IpLocationResult result = {0};
    result.success = false;

    // 构建 API 请求 URL
    String url = "http://ip-api.com/json/?fields=status,country,countryCode,region,regionName,city,district,zip,lat,lon,timezone,isp,org,as,query&lang=zh";

    Serial.println("正在查询 IP 地理位置...");
    String payload = httpGetWithTimeout(url.c_str());
    if (payload.length() == 0) {
        result.message = "IP 地理位置 API 请求失败";
        Serial.println(result.message);
        return result;
    }

    Serial.println("IP 地理位置响应: " + payload);

    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, payload);
    if (error) {
        result.message = String("JSON 解析失败: ") + error.c_str();
        Serial.println(result.message);
        return result;
    }

    const char* status = doc["status"];
    if (strcmp(status, "success") != 0) {
        result.message = "IP 地理位置查询失败";
        Serial.println(result.message);
        return result;
    }

    result.success = true;
    result.ip = doc["query"].as<String>();
    result.country = doc["country"].as<String>();
    result.province = doc["regionName"].as<String>();
    result.city = doc["city"].as<String>();
    result.district = doc["district"].as<String>();
    result.isp = doc["isp"].as<String>();

    // 将中文城市名转换为拼音
    result.cityPinyin = chineseToPinyin(result.city);

    Serial.printf("IP: %s, 城市: %s (%s)\n",
        result.ip.c_str(),
        result.city.c_str(),
        result.cityPinyin.c_str());

    return result;
}

// 中文城市名转拼音
String chineseToPinyin(const String& chinese) {
    static std::map<String, String> cityPinyinMap = {
        // 山西省
        {"晋城", "jincheng"}, {"太原", "taiyuan"}, {"大同", "datong"}, {"阳泉", "yangquan"},
        {"长治", "changzhi"}, {"晋城", "jincheng"}, {"朔州", "shuozhou"}, {"晋中", "jinzhong"},
        {"运城", "yuncheng"}, {"忻州", "xinzhou"}, {"临汾", "linfen"}, {"吕梁", "lvliang"},
        // 直辖市
        {"北京", "beijing"}, {"上海", "shanghai"}, {"天津", "tianjin"}, {"重庆", "chongqing"},
        // 省会城市
        {"广州", "guangzhou"}, {"深圳", "shenzhen"}, {"杭州", "hangzhou"}, {"南京", "nanjing"},
        {"成都", "chengdu"}, {"西安", "xian"}, {"武汉", "wuhan"}, {"长沙", "changsha"},
        {"郑州", "zhengzhou"}, {"济南", "jinan"}, {"青岛", "qingdao"}, {"石家庄", "shijiazhuang"},
        {"南昌", "nanchang"}, {"福州", "fuzhou"}, {"厦门", "xiamen"}, {"昆明", "kunming"},
        {"贵阳", "guiyang"}, {"南宁", "nanning"}, {"海口", "haikou"}, {"兰州", "lanzhou"},
        {"西宁", "xining"}, {"银川", "yinchuan"}, {"乌鲁木齐", "urumqi"}, {"拉萨", "lhasa"},
        {"呼和浩特", "huhehaote"}, {"包头", "baotou"}, {"沈阳", "shenyang"}, {"大连", "dalian"},
        {"长春", "changchun"}, {"哈尔滨", "harbin"}, {"合肥", "hefei"},
        // 其他常用城市
        {"苏州", "suzhou"}, {"佛山", "foshan"}, {"东莞", "dongguan"}, {"无锡", "wuxi"},
        {"宁波", "ningbo"}, {"温州", "wenzhou"}, {"珠海", "zhuhai"}, {"中山", "zhongshan"},
        {"汕头", "shantou"}, {"泉州", "quanzhou"}, {"烟台", "yantai"}, {"威海", "weihai"},
        {"潍坊", "weifang"}, {"淄博", "zibo"}, {"临沂", "linyi"}, {"常州", "changzhou"},
        {"徐州", "xuzhou"}, {"南通", "nantong"}, {"扬州", "yangzhou"}, {"盐城", "yancheng"},
        {"连云港", "lianyungang"}, {"镇江", "zhenjiang"}, {"绍兴", "shaoxing"}, {"金华", "jinhua"},
        {"衢州", "quzhou"}, {"舟山", "zhoushan"}, {"台州", "taizhou"}, {"惠州", "huizhou"},
        {"江门", "jiangmen"}, {"湛江", "zhanjiang"}, {"茂名", "maoming"}, {"肇庆", "zhaoqing"},
        {"临沂", "linyi"},
    };

    auto it = cityPinyinMap.find(chinese);
    if (it != cityPinyinMap.end()) {
        return it->second;
    }

    Serial.printf("未找到城市 [%s] 的拼音映射\n", chinese.c_str());
    return "";
}

// 模糊匹配
bool fuzzyMatchCity(const String& input, String& matchedCity) {
    String lowerInput = input;
    lowerInput.toLowerCase();

    // 遍历 city_code_map 进行模糊匹配
    for (const auto& pair : city_code_map) {
        String key = pair.first;
        key.toLowerCase();

        // 检查输入是否包含城市名的一部分
        if (lowerInput.indexOf(key) >= 0 || key.indexOf(lowerInput) >= 0) {
            matchedCity = pair.first;
            return true;
        }
    }

    return false;
}

// 匹配城市到 city_code_map 的 key，例如 "北京" -> "beijing"
String matchCityToCode(const String& cityPinyin) {
    if (cityPinyin.isEmpty()) return "";

    String lowerCity = cityPinyin;
    lowerCity.toLowerCase();
    lowerCity.trim();

    Serial.printf("尝试匹配城市: %s\n", lowerCity.c_str());

    // 精确匹配
    if (city_code_map.count(lowerCity) > 0) {
        Serial.printf("精确匹配成功: %s -> %s\n", lowerCity.c_str(), lowerCity.c_str());
        return lowerCity;
    }

    // 模糊匹配
    String matched = "";
    if (fuzzyMatchCity(lowerCity, matched)) {
        Serial.printf("模糊匹配成功: %s -> %s\n", lowerCity.c_str(), matched.c_str());
        return matched;
    }

    Serial.printf("未能在 city_code_map 中找到匹配: %s\n", lowerCity.c_str());
    return "";
}

// 自动城市获取入口（供 main.cpp 调用）
String getAutoCityIfNeeded() {
    String stored = loadCityFromNVS();
    if (!stored.isEmpty()) {
        Serial.println("已保存城市缓存: " + stored);
    } else {
        Serial.println("未找到已保存城市缓存");
    }

    // 每次联网后都优先尝试 IP 定位
    Serial.println("尝试通过 IP 自动获取城市...");

    IpLocationResult result = getLocationByIP();

    if (result.success) {
        String cityKey = matchCityToCode(result.cityPinyin);

        if (!cityKey.isEmpty()) {
            Serial.printf("匹配到城市: %s -> %s\n", result.cityPinyin.c_str(), cityKey.c_str());
            saveCityToNVS(cityKey);
            return cityKey;
        } else {
            Serial.printf("未能在 city_code_map 中找到匹配城市: %s\n", result.cityPinyin.c_str());
        }
    } else {
        Serial.printf("IP 定位失败: %s\n", result.message.c_str());
    }

    // IP 定位失败时，优先回退上次成功城市
    if (!stored.isEmpty()) {
        Serial.println("回退到已保存城市: " + stored);
        return stored;
    }

    // 最后降级到默认值
    Serial.println("使用默认城市 jincheng");
    saveCityToNVS("jincheng");
    return "jincheng";
}
