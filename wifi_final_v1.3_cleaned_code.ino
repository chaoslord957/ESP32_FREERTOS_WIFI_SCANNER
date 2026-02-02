//list of functions-
//1. wifi scanner---> sends data struct [DONE!!]
// using queue. [DONE!!]
//2. folders updater. recieves data queues [DONE!!]
//IMP- USE MUTEX. [didnt required yet]
//3. screen display lvgl [not using this]
//4. getting CPU loads[DONE!!]
//5. using the oled display and joystick as an
// input for scrolling. [using ooed to show cpu data. joystick yet to be implented][ALL DONE!!]
//6. implement watchdog.

#include <WiFi.h>
#include <LittleFS.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <Wire.h>      // I2C communication
#include <SPI.h>       // SPI communication
#include <TFT_eSPI.h>  // TFT driver
#include <esp_task_wdt.h>
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 160
#define MAX_LIST 20
#define JOY_PIN 34  //joystick control

#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

Adafruit_SSD1306 oled(128, 64, &Wire, -1);
//cpu condition display in oled.
void oled_health_task(void *pvparameter) {
  esp_task_wdt_add(NULL);
  if (!oled.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED Failed");
    vTaskDelete(NULL);
  }

  while (1) {
    esp_task_wdt_reset();
    oled.clearDisplay();
    oled.setTextColor(WHITE);
    oled.setTextSize(1);

    oled.setCursor(0, 0);
    oled.println("SYSTEM HEALTH");
    oled.println("-------------");
    oled.printf("Free Heap: %uK\n", ESP.getFreeHeap() / 1024);
    oled.printf("Min Heap:  %uK\n", ESP.getMinFreeHeap() / 1024);

    // CPU Load approximation
    oled.printf("TFT HWM:   %u\n", uxTaskGetStackHighWaterMark(NULL));
    oled.printf("Uptime: %lu s\n", millis() / 1000);
    oled.printf("CPU Load: %u%%\n", (100 - (uxTaskGetStackHighWaterMark(xTaskGetIdleTaskHandle()) % 100)));

    oled.display();
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

TFT_eSPI tft = TFT_eSPI();


//mutex
SemaphoreHandle_t mutx;
// reset reason for oled- not used in display till now.
String getResetReason() {
  esp_reset_reason_t reason = esp_reset_reason();
  switch (reason) {
    case ESP_RST_POWERON: return "Power On";
    case ESP_RST_SW: return "Software Reset";
    case ESP_RST_PANIC: return "Panic/Crash";
    case ESP_RST_WDT: return "Watchdog Timer";
    default: return "Other";
  }
}
//FUNCTION TO READ ALL THE STORED FILES IN LITTLEFS SYSTEM
void readAllLogs() {
  Serial.println("\n--- STARTING FILESYSTEM CHECK ---");

  File root = LittleFS.open("/logs");
  if (!root || !root.isDirectory()) {
    Serial.println(" - /logs directory not found. Creating it...");
    LittleFS.mkdir("/logs");
    return;
  }

  File file = root.openNextFile();
  while (file) {
    Serial.print("FILE: ");
    Serial.println(file.name());

    while (file.available()) {
      Serial.write(file.read());
    }

    Serial.println("\n--------------------------------");
    file = root.openNextFile();  // Move to the next network log
  }
  Serial.println("--- END OF LOGS ---\n");
}

//-----------task1 wifi scanner---------

//making the wifi packet struct.
struct wifiholder {
  char SSID[33];
  char BSSID[20];
  //String hidden;
  int RSSI;
  int channel;
  int encryption;
  //padding DONE to prevent memory wastage.
};

//finding the signals. updating the packet and sending them
//over the queue.
//QueueHandle_t wifi_packet;
QueueHandle_t wifi_packet_tft;

void wifiscannerTask(void *pvParameters) {
  esp_task_wdt_add(NULL);
  while (1) {
    esp_task_wdt_reset();

    Serial.println("starting wifi scan...");
    int n = WiFi.scanNetworks();

    if (n > 0) {

      struct wifiholder wify;
      for (int i = 0; i < n; i++) {
        //xSemaphoreTake(mutx, portMAX_DELAY);
        strncpy(wify.SSID, WiFi.SSID(i).c_str(), 32);
        wify.SSID[32] = '\0';
        strncpy(wify.BSSID, WiFi.BSSIDstr(i).c_str(), 19);
        wify.BSSID[19] = '\0';
        wify.RSSI = WiFi.RSSI(i);
        wify.channel = WiFi.channel(i);
        wify.encryption = WiFi.encryptionType(i);
        //xSemaphoreGive(mutx);
        //but mutex is not required since queue is threadsafe. therefore commented
        //xQueueSend(wifi_packet, &wify, portMAX_DELAY);
        xQueueSend(wifi_packet_tft, &wify, portMAX_DELAY);
      }
    }
    WiFi.scanDelete();

    //should unlock the mutex before the delay, else Critical Section will be still occupied tho task sleeps.
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

//now the task that catches the packet of queues from wifi_packet and UPDATES THE FILES.
void file_updater(void *pvParameters) {
  esp_task_wdt_add(NULL);
  while (1) {
    esp_task_wdt_reset();
    struct wifiholder u;
    //xQueueReceive(wifi_packet, &u, portMAX_DELAY);
    //mutex given after queue recieve otherwise DEADLOCK for sure. but  mutex not required here since we working with queue.
    //xSemaphoreTake(mutx, portMAX_DELAY);
    String t = String(u.SSID);
    String s = "/logs/" + t;
    s.replace(" ", "_");
    File file = LittleFS.open(s, "w");
    if (file) {
      file.println("--------------------");
      file.printf("SSID: %s\n", u.SSID);
      file.printf("BSSID: %s\n", u.BSSID);
      file.printf("RSSI: %d dBm\n", u.RSSI);
      file.printf("Channel: %d\n", u.channel);
      //file.printf("Hidden: %s\n", u.hidden);
      file.printf("Encryption: %d\n", u.encryption);
      file.println("--------------------");
      file.close();
    }
    Serial.printf("data saved for network: ");
    Serial.println(u.SSID);
    //mutex released.
    //xSemaphoreGive(mutx);
    
  }
}

//function to retrieve the position of the RSSI in the file in littlefs. not used in this code. but can be used as per user.
int getRSSIFromFile(String ssid) {
  String path = "/logs/" + ssid;
  path.replace(" ", "_");

  File file = LittleFS.open(path, "r");
  if (!file) {
    Serial.println("File not found!");
    return -100;  // Return "No Signal" value
  }

  int foundRSSI = -100;


  // 3. Read line by line
  while (file.available()) {
    String line = file.readStringUntil('\n');

    // 4. Search the "RSSI:" key
    int index = line.indexOf("RSSI:");
    if (index != -1) {
      // The number starts after "RSSI: " (6 characters)
      String valStr = line.substring(index + 6);
      foundRSSI = valStr.toInt();
      break;  // Found it, stop reading
    }
  }

  file.close();
  return foundRSSI;
}

//display into the tft lcd display TASK.
void tft_eSPI_task(void *pvparameter) {
  esp_task_wdt_add(NULL);
  tft.init();
  tft.setRotation(1);
  //implementing sprite buffer
  TFT_eSprite spr = TFT_eSprite(&tft);
  spr.createSprite(160, 128);  // Allocate the RAM of 1 screensize
  //Declare and Create the Sprite (Buffer)
  struct wifiholder registry[MAX_LIST];
  int total_networks = 0;

  int scrolloffset = 0;
  int selectedIdx = 0;
  unsigned long lastScrollTime = 0;  //to stop the joystick from moving the list 50 times a second.



  struct wifiholder pack;
  char targetBSSID[20] = "00:00:00:00:00:00";
  float smoothedRSSI = -100.0;
  float targetRSSI = smoothedRSSI;

  pinMode(JOY_PIN, INPUT);

  while (1) {
    esp_task_wdt_reset();
    if (xQueueReceive(wifi_packet_tft, &pack, pdMS_TO_TICKS(10))) {
      // check if we have the neighbour already in the list
      bool exists = false;
      for (int i = 0; i < total_networks; i++) {
        if (strcmp(registry[i].SSID, pack.SSID) == 0) {
          registry[i].RSSI = pack.RSSI;
          exists = true;
          break;
        }
      }
      // If it's new, add it to the rolling list
      if (!exists && total_networks < MAX_LIST) {
        strncpy(registry[total_networks].SSID, pack.SSID, 32);
        registry[total_networks].SSID[32] = '\0';
        strncpy(registry[total_networks].BSSID, pack.BSSID, 19);
        registry[total_networks].RSSI = pack.RSSI;
        total_networks++;
      }
    }
    int joyvalue = analogRead(JOY_PIN);
    unsigned long now = millis();
    if (now - lastScrollTime > 150) {
      //scroll down logic
      if (joyvalue > 3000) {
        if (selectedIdx <= total_networks) {  // Stop at bottom
          selectedIdx++;
          lastScrollTime = now;
        }
      }


      //scroll up logic
      else if (joyvalue < 1000) {
        if (selectedIdx > 0) {  // Stop at top
          selectedIdx--;
          lastScrollTime = now;
        }
      }
    }
    if (total_networks > 0 && selectedIdx < total_networks) {
      float currentTarget = (float)registry[selectedIdx].RSSI;
      smoothedRSSI += (currentTarget - smoothedRSSI) * 0.2;  // Smoothening the signal strength change
      strcpy(targetBSSID, registry[selectedIdx].BSSID);      // Drawing in RAM
    } else {
      smoothedRSSI = -100;
      strcpy(targetBSSID, "Scanning...");
    }
    spr.fillSprite(TFT_BLACK);  // Clear the buffer

    // function call passing the sprite pointer
    drawProSpeedo(&spr, (int)smoothedRSSI, targetBSSID, scrolloffset, total_networks, registry, selectedIdx);

    //push the buffer
    spr.pushSprite(0, 0);
    vTaskDelay(pdMS_TO_TICKS(30));  // Frame rate (~33 FPS)
  }
}

void drawProSpeedo(TFT_eSprite *spr, int rssi, char bssid[20], int scrolloffset, int total_networks, struct wifiholder *registry, int selectedIdx) {
  int x = 40;
  int y = 40;
  int r = 30;
  int w = 3;
  int angle = map(rssi, -100, -20, 90, 270);

  // draw background full arc
  spr->drawSmoothArc(x, y, r, r - w, 90, 270, 0x2104, TFT_BLACK);

  //  Draw Active Signal Arc 
  if(rssi+100> 45)
  spr->drawSmoothArc(x, y, r, r - w, 90, angle, TFT_GREEN, TFT_BLACK, true);
  else   spr->drawSmoothArc(x, y, r, r - w, 90, angle, TFT_RED, TFT_BLACK, true);


  // 3. Draw central number
  spr->setTextDatum(MC_DATUM);
  spr->setTextColor(TFT_WHITE, TFT_BLACK);
  spr->drawNumber(rssi + 100, x, y, 4);  //+100 ensures values are understandable.

  //draw the MAC address
  spr->setTextDatum(BC_DATUM);
  spr->setTextColor(TFT_BLUE);
  spr->drawString(bssid, 64, 120, 2);

  // Draw a small "Other Networks" header
  spr->setTextDatum(TL_DATUM);
  spr->setTextColor(TFT_GOLD);
  spr->drawString("NETWORKS:", 90, 5, 2);
  int j = 0;
  spr->setTextColor(TFT_WHITE);
  if (selectedIdx < scrolloffset) {
    scrolloffset = selectedIdx;  // Scroll up
  }
  if (selectedIdx >= scrolloffset + 5) {
    scrolloffset = selectedIdx - 4;  // Scroll down
  }

  for (int i = 0; i < 5; i++) {
    int idx = scrolloffset + i;  

    if (idx < total_networks) {
      int lineY = 25 + (i * 15);

      // If this specific network is the one the user selected, make it GREEN
      if (idx == selectedIdx) {
        spr->setTextColor(TFT_GREEN, TFT_BLACK);
        // Drawing a small arrow or bullet point next to it ;)
        spr->drawString(">", 75, lineY, 2);
      } else {
        spr->setTextColor(TFT_WHITE, TFT_BLACK);
      }

      spr->drawString(registry[idx].SSID, 85, lineY, 2);
    }
  }
}





void setup() {
  Serial.begin(115200);
  // the configuration struct for the watchdog.
  esp_task_wdt_config_t twdt_config = {
    .timeout_ms = 10000,             // 10 seconds (note: it's now in milliseconds!)
    .idle_core_mask = (1 << 2) - 1,  // Monitor both cores (Core 0 and Core 1) right-shift bitwise.
    .trigger_panic = true            // Yes, restart the ESP32 if it hangs
  };

  // Initialize the watchdog with the struct
  esp_task_wdt_init(&twdt_config);

  //create the semaphore
  mutx = xSemaphoreCreateMutex();
  //initialise LittleFS.
  if (!LittleFS.begin(true)) {
    Serial.println("LittleFS mount creation failed!");
    return;
  }
  //make the task queue.
  //wifi_packet = xQueueCreate(3, sizeof(wifiholder));
  wifi_packet_tft = xQueueCreate(3, sizeof(wifiholder));
  if ( wifi_packet_tft == NULL) {
    Serial.println("Queue creation failed!");
    return;
  }
  //initialise WIFI.
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();  //to disconnect from any previously connected network.

  //task creation!! FREERTOS!!
  xTaskCreatePinnedToCore(
    wifiscannerTask,
    "wifi scanning in the air!",
    4096,
    NULL,
    7,
    NULL,
    0);

//commented the file management system. enable it only when required.
  // xTaskCreatePinnedToCore(
  //   file_updater,
  //   "UPDATING THE FILES!",
  //   4096,
  //   NULL,
  //   5,
  //   NULL,
  //   0);

  xTaskCreatePinnedToCore(  
    tft_eSPI_task,
    "printing the rssi meter",
    16384,
    NULL,
    5,
    NULL,
    1);

  xTaskCreatePinnedToCore(oled_health_task,
                          "OLED_Health",
                          2048,
                          NULL,
                          5,
                          NULL,
                          1);


  // readAllLogs();
}

void loop() {
  vTaskDelete(NULL);  //deleting this useless loop task.
}
