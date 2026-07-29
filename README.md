# Snake Game para ESP32-C3

Jogo Snake executado por um ESP32-C3 e controlado por uma interface web responsiva. O microcontrolador mantém o estado oficial da partida, hospeda a página por HTTP e sincroniza os navegadores por WebSocket. O repositório também contém protótipos independentes para navegador e terminal Windows.

> Situação da entrega: documentação inicial preparada para a Semana 1. A publicação da Release `v0.1.0`, a geração do PDF e o envio ao Moodle ainda exigem ações manuais do responsável pela equipe.

## Motivação

O projeto aplica conceitos de sistemas embarcados, comunicação em rede e interfaces interativas em um produto simples de demonstrar. O Snake oferece regras conhecidas e permite concentrar o desenvolvimento nos desafios técnicos: recursos limitados do ESP32-C3, entrada física e remota, servidor embarcado e sincronização em tempo real.

Os objetivos, o problema e os critérios de sucesso estão detalhados em [Motivação e objetivos](docs/01-motivacao-e-objetivos.md).

## Funcionalidades atuais

- partida de Snake em tabuleiro `24 × 24`, processada no ESP32-C3;
- pontuação, recorde durante a sessão, pausa, reinício e aumento gradual de velocidade;
- controles pelo teclado, direcional virtual móvel ou quatro botões físicos opcionais;
- conexão a uma rede Wi-Fi de 2,4 GHz, com fallback para Access Point;
- interface web servida pelo próprio ESP32 via HTTP;
- sincronização de clientes via WebSocket e protocolo binário compacto de deltas;
- indicação de estado pelo LED integrado no GPIO 8;
- protótipos autônomos para navegador e terminal Windows.

## Organização do repositório

```text
.
├── desktop/
│   ├── CMakeLists.txt       # Build CMake da versão Windows
│   ├── snake.exe            # Binário versionado da versão desktop
│   └── src/main.cpp         # Protótipo C++17 para terminal
├── docs/                    # Documentação da Semana 1
├── esp32/esp32.ino          # Firmware e página web embarcada
├── web/
│   ├── game.js              # Regras do protótipo web autônomo
│   ├── index.html           # Estrutura da interface
│   └── styles.css           # Apresentação responsiva
├── CHANGELOG.md
├── RELEASE_NOTES_v0.1.0.md
└── README.md
```

## Início rápido

### Protótipo web

Abra `web/index.html` em um navegador moderno. Ele não exige ESP32 nem servidor externo.

Controles: setas ou `WASD` para mover, `Espaço`/`Enter` para iniciar, `P` para pausar e `R` para reiniciar. Em telas sensíveis ao toque, use os botões direcionais ou deslize sobre o tabuleiro.

### Firmware ESP32-C3

Requisitos principais:

- placa compatível com ESP32-C3;
- Arduino IDE com o pacote de placas `esp32`;
- biblioteca **WebSockets** (projeto `arduinoWebSockets`), que fornece `WebSocketsServer.h`;
- rede Wi-Fi de 2,4 GHz, ou dispositivo capaz de se conectar ao Access Point do ESP32.

Edite `WIFI_SSID` e `WIFI_PASSWORD` em `esp32/esp32.ino`, selecione uma placa compatível — por exemplo, `ESP32C3 Dev Module` — e envie o sketch. Abra o Monitor Serial em `115200` baud e acesse o endereço IP informado. Se a conexão falhar após 20 segundos, conecte-se à rede de contingência indicada no monitor.

As instruções completas, incluindo pinagem e solução de problemas, estão em [Instalação e uso](docs/04-instalacao-e-uso.md).

### Protótipo desktop

No Windows, com um compilador C++17:

```powershell
g++ -std=c++17 -O2 -Wall -Wextra -pedantic desktop/src/main.cpp -o desktop/snake.exe
.\desktop\snake.exe
```

Também é possível gerar o projeto com CMake. Essa versão depende de `windows.h` e `conio.h` e, portanto, não é portável diretamente para Linux ou macOS.

## Documentação

Leia os documentos na ordem abaixo; a mesma ordem é usada para compor o relatório em PDF:

1. [Motivação e objetivos](docs/01-motivacao-e-objetivos.md)
2. [Requisitos](docs/02-requisitos.md)
3. [Arquitetura](docs/03-arquitetura.md)
4. [Instalação e uso](docs/04-instalacao-e-uso.md)
5. [Testes e validação](docs/05-testes-e-validacao.md)
6. [Roadmap](docs/06-roadmap.md)
7. [Guia da entrega da Semana 1](docs/07-guia-de-entrega.md)

Consulte também as [notas da primeira Release](RELEASE_NOTES_v0.1.0.md) e o [histórico de mudanças](CHANGELOG.md).

## Estado da validação

A documentação foi derivada dos arquivos-fonte existentes. A sintaxe do JavaScript pode ser verificada com `node --check web/game.js`. A compilação do desktop requer Windows, e a validação integral do firmware requer a placa e a cadeia Arduino; por isso, os testes manuais de hardware permanecem identificados como pendentes em [Testes e validação](docs/05-testes-e-validacao.md).

## Entrega da Semana 1

O remoto configurado é <https://github.com/UserVesper/Snake-Game-esp32>. O passo a passo para revisar a visibilidade pública, criar a Release `v0.1.0`, compilar os Markdown em PDF e entregar no Moodle está no [Guia da entrega](docs/07-guia-de-entrega.md).
