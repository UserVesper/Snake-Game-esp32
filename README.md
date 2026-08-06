# Snake Game para ESP32-C3

Projeto de um jogo Snake embarcado, executado por um ESP32-C3 e controlado por uma interface web responsiva. O microcontrolador mantém o estado oficial da partida, hospeda a página por HTTP e sincroniza os clientes por WebSocket. O firmware foi modularizado na Semana 2 e agora inclui IA híbrida, persistência do recorde em memória não volátil e suporte experimental a um controlador Raspberry Pi 3B com a placa Freenove. O repositório também contém protótipos independentes para navegador e terminal Windows.

## Estado do projeto

A implementação atual é uma base funcional e modularizada. A diferença entre a proposta original para Raspberry Pi 3B, a arquitetura refinada para ESP32-C3 e os avanços das Semanas 1 e 2 está documentada no relatório.

| Área | Situação atual |
|---|---|
| Lógica Snake, colisões, comida e pontuação | Implementada |
| Firmware dividido em módulos especializados | Implementado na Semana 2 |
| Interface web responsiva, swipe, status da conexão e efeitos visuais | Implementados |
| HTTP e WebSocket no ESP32-C3 | Implementados |
| Teclado, D-pad web e quatro botões direcionais | Implementados |
| Access Point Wi-Fi criado pelo ESP32-C3 | Implementado |
| IA com A*, BFS, Ciclo Hamiltoniano e Flood Fill | Implementada e ajustada na Semana 2 |
| Grid de ocupação com consultas em O(1) | Implementado na Semana 2 |
| Persistência do recorde em NVS | Implementada na Semana 2 |
| Imagem ou GIF de fundo armazenado em flash | Implementado e configurável |
| Controlador Raspberry Pi com joystick e botões | Código criado; integração ainda não validada |
| LED simples de estado | Implementado parcialmente em relação à proposta RGB |
| Potenciômetro, LDR, servo e botão físico de reset | Planejados |
| Armadilhas | Planejado |
| Validação em hardware e latência menor que 100 ms | Pendente de evidência |

## Funcionalidades disponíveis

- tabuleiro `24 × 24` processado no ESP32-C3;
- movimento, crescimento, pontuação, pausa, reinício e modo reverso;
- recorde persistido na memória NVS do ESP32-C3;
- velocidade padrão de 100 ms por passo e ajuste remoto entre 5 e 500 ms;
- interface web servida pela própria placa na porta 80;
- sincronização em tempo real por WebSocket na porta 81;
- protocolo binário compacto de estado completo e eventos;
- controles por teclado, direcional virtual e botões nos GPIOs 2–5;
- controle por gesto de deslizar no Canvas em dispositivos móveis;
- Access Point `Snake_ESP32_C3` criado pela própria placa;
- indicador visual de conexão WebSocket e animação ao coletar a comida;
- plano de fundo opcional em GIF, PNG ou JPEG, servido pela rota `/bg`;
- IA baseada em A*, BFS, Ciclo Hamiltoniano e Flood Fill, com fallback seguro nos cantos;
- indicação de estados pelo LED integrado configurado no GPIO 8;
- controlador experimental para Raspberry Pi 3B com joystick ADS7830 e quatro botões;
- protótipos autônomos para navegador e terminal Windows.

## Estrutura

```text
.
├── desktop/
│   ├── CMakeLists.txt       # Build CMake da versão Windows
│   ├── snake.exe            # Binário atual da versão desktop
│   └── src/main.cpp         # Protótipo C++17 para terminal
├── docs/
│   └── relatorio.md         # Relatório acumulado das Semanas 1 e 2
├── esp32/
│   ├── esp32.ino            # Ponto de entrada: setup() e loop()
│   ├── config.h             # Configurações, enums e constantes globais
│   ├── game_logic.h/.cpp    # Regras, estado, comida, pontuação e NVS
│   ├── ai_bot.h/.cpp        # A*, BFS, Ciclo Hamiltoniano e Flood Fill
│   ├── network_manager.h/.cpp # HTTP, WebSocket e Access Point
│   ├── led_control.h/.cpp   # Padrões do LED integrado
│   ├── buttons.h/.cpp       # Leitura e debounce dos botões físicos
│   ├── web_page.h           # Interface web armazenada em PROGMEM
│   └── background.h         # Imagem de fundo codificada em Base64
├── raspberry/
│   ├── rpi_controller.py    # Joystick, botões e cliente WebSocket
│   ├── setup_wifi.sh        # Configuração de Wi-Fi, I2C e dependências
│   ├── requirements.txt     # Dependências Python
│   └── README.md            # Montagem, instalação e diagnóstico
├── web/
│   ├── game.js              # Lógica do protótipo web autônomo
│   ├── index.html           # Estrutura da interface
│   └── styles.css           # Apresentação responsiva
├── LICENSE                  # GNU General Public License v3.0
└── README.md
```

## Execução rápida

### Protótipo web

Abra `web/index.html` em um navegador moderno. Não é necessário servidor nem ESP32.

Controles: setas ou `WASD` para mover, `Espaço`/`Enter` para iniciar, `P` para pausar e `R` para reiniciar. Em dispositivos móveis, use os botões direcionais ou deslize sobre o tabuleiro.

### Firmware ESP32-C3

Requisitos:

- placa compatível com ESP32-C3;
- Arduino IDE com o pacote de placas `esp32`;
- biblioteca **WebSockets**, do projeto `arduinoWebSockets`;
- navegador moderno e rede Wi-Fi de 2,4 GHz, ou conexão direta ao Access Point da placa.

Selecione o perfil correspondente à placa — por exemplo, `ESP32C3 Dev Module` —, envie o sketch e abra o Monitor Serial em `115200` baud. A placa cria o Access Point `Snake_ESP32_C3`; conecte-se a ele e acesse o IP informado no monitor, normalmente `http://192.168.4.1`.

Os botões direcionais opcionais ligam os GPIOs 2, 3, 4 e 5 ao `GND`. O código considera o LED do GPIO 8 ativo em nível baixo; confirme o pinout da sua placa antes da montagem.

O plano de fundo embarcado pode ser removido de compilações rápidas alterando `ENABLE_BACKGROUND_IMAGE` para `0` em `esp32/config.h`.

### Controlador Raspberry Pi 3B

O diretório `raspberry/` contém um controlador para a Freenove Projects Board v1.2. Ele lê os eixos X e Y do joystick pelo ADC I2C ADS7830, trata quatro botões nos GPIOs 16, 21, 26 e 20 e envia comandos ao ESP32-C3 por WebSocket. O script também tenta restaurar automaticamente as conexões Wi-Fi e WebSocket.

Na Raspberry Pi, execute:

```bash
cd raspberry
sudo bash setup_wifi.sh
sudo python3 rpi_controller.py
```

Segundo o registro da Semana 2, essa integração ainda não funcionou em hardware e permanece pendente de diagnóstico e validação. Consulte [`raspberry/README.md`](raspberry/README.md) para montagem e solução de problemas.

### Protótipo desktop

No Windows, com G++ compatível com C++17:

```powershell
g++ -std=c++17 -O2 -Wall -Wextra -pedantic desktop/src/main.cpp -o desktop/snake.exe
.\desktop\snake.exe
```

Essa versão usa `windows.h` e `conio.h`, portanto não é diretamente portável para Linux ou macOS.

## Licença

Este projeto é distribuído sob a [GNU General Public License v3.0](LICENSE). Distribuições e trabalhos derivados devem respeitar os termos dessa licença, incluindo a disponibilização do código-fonte correspondente quando aplicável.
