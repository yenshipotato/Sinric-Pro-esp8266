#include <ESP8266WiFi.h>
#include <SinricPro.h>
#include <SinricProFanUS.h>
#include <SinricProTemperaturesensor.h>
#include <DHT.h>
#include <IRremoteESP8266.h>
#include <IRsend.h>

#define WIFI_SSID "WIFI_SSID"
#define WIFI_PASS "WIFI_PASS"

#define APP_KEY           "APP_KEY"      
#define APP_SECRET        "APP_SECRET"   
#define FAN_ID         "FAN_ID"
#define TEMP_SENSOR_ID "TEMP_SENSOR_ID"
#define BAUD_RATE         115200
#define IR_PIN D2
#define DELAY 350
IRsend irsend(IR_PIN);

// ------------------- DHT11 -------------------
#define DHT_PIN D5
#define DHT_TYPE DHT11
DHT dht;
unsigned long lastDHTMillis = 0;
const unsigned long DHT_INTERVAL = 60500; // 每__秒讀一次溫溼度

float lastTemperature = NAN;
float lastHumidity = NAN;

// we use a struct to store all states and values for our fan
// fanSpeed (1..3)
struct {
  bool powerState = false;
  int fanSpeed = 8;
} device_state;

// 開關
uint16_t powerRaw[71] = /*Raw array of power of IRRemote*/;

// 風速U
uint16_t speedUpRaw[71] = /*Raw array of speedUp of IRRemote*/;

// 風速D
uint16_t speedDownRaw[71] = /*Raw array of speedDown of IRRemote*/;


bool onPowerState(const String &deviceId, bool &state) {
  Serial.printf("Fan turned %s\r\n", state?"on":"off");
  device_state.powerState = state;

  // 發送 IR 信號
  irsend.sendRaw(powerRaw, 71, 38);
  return true;
}

bool onRangeValue(const String &deviceId, int &rangeValue) {
  if(rangeValue < 1) rangeValue = 1;
  if(rangeValue > 10) rangeValue = 10;

  int delta = rangeValue - device_state.fanSpeed;
  Serial.printf("Requested fan speed: %d, current: %d, delta: %d\n", rangeValue, device_state.fanSpeed, delta);

  while(delta != 0) {
    if(delta > 0) {
      irsend.sendRaw(speedUpRaw, 71, 38);
      delta--;
      device_state.fanSpeed++;
    } else {
      irsend.sendRaw(speedDownRaw, 71, 38);
      delta++;
      device_state.fanSpeed--;
    }
    delay(DELAY); // IR 發送間隔
  }

  Serial.printf("Fan speed updated to %d\n", device_state.fanSpeed);
  return true;
}

// Fan 增減 callback（可選，App 直接上下調會自動呼叫）
bool onAdjustRangeValue(const String &deviceId, int &rangeValueDelta) {
  int targetSpeed = device_state.fanSpeed + rangeValueDelta;
  if(targetSpeed < 1) targetSpeed = 1;
  if(targetSpeed > 10) targetSpeed = 10;

  int delta = targetSpeed - device_state.fanSpeed;
  while(delta != 0) {
    if(delta > 0) {
      irsend.sendRaw(speedUpRaw, 71, 38);
      delta--;
      device_state.fanSpeed++;
    } else {
      irsend.sendRaw(speedDownRaw, 71, 38);
      delta++;
      device_state.fanSpeed--;
    }
    delay(DELAY);
  }

  rangeValueDelta = device_state.fanSpeed; // 回傳絕對值
  Serial.printf("Fan speed adjusted to %d\n", device_state.fanSpeed);
  return true;
}

// ------------------- DHT11 Handling -------------------
void handleDHT11() {
  if(!SinricPro.isConnected()) return;
  
  unsigned long now = millis();
  if(now - lastDHTMillis < DHT_INTERVAL) return;
  lastDHTMillis = now;

  float temperature = dht.getTemperature();
  float humidity = dht.getHumidity();

  if(isnan(temperature) || isnan(humidity)) {
    Serial.println("Failed to read DHT11!");
    return;
  }

  if(temperature != lastTemperature || humidity != lastHumidity) {
    Serial.printf("Temperature: %.1f°C, Humidity: %.1f%%\n", temperature, humidity);

    SinricProTemperaturesensor &mySensor = SinricPro[TEMP_SENSOR_ID];
    bool success = mySensor.sendTemperatureEvent(temperature, humidity);
    

    if(success) {
      Serial.printf("Succeeded to send temperature event!\n");
    } else {
      Serial.println("Failed to send temperature event!\n");
    }
    lastTemperature = temperature;
    lastHumidity = humidity;
  }
}

void setup() {
  Serial.begin(115200);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) delay(500);

  irsend.begin();
  dht.setup(DHT_PIN);

  SinricProFanUS &myFan = SinricPro[FAN_ID];
  myFan.onPowerState(onPowerState);
  myFan.onRangeValue(onRangeValue);
  myFan.onAdjustRangeValue(onAdjustRangeValue);

  SinricProTemperaturesensor &mySensor = SinricPro[TEMP_SENSOR_ID];
  
  SinricPro.onConnected([](){ Serial.printf("Connected to SinricPro\r\n"); }); 
  SinricPro.onDisconnected([](){ Serial.printf("Disconnected from SinricPro\r\n"); });
  SinricPro.begin(APP_KEY, APP_SECRET);
  SinricPro.restoreDeviceStates(true);
}

void loop() {
  SinricPro.handle();
  handleDHT11();
  
}
