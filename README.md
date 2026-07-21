# Local C++ Snake

A complete interactive Snake game for the Windows terminal, written in C++.

## Browser version

Open this file in your browser:

```powershell
start .\web\index.html
```

The browser version supports keyboard, buttons, and swipe controls.

## ESP32-C3 browser-hosted version

Open this Arduino sketch:

```powershell
.\esp32_snake\esp32_snake.ino
```

Before uploading, edit these values at the top of the sketch:

```cpp
const char* WIFI_SSID = "NOME_DO_SEU_WIFI";
const char* WIFI_PASSWORD = "SENHA_DO_SEU_WIFI";
```

If the ESP32-C3 cannot connect to that Wi-Fi, it creates its own network:

- SSID: `Snake_ESP32_C3`
- Password: `12345678`

Install the `Adafruit NeoPixel` library in Arduino IDE, select an ESP32-C3 board such as `ESP32C3 Dev Module`, upload, and open the IP printed in Serial Monitor at `115200`.

Optional physical buttons use GPIO `2`, `3`, `4`, and `5`, connected to `GND`; the game also works fully from the browser controls.

## Build with g++

```powershell
g++ -std=c++17 -O2 -Wall -Wextra -pedantic src/main.cpp -o snake.exe
```

## Run

```powershell
.\snake.exe
```

## Controls

- `W`, `A`, `S`, `D` or arrow keys: move
- `P`: pause/resume
- `R`: restart after game over
- `Q` or `Esc`: quit
