# ESP32-C3 5.83" 黑白墨水屏天气牌

这个工程基于 `ESP-IDF v6.0.1`，目标板为 `ESP32-C3`，驱动 `5.83 寸黑白墨水屏`，显示天气、时间和万年历信息。

当前状态：

- 已可正常编译并生成 `bin`
- 已可正常烧录并启动
- 已可正常显示天气页面
- 城市不再通过 IP 自动定位
- 配网时可同时选择城市，保存到 NVS
- 正常启动时直接读取已保存的 WiFi 和城市配置

## 接线

接线按 [Function.md](/Users/flyarmy/esp32/esp32c3_583/Function.md:1)。

当前硬件适配对象：

- Waveshare `ESP32-C3 mini`
- 5.83 寸黑白墨水屏

当前代码中的墨水屏引脚定义：

- `CS = GPIO8`
- `SCK = GPIO7`
- `MOSI = GPIO6`
- `DC = GPIO5`
- `RST = GPIO4`
- `BUSY = GPIO3`

`GPIO9` 为板载 `BOOT` 键，用于进入配网模式。

## 当前功能

- 天气显示：当前温度、当前天气、AQI、明天预报
- 日历显示：阳历日期、农历、星期、节气
- WiFiManager 配网
- Web 页面下拉选择城市
- NVS 持久化保存城市配置
- 深度睡眠，30 分钟唤醒一次
- `BOOT` 按键触发配置模式

## 工程结构

- [main/main.cpp](/Users/flyarmy/esp32/esp32c3_583/main/main.cpp:1)
  入口、配网、城市保存、天气页面显示
- [main/reference_lib/weather_station/weather_data.cpp](/Users/flyarmy/esp32/esp32c3_583/main/reference_lib/weather_station/weather_data.cpp:1)
  天气接口请求与解析
- [main/reference_lib/time_api/time_api.cpp](/Users/flyarmy/esp32/esp32c3_583/main/reference_lib/time_api/time_api.cpp:1)
  时间接口
- [main/reference_lib/time_api/wannianli.cpp](/Users/flyarmy/esp32/esp32c3_583/main/reference_lib/time_api/wannianli.cpp:1)
  万年历接口

## 编译

首次拉取仓库后，先准备本地密钥文件：

```bash
cp main/project_secrets.example.h main/project_secrets.h
```

然后把你自己的接口密钥填入 `main/project_secrets.h`。

先加载 ESP-IDF 环境，然后编译：

```bash
source /Users/flyarmy/.espressif/v6.0.1/esp-idf/export.sh
idf.py build
```

编译产物在 [build](/Users/flyarmy/esp32/esp32c3_583/build:1)：

- [build/esp32c3_583.bin](/Users/flyarmy/esp32/esp32c3_583/build/esp32c3_583.bin:1)
- [build/esp32c3_583.elf](/Users/flyarmy/esp32/esp32c3_583/build/esp32c3_583.elf:1)
- [build/bootloader/bootloader.bin](/Users/flyarmy/esp32/esp32c3_583/build/bootloader/bootloader.bin:1)
- [build/partition_table/partition-table.bin](/Users/flyarmy/esp32/esp32c3_583/build/partition_table/partition-table.bin:1)

说明：

- 真正烧录到 Flash 的应用文件是 `bin`，不是 `elf`
- VS Code 里的闪电图标本质上也是按地址写入 `bootloader.bin`、`partition-table.bin`、`esp32c3_583.bin`

## 版本管理与隐私

以下文件适合提交到 Git：

- 源代码
- `README.md`
- `Function.md`
- `sdkconfig.defaults`
- `dependencies.lock`
- `main/project_secrets.example.h`

以下文件不要提交：

- `main/project_secrets.h`
- `.vscode/settings.json`
- `.vscode/c_cpp_properties.json`
- `build/`
- `*.bin`
- `*.elf`

说明：

- `main/project_secrets.h` 用于保存你自己的 API key，已加入 `.gitignore`
- 当前仓库里的源码已经移除了明文 API key，后续提交不会把这些值带上，前提是你不要手动强制提交被忽略文件

## 烧录

### 用 VS Code 闪电图标

直接点击 `Flash` 即可。实际写入一般是：

- `0x00000000` -> `bootloader/bootloader.bin`
- `0x00008000` -> `partition_table/partition-table.bin`
- `0x00010000` -> `esp32c3_583.bin`

### 用命令行烧录

```bash
source /Users/flyarmy/.espressif/v6.0.1/esp-idf/export.sh
idf.py -p /dev/tty.usbmodem4101 flash
```

如果 `idf.py flash` 不稳定，也可以直接用 `esptool`：

```bash
python -m esptool --chip esp32c3 -p /dev/tty.usbmodem4101 -b 460800 \
  --before default-reset --after hard-reset write-flash \
  --flash-mode dio --flash-size 4MB --flash-freq 80m \
  0x0 build/bootloader/bootloader.bin \
  0x8000 build/partition_table/partition-table.bin \
  0x10000 build/esp32c3_583.bin
```

## 配网与城市设置

### 设备何时进入配网

以下任一情况会进入配网或提示配网：

- 首次没有可用 WiFi 配置
- 已保存 WiFi 但连接失败
- 上电后 3 秒内，长按 `BOOT(GPIO9)` 约 1 秒

说明：

- `GPIO9` 是 `BOOT` 键，代码里是在系统启动后把它当普通输入使用
- 不是要求上电前一直按住，而是上电后在启动窗口内长按触发

### 配网操作步骤

1. 设备进入配网模式后，会在墨水屏上显示提示
2. 手机或电脑连接热点 `ESP32-Config`
3. 浏览器打开 `192.168.4.1`
4. 在页面中选择要连接的 WiFi
5. 在同一个页面的下拉菜单里选择城市
6. 点击保存
7. 设备自动重启

### 城市配置逻辑

当前版本不再使用 IP 定位。

城市来源只有一个：

- 配网页面下拉菜单中保存的城市

保存位置：

- NVS namespace: `weather`
- key: `city`

如果保存值不存在或无效，会回退到默认城市：

- `jincheng`

## 运行逻辑

正常启动后，程序流程大致如下：

1. 尝试连接已保存的 WiFi
2. 从 NVS 读取城市
3. 请求时间接口
4. 请求万年历接口
5. 请求天气接口
6. 刷新 5.83 寸墨水屏
7. 进入深度睡眠

## 已知说明

- 串口里如果看到某些天气接口 TLS 失败，通常是目标站点证书链或接口可用性问题，不影响“城市保存”逻辑
- 当前城市列表是预置的常用城市下拉菜单，不是任意输入
- 墨水屏控制引脚已经在显示前主动初始化，用来避免早前的 `digitalWrite(): IO x is not set as GPIO` 报错

## 当前默认行为

- 休眠时间：`30 分钟`
- 配网热点名：`ESP32-Config`
- 自动连接热点名：`ESP32-Setup`
- 配网模式超时：`5 分钟`

## 后续可继续做的事情

- 扩展城市下拉列表
- 将城市下拉改成省市两级选择
- 优化天气接口失败时的重试与回退策略
- 继续处理 `task_wdt` 相关阻塞点
