# Snake Game para ESP32-C3

Projeto de um jogo Snake embarcado, executado por um ESP32-C3 e controlado por uma interface web responsiva. O microcontrolador mantém o estado oficial da partida, hospeda a página por HTTP e sincroniza os navegadores por WebSocket. O repositório também contém protótipos independentes para navegador e terminal Windows.

## Estado do projeto

A implementação atual é a base funcional do projeto. Recursos dos relatórios anteriores — potenciômetro, LDR, LED RGB, servo, armadilhas, botão físico de reset e bot com BFS/A* — foram preservados como requisitos propostos, mas ainda não estão implementados. A diferença entre a proposta original para Raspberry Pi 3B e a arquitetura refinada para ESP32-C3 está documentada no relatório.

| Área | Situação atual |
|---|---|
| Lógica Snake, colisões, comida e pontuação | Implementada |
| Interface web responsiva | Implementada |
| HTTP e WebSocket no ESP32-C3 | Implementados |
| Teclado, D-pad web e quatro botões direcionais | Implementados |
| Wi-Fi com fallback para Access Point | Implementado |
| LED simples de estado | Implementado parcialmente em relação à proposta RGB |
| Potenciômetro, LDR, servo e botão físico de reset | Planejados |
| Armadilhas e bot BFS/A* | Planejados |
| Validação em hardware e latência menor que 100 ms | Pendente de evidência |

## Funcionalidades disponíveis

- tabuleiro `24 × 24` processado no ESP32-C3;
- movimento, crescimento, pontuação, recorde da sessão, pausa e reinício;
- aumento gradual de velocidade entre 150 ms e 100 ms por passo;
- interface web servida pela própria placa na porta 80;
- sincronização em tempo real por WebSocket na porta 81;
- protocolo binário compacto de estado completo, deltas e eventos;
- controles por teclado, direcional virtual e botões nos GPIOs 2–5;
- conexão a Wi-Fi de 2,4 GHz ou criação de Access Point após timeout;
- indicação de estados pelo LED integrado configurado no GPIO 8;
- protótipos autônomos para navegador e terminal Windows.

## Estrutura

```text
.
├── desktop/
│   ├── CMakeLists.txt       # Build CMake da versão Windows
│   ├── snake.exe            # Binário atual da versão desktop
│   └── src/main.cpp         # Protótipo C++17 para terminal
├── docs/
│   └── relatorio.md         # Relatório completo da Semana 1
├── esp32/
│   └── esp32.ino            # Firmware e página web embarcada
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

Edite localmente `WIFI_SSID` e `WIFI_PASSWORD` no início de `esp32/esp32.ino`, sem publicar credenciais reais. Selecione o perfil correspondente à placa — por exemplo, `ESP32C3 Dev Module` —, envie o sketch e abra o Monitor Serial em `115200` baud. Acesse o IP informado. Se o Wi-Fi não conectar em 20 segundos, a placa cria a rede de contingência `Snake_ESP32_C3`.

Os botões direcionais opcionais ligam os GPIOs 2, 3, 4 e 5 ao `GND`. O código considera o LED do GPIO 8 ativo em nível baixo; confirme o pinout da sua placa antes da montagem.

### Protótipo desktop

No Windows, com G++ compatível com C++17:

```powershell
g++ -std=c++17 -O2 -Wall -Wextra -pedantic desktop/src/main.cpp -o desktop/snake.exe
.\desktop\snake.exe
```

Essa versão usa `windows.h` e `conio.h`, portanto não é diretamente portável para Linux ou macOS.

## Relatório

Toda a documentação acadêmica está consolidada em [docs/relatorio.md](docs/relatorio.md). O arquivo contém:

- motivação e objetivos;
- transcrição e refinamento dos requisitos anteriores;
- comparação entre a arquitetura originalmente proposta para Raspberry Pi 3B e a arquitetura para ESP32-C3;
- diagramas de blocos, sequência, estados e fluxo;
- rastreabilidade entre requisitos, arquitetura, código e testes;
- instalação, plano de testes, riscos, roadmap e checklist da entrega.

Para gerar o PDF com Pandoc:

```bash
pandoc docs/relatorio.md --from=gfm --toc --number-sections \
  -V lang=pt-BR -V geometry:margin=2.5cm \
  -o snake-game-esp32-semana-1.pdf
```

Diagramas Mermaid precisam de um filtro/extensão compatível ou devem ser exportados para imagem antes da versão final do PDF.

## Release da Semana 1

Após preencher a identificação acadêmica e registrar os testes em hardware, crie a tag e a primeira Release no GitHub:

```bash
git tag -a v0.1.0 -m "Primeira entrega do Snake Game para ESP32-C3"
git push origin v0.1.0
```

Use como descrição da Release um resumo da implementação, dos recursos planejados e das limitações registradas no relatório.

## Licença

Este projeto é distribuído sob a [GNU General Public License v3.0](LICENSE). Distribuições e trabalhos derivados devem respeitar os termos dessa licença, incluindo a disponibilização do código-fonte correspondente quando aplicável.
