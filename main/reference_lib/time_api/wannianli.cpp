#include <wannianli.h>
#include <ArduinoJson.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <project_secrets.h>
#include <string>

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

String wannianli_Info()
{
    String url = String("https://cn.apihz.cn/api/time/getday.php?id=") + APPHZ_APP_ID + "&key=" + APPHZ_APP_KEY;
    return httpGetWithTimeout(url.c_str());
}

WannianliInfo wannianli_Info_Parse(String json)
{
    JsonDocument doc;
    WannianliInfo wannianliInfo = {};

    DeserializationError error = deserializeJson(doc, json);

    if (error)
    {
        Serial.print("deserializeJson() failed: ");
        Serial.println(error.c_str());
        return wannianliInfo;
    }

    int code = doc["code"];                     // 200
    const char *ynian = doc["ynian"];           // "2025"
    const char *yyue = doc["yyue"];             // "7"
    const char *yri = doc["yri"];               // "14"
    const char *nyue = doc["nyue"];             // "六月"
    const char *nri = doc["nri"];               // "二十"
    const char *ganzhinian = doc["ganzhinian"]; // "乙巳年"
    const char *ganzhiyue = doc["ganzhiyue"];   // "癸未月"
    const char *ganzhiri = doc["ganzhiri"];     // "甲申日"
    const char *xingqi = doc["xingqi"];         // "星期一"
    const char *yi = doc["yi"];                 // "嫁娶|祭祀|祈福|求嗣|开光|出火|拆卸|修造|动土|进人口|开市|交易|立券|挂匾|入宅|移徙|栽种|纳畜|入殓|启攒|除服|成服"
    const char *ji = doc["ji"];                 // nullptr
    const char *jieri = doc["jieri"];           // nullptr
    const char *shengxiao = doc["shengxiao"];   // "蛇"
    const char *xingzuo = doc["xingzuo"];       // "巨蟹座"
    const char *xiangchong = doc["xiangchong"]; // "冲虎 （戊寅）煞南"
    const char *jijie = doc["jijie"];           // "夏季"
    const char *nianwuxing = doc["nianwuxing"]; // "覆灯火"
    const char *yuewuxing = doc["yuewuxing"];   // "杨柳木"
    const char *riwuxing = doc["riwuxing"];     // "泉中水"
    const char *xingxiu = doc["xingxiu"];       // "奎宿（奎木狼）"
    const char *liuyao = doc["liuyao"];         // "先胜"
    const char *shiershen = doc["shiershen"];   // "除执位"
    const char *rulueri = doc["rulueri"];       // "2460876.5"
    const char *yisilan = doc["yisilan"];       // "1447年01月19日"
    const char *pengzu = doc["pengzu"];         // "甲不开仓财物耗散，申不安床鬼祟入房。"
    const char *taishen = doc["taishen"];       // "占门炉外西北"
    const char *jieqi = doc["jieqi"];           // "小暑"
    const char *jieqimsg = doc["jieqimsg"];     // "小暑 第8天 （距下一个节气“大暑”，还有8天）"

    wannianliInfo.year = ynian;
    wannianliInfo.month = yyue;
    wannianliInfo.day = yri;
    wannianliInfo.week = xingqi;
    wannianliInfo.jieqi = jieqi;
    wannianliInfo.ganzhi_year = ganzhinian;
    wannianliInfo.lunar_month = nyue;
    wannianliInfo.lunar_day = nri;
    wannianliInfo.jieqi_msg = jieqimsg;
    wannianliInfo.yi = yi;
    wannianliInfo.ji = ji;

    return wannianliInfo;
}
