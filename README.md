# 智慧鞋櫃 Smart Shoe Box

## 1. 專案介紹

本專案使用 Realtek AMB82-MINI 開發板，結合 DHT22 溫濕度感測器、IR 紅外線感測器、OLED 顯示器及繼電器，實現鞋盒環境監測與自動通風控制。透過 Wi-Fi 與 MQTT 協定將資料傳送至電腦端，使用 MQTTX 即時監控。

- 每約 2 秒讀取溫濕度及鞋子偵測狀態。
- 有偵測到鞋子且相對濕度高於 70% 時啟動風扇。
- OLED 顯示溫濕度、物體、風扇及網路狀態。
- MQTT 以 JSON 格式發布資料，具備 Wi-Fi 與 MQTT 重連機制。
- 燒錄完成後可使用獨立 USB 電源運作。

## 2. 系統架構

```mermaid
flowchart LR
    D[DHT22] --> A[AMB82-MINI]
    I[IR Sensor] --> A
    A --> O[OLED]
    A --> R[Relay] --> F[5V Fan]
    A -->|Wi-Fi / MQTT| M[Mosquitto Broker]
    M --> X[MQTTX]
```

## 3. 硬體設備與接線

| 元件 | 規格／用途 | 開發板腳位 |
|---|---|---|
| AMB82-MINI | 核心控制器 | — |
| DHT22 | 溫濕度感測 | DATA：8 |
| IR LM393 | 物體偵測，LOW 有效 | OUT：9 |
| SSD1306 OLED | 128 × 64，I2C，0x3C | SDA：12、SCL：13（原專案配置） |
| Relay | 高電位觸發控制電路 | IN：4 |
| DC 5V 風扇 | 排風 | 透過 Relay COM、NO 控制 |
| USB 5V 電源 | 開發板供電 | USB |
| 風扇電池盒 | 風扇獨立供電 | — |

OLED 使用 `Wire` 預設 I2C 腳位，程式沒有另外指定 SDA/SCL；確認所選板型的預設腳位與實際接線一致。感測器供電及訊號電位須符合模組與開發板規格，避免將 5V 訊號直接輸入 3.3V GPIO。DHT22 裸元件通常需要 DATA 上拉電阻。

### 3.1 風扇與繼電器接線

- 電池盒正極 → Relay COM。
- Relay NO → 風扇正極。
- 風扇負極 → 電池盒負極。
- Relay 控制訊號 → AMB82-MINI Pin 4（透過適當驅動電路）。

Pin 4 輸出 HIGH 時，繼電器接通 COM 與 NO，啟動風扇。開發板與風扇採用獨立電源供電，以降低風扇啟動對開發板的供電干擾。

### 3.2 電源與接地注意事項

- DHT22、IR、OLED 的 GND 接至開發板 GND；VCC 依實際模組規格接至相容電源。
- 繼電器控制端依驅動電路規格供電；非隔離控制電路須與開發板共地。
- GPIO 4 不可直接驅動裸繼電器線圈，須使用適當驅動電路及續流保護。
- 斷電後再調整接線，電源及電路應遠離潮濕鞋子。
- 各模組實際 VCC 與繼電器驅動電路細節須依實物確認。

## 4. 開發環境與必要函式庫

原專案開發環境：Windows、Arduino IDE 2.x、Realtek Ameba Boards 4.0.9-build20250805、PubSubClient 2.8、Mosquitto 2.0.18、MQTTX。版本為原開發紀錄，並非由 ino 檔直接取得。

### 4.1 安裝開發板套件

1. 安裝 [Arduino IDE](https://www.arduino.cc/en/software)。
2. 依 [Ameba 官方文件](https://www.amebaiot.com/) 的 AMB82-MINI Arduino 安裝說明，將對應 Boards Manager URL 加入 Preferences 的 Additional Boards Manager URLs。
3. 在 Boards Manager 安裝 Realtek Ameba Boards，優先使用原專案已測試版本。
4. 在 Tools > Board 選擇 AMB82-MINI。

### 4.2 函式庫清單

| 標頭檔 | 必要函式庫／來源 | 安裝方式 |
|---|---|---|
| `DHT.h` | 相容 DHT22 的 DHT sensor library | Library Manager 搜尋 DHT sensor library；若使用 Adafruit 版本，亦安裝 Adafruit Unified Sensor 依賴 |
| `Wire.h` | Wire I2C | 開發板套件內建 |
| `Adafruit_OLED_libraries/Adafruit_GFX.h` | Ameba 相容 OLED/GFX 函式庫 | 使用原專案相同的 OLED 函式庫或板套件所提供的相容版本 |
| `Adafruit_OLED_libraries/Adafruit_SSD1306.h` | Ameba 相容 SSD1306 函式庫 | 同上，保留原有標頭路徑 |
| `WiFi.h` | Realtek Ameba WiFi | 開發板套件內建 |
| `PubSubClient.h` | PubSubClient（Nick O'Leary）或板套件相容版本 | 優先沿用原專案已測試版本 2.8；缺少時透過 Library Manager 安裝並確認相容性 |

## 5. 設定 MQTT Broker（Windows）

1. 安裝 [Eclipse Mosquitto](https://mosquitto.org/download/)。
2. 在安裝目錄的 `mosquitto.conf` 確認有以下設定（不要重複新增同一 listener）：

```conf
listener 1883 0.0.0.0
allow_anonymous true
```

此設定僅適用可信任的區域網路實驗，不應對公網開放 1883。正式部署應設定驗證及 TLS，並相應修改韌體。

3. 以系統管理員身分開啟 PowerShell，設定區域網路防火牆（若已建立則略過）：

```powershell
New-NetFirewallRule -DisplayName "MQTT Shoebox 1883" -Direction Inbound -Protocol TCP -LocalPort 1883 -Action Allow -Profile Any -RemoteAddress LocalSubnet
```

4. 啟動背景服務並設定自動啟動：

```powershell
net start mosquitto
Set-Service -Name mosquitto -StartupType Automatic
Get-Service mosquitto
netstat -ano | findstr :1883
```

確認服務為 Running 且監聽區域網路介面，例如 `0.0.0.0:1883`。背景服務正常後可關閉 PowerShell。若服務未載入正確設定，先確認其設定檔及服務啟動參數。

除錯時可改用前景模式（不可與同埠背景服務同時執行）：

```powershell
net stop mosquitto
cd "C:\Program Files\mosquitto"
.\mosquitto.exe -c mosquitto.conf -v
```

前景模式必須保持視窗開啟。要恢復背景模式，按 Ctrl+C 後執行 `net start mosquitto`。

## 6. 設定及燒錄 Arduino 程式

將 `shoebox_final.ino` 放在 `shoebox_final/` 同名資料夾內並使用 Arduino IDE 開啟。使用 `ipconfig` 查詢 Broker 電腦的區域網路 IPv4 位址，修改以下設定：

```cpp
char ssid[] = "YOUR_WIFI_SSID";
char password[] = "YOUR_WIFI_PASSWORD";
const char* mqtt_server = "192.168.2.83"; // 改為實際 Broker IP
const int mqtt_port = 1883;
const char* mqtt_client_id = "shoebox_amb82";
const char* mqtt_topic = "shoebox/status";
```

使用可連通的 2.4 GHz Wi-Fi，避免訪客網路隔離；Broker IP 若變動須更新程式或設定 DHCP 保留位址。不同 MQTT 客戶端須使用不同 Client ID。

1. 選擇 AMB82-MINI 及實際 COM Port。
2. 按 Verify 編譯，關閉 Serial Monitor。
3. 按住 UART DOWNLOAD，按下並放開 RESET，再放開 UART DOWNLOAD。
4. 按 Upload，確認燒錄成功。
5. 按 RESET，開啟 Serial Monitor，鮑率 115200。
6. 確認 WiFi Connected、MQTT Connected 及 MQTT Publish Success 訊息。

請保留 `wifiClient.setNonBlockingMode();`，這是原專案排除 MQTT 立即斷線時採用的關鍵設定之一。

## 7. MQTTX 監控

安裝 [MQTTX](https://mqttx.app/)，建立連線：

| 設定 | 值 |
|---|---|
| Name | Smart shoe Cabinet |
| Host | 127.0.0.1（與 Broker 同一台電腦）；其他電腦使用 Broker LAN IP |
| Port | 1883 |
| Client ID | shoebox_pc |
| Topic | shoebox/status |
| QoS | 0 |
| Username / Password | 本地匿名測試時留空 |

點擊 Connect 並新增訂閱。預期每約兩秒收到一筆 JSON，例如：

```json
{"temperature":24.7,"humidity":75.6,"object_detected":true,"fan_status":true}
```

| 欄位 | 意義 |
|---|---|
| temperature | 溫度（°C），讀取失敗為 null |
| humidity | 相對濕度（%），讀取失敗為 null |
| object_detected | IR 偵測到物體為 true |
| fan_status | 風扇控制指令，true 為啟動；非實際轉速回饋 |

## 8. 控制邏輯與實驗

```cpp
bool fanOn = !isnan(humidity) && objectDetected && humidity > HUMIDITY_THRESHOLD;
```

| 測試 | 鞋子 | 濕度 | 預期風扇 |
|---|---|---|---|
| T01 | 有 | ≤70% | OFF |
| T02 | 有 | >70% | ON |
| T03 | 無 | >70% | OFF |
| T04 | 無 | ≤70% | OFF |


### 8.1 實驗通過標準

- IR 感測器能正確反映鞋子放置及取出狀態。
- DHT22 能正常讀取溫濕度資料。
- 實體風扇運轉狀態符合雙條件控制邏輯。
- 正常連線時，MQTTX 每約 2 秒接收一筆 JSON 資料。
- MQTTX 顯示的風扇控制狀態與實體裝置一致。
- OLED 正常顯示感測及連線狀態。
- 開發板不連接電腦 USB，仍可正常進行無線資料傳輸。

## 9. 獨立供電與執行

燒錄完成後，可將 USB 線改接穩定的 5V USB 充電器（建議 2A 額定容量）或行動電源，風扇維持獨立供電。保持 Broker 電腦開機且不睡眠，開啟 MQTTX 觀察新訊息。Arduino IDE 與 Serial Monitor 不必開啟。若使用背景服務，PowerShell 也不必開啟。

## 10. 常見問題

| 問題 | 排查方式 |
|---|---|
| 編譯失敗 | 檢查板套件、函式庫路徑及版本；必要時使用純英文 Sketchbook 路徑 |
| UART boot fail / upload fail | 重新進入 UART DOWNLOAD 模式，確認 COM Port 及 USB 資料線 |
| Wi-Fi 無法連線 | 確認 SSID、密碼、2.4 GHz 網路及新程式是否燒錄成功 |
| MQTT State -3 | 確認非阻塞模式、Broker 監聽、防火牆及 Client ID；使用前景模式查看紀錄 |
| MQTTX 沒有新資料 | 確認 Broker 服務、MQTTX 連線、Topic 與訊息時間 |
| OLED 不亮 | 斷電檢查 VCC/GND/SDA/SCL，確認 I2C 位址及供電；隔離風扇電源後重啟測試 |
| Serial Monitor Not connected | 獨立供電時屬正常；需要除錯時重新接電腦 USB 並選擇 COM Port |

## 11. 已知限制與安全注意事項

- IR 偵測的是反射物體，不能辨識物體是否確實為鞋子。
- 目前無遲滯控制，70% 附近可能頻繁切換繼電器。
- 網路重連可能延遲感測，離線資料不會補傳；QoS 0 不保證每筆送達。
- OLED 初始化失敗時，原程式會停在 `while (1)`，不再執行後續功能。
- 風扇僅促進通風，實際降低濕度的效果須另行量測，取決於外部空氣條件。
- 已確認 MQTT 資料傳輸及 USB 充電器獨立供電下的無線傳輸功能；長時間穩定性、重連、完整實驗結果及先前 OLED 不亮問題仍待確認。


