📡 RTOS-Based Dual-Core WiFi Analyzer & Logger
==============================================

A high-performance, multi-threaded embedded system designed to analyze WiFi environments in real-time. Built on the **ESP32**, this project leverages **FreeRTOS** to decouple blocking hardware operations (WiFi scanning, Flash I/O) from time-critical UI rendering, achieving a fluid 30FPS interface while logging data concurrently.

⚡ Demo & Interface
------------------

**The UI features:**

*   **TFT Display (Right):** Real-time RSSI Gauge, scrolling list of active networks, and BSSID tracking.
    
*   **OLED Display (Left):** System Health Monitor (Heap Memory, CPU Load, Stack High Water Mark, Uptime).
    

🏗 System Architecture
----------------------

This firmware moves beyond the traditional "Super Loop" architecture by utilizing the ESP32's dual-core capabilities. Tasks are pinned to specific cores to ensure UI fluidity does not degrade during heavy network operations.

### Core Assignment & Task Flow

*   **Core 0 (System & I/O):**
    
    *   wifiScannerTask: Handles the blocking 802.11 scanning operations.
        
    *   fileUpdaterTask: Receives network packets via Queues and persists logs to LittleFS (Flash memory).
        
*   **Core 1 (Application & UI):**
    
    *   tftTask: Manages the GUI, joystick input interpolation, and sprite rendering.
        
    *   oledHealthTask: Monitors system resources and calculates CPU load.
        

### Data Flow Diagram

Code snippet

`     A[WiFi Hardware] -->|Scan Result| B(Scanner Task - Core 0)      B -->|xQueueSend| C{Data Queue}      C -->|xQueueReceive|——> D(File Logger Task - Core 0)      C -->|xQueueReceive|——> E(UI Renderer Task - Core 1)      D -->|Write|—→ F[LittleFS / Flash]      E -->|SPI| G[TFT Display]      H[Joystick] -->|Analog Read| E   `

🚀 Key Technical Features
-------------------------

### 1\. Concurrency with FreeRTOS

Instead of blocking the main loop, the system uses **Inter-Task Communication (ITC)**:

*   **Queues:** wifi\_packet and wifi\_packet\_tft queues transport struct data safely between the scanning thread and the consuming threads (UI and Logger).
    
*   **Mutexes:** (Implemented for future scalability) to protect shared resources if global state management is needed.
    

### 2\. Flicker-Free Graphics (Double Buffering)

The UI does not draw directly to the screen (which causes flicker). Instead, it uses **Sprites (RAM Buffers)** via TFT\_eSprite:

1.  A "Canvas" is created in RAM (spr.createSprite).
    
2.  Gauges, text, and arcs are drawn onto this canvas.
    
3.  The completed frame is pushed to the display driver via SPI in one operation (spr.pushSprite).
    

*   _Result:_ Smooth animations and scrolling even when the ESP32 is under load.
    

### 3\. Robust Fault Handling

*   **Hardware Watchdog (WDT):** esp\_task\_wdt is integrated. If any critical task hangs (e.g., WiFi driver lockup) for >10 seconds, the system forces a hardware reboot.
    
*   **Stack Monitoring:** The OLED displays uxTaskGetStackHighWaterMark, allowing for real-time monitoring of stack overflows during development.
    

🛠 Hardware Setup
-----------------

**ComponentESP32 PinProtocolNotes:
TFT ST7735 (1.8")**VSPI (Default)SPIRequires TFT\_eSPI user setup  
**OLED SSD1306** 21 (SDA), 22 (SCL)I2CSystem Health Display**  
Joystick (X-Axis)**GPIO 34 Analog Input**  
Joystick (Button)**N/A Digital(Reserved for future use)**  

------------------

Key Function Logic:

*   wifiscannerTask: Scans, creates wifiholder struct, sanitizes strings, pushes to Queue.
    
*   drawProSpeedo: Custom graphics function that accepts a Sprite pointer \*spr to render the speedometer gauge and list overlay.
    
*   file\_updater: Deserializes queue data and appends unique network logs to /logs/SSID\_NAME.
    
*   oledhealthtask- updates the cpu statistics in real-time.
    

🔮 Future Roadmap
-----------------

*   **Flash Wear Leveling:** Optimize the file\_updater to cache results in RAM and only write to Flash on _new_ network discovery or periodic intervals (preventing SPI Flash wear).
    
*   **Promiscuous Mode:** Switch from active scanning to packet sniffing for traffic analysis.
    

👨‍💻 Author
------------

**\[debanjan banerjee\]**

_IIEST SHIBPUR, CST_

*   **Interests:** Embedded Systems, RTOS, Low-Level Firmware.
    
*   **Contact:** \[www.linkedin.com/in/debanjan-banerjee-294254382\] | \[chaoslord957@gmail.com\]
    

_Built with ❤️ using ESP32 & FreeRTOS_
