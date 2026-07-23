# Snake Game - ESP32-C3 & Protótipos

Este projeto contém o jogo **Snake (Cobrinha)** organizado em módulos por plataforma.

---

## 📁 Estrutura do Projeto

```text
├── web/         # Protótipo Web (HTML5, CSS3, JavaScript)
├── esp32/       # Firmware para ESP32-C3 (Arduino Sketch)
└── desktop/     # Versão em C++ para terminal Windows
```

---

## 🌐 Versão Web (`/web`)

Protótipo interativo para navegadores modernos, com suporte a teclado, botões virtuais e gestos de deslizar (swipe).

**Como testar:**
```powershell
start .\web\index.html
```

---

## ⚡ Versão ESP32-C3 (`/esp32`)

Firmware para a placa ESP32-C3. O ESP32 cria um Web Server com a interface do jogo, além de controlar LED NeoPixel integrado e suporte a botões físicos.

**Como usar:**
1. Abra o arquivo [esp32.ino](file:///c:/projetos/Snake%20game%20for%20esp%2032/esp32/esp32.ino) na Arduino IDE.
2. Configure as credenciais da sua rede Wi-Fi nas constantes no topo do arquivo:
   ```cpp
   const char* WIFI_SSID = "NOME_DO_SEU_WIFI";
   const char* WIFI_PASSWORD = "SENHA_DO_SEU_WIFI";
   ```
3. Caso não conecte ao Wi-Fi configurado, o ESP32 criará um Ponto de Acesso (Access Point):
   - **SSID:** `Snake_ESP32_C3`
   - **Senha:** `12345678`
4. Instale a biblioteca **Adafruit NeoPixel** na Arduino IDE.
5. Selecione a placa `ESP32C3 Dev Module`, faça o upload e abra o IP informado no Monitor Serial (115200 baud).
6. *(Opcional)* Botões físicos nos GPIOs `2`, `3`, `4` e `5` (ligados ao `GND`).

---

## 🖥️ Versão Terminal Desktop (`/desktop`)

Versão interativa escrita em C++17 para terminal do Windows.

**Compilar e Executar:**
```powershell
g++ -std=c++17 -O2 -Wall -Wextra -pedantic desktop/src/main.cpp -o desktop/snake.exe
.\desktop\snake.exe
```

**Controles:**
- `W`, `A`, `S`, `D` ou Setas: Mover
- `P`: Pausar / Continuar
- `R`: Reiniciar
- `Q` ou `Esc`: Sair
