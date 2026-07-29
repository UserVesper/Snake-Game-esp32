# Instalação e uso

## Firmware ESP32-C3

### Materiais

- placa ESP32-C3 compatível;
- cabo USB de dados;
- computador com Arduino IDE;
- opcionalmente, quatro botões momentâneos e fios;
- computador ou celular com navegador moderno.

### Dependências de software

1. Instale a Arduino IDE.
2. No Gerenciador de Placas, instale o pacote `esp32` da Espressif Systems.
3. No Gerenciador de Bibliotecas, instale **WebSockets**, do projeto `arduinoWebSockets`, que disponibiliza o cabeçalho `WebSocketsServer.h`.
4. Selecione o modelo exato da sua placa. Para uma placa genérica, `ESP32C3 Dev Module` é o perfil esperado pelo projeto.

O sketch usa `Arduino.h`, `WiFi.h` e `WebServer.h` fornecidos pelo core ESP32. Não há dependência de Adafruit NeoPixel na versão atual.

### Configuração segura da rede

No início de `esp32/esp32.ino`, substitua apenas localmente:

```cpp
const char* WIFI_SSID     = "NOME_DO_SEU_WIFI";
const char* WIFI_PASSWORD = "SENHA_DO_SEU_WIFI";
```

Não faça commit de uma senha real. Antes de uma demonstração pública, altere também `AP_PASSWORD`, preservando o mínimo de oito caracteres exigido pelo Wi-Fi.

### Botões físicos opcionais

Cada botão deve ligar o GPIO correspondente ao `GND` quando pressionado. O firmware habilita `INPUT_PULLUP`, portanto não é necessário resistor externo de pull-up para o protótipo.

| Direção | GPIO |
|---|---:|
| Cima | 2 |
| Baixo | 3 |
| Esquerda | 4 |
| Direita | 5 |

O LED de estado foi configurado no GPIO 8 e considerado ativo em nível baixo. Confirme o esquema da sua placa antes da montagem: clones e outros modelos podem usar pino ou polaridade diferentes.

### Gravação e acesso

1. Abra `esp32/esp32.ino` na Arduino IDE.
2. Selecione a placa e a porta serial corretas.
3. Compile e envie o sketch.
4. Abra o Monitor Serial em `115200` baud.
5. Aguarde o endereço apresentado após a conexão.
6. Na mesma rede, abra `http://<ip-informado>`.

Se a estação não conectar em 20 segundos, o firmware cria o Access Point `Snake_ESP32_C3`. Conecte o celular ou computador à rede exibida na Serial e abra o IP do AP, normalmente informado como `192.168.4.1`. Use o endereço mostrado pela placa como fonte correta.

### Controles e comportamento

| Ação | Computador | Celular/tablet | Hardware |
|---|---|---|---|
| Mover | Setas ou `WASD` | D-pad na tela | Botões GPIO 2–5 |
| Iniciar | Botão Iniciar ou `Espaço` | Botão Iniciar ou uma direção | Uma direção |
| Pausar/continuar | `P`, `Espaço` durante a partida ou botão Pausar | Botão Pausar | Não disponível |
| Reiniciar | `R` ou botão Reiniciar | Botão Reiniciar | Não disponível |

Ao ocultar a página durante uma partida, o cliente pede pausa. Ao retornar, solicita um estado completo. Outros clientes conectados compartilham a mesma partida.

### Padrões do LED

| Estado | Padrão esperado |
|---|---|
| Pronto | Aceso continuamente |
| Jogando | Apagado |
| Pausado | Pisca a cada 500 ms |
| Fim de jogo | Pisca a cada 150 ms por 3 s e depois apaga |

### Diagnóstico

- **Falha ao compilar `WebSocketsServer.h`:** instale ou atualize a biblioteca `arduinoWebSockets`.
- **Porta serial ausente:** confira cabo de dados, driver, modo de boot e permissões do sistema.
- **Página não abre:** confirme que cliente e placa estão na mesma rede e use exatamente o IP da Serial.
- **Modo estação falha:** redes de 5 GHz não são atendidas; confira SSID e senha de uma rede de 2,4 GHz.
- **Comandos atrasam ou a placa reinicia:** observe os logs `[HEAP]`; registre o valor livre e o mínimo histórico por vários minutos.
- **LED invertido ou inoperante:** confira pino e polaridade da variante de placa.
- **Botão aciona sozinho:** revise aterramento, conexão e pino; o contato deve fechar contra `GND`.

## Protótipo web autônomo

Não exige instalação. Abra `web/index.html` diretamente em um navegador atual. O estado é local ao navegador e o recorde é salvo em `localStorage`.

Se preferir servi-lo por HTTP, execute na raiz do repositório uma ferramenta local de sua escolha e acesse `/web/`. Esse servidor é apenas para o protótipo e não substitui o servidor do ESP32.

## Protótipo desktop Windows

### Compilação direta

Com MinGW-w64/G++ disponível no `PATH`:

```powershell
g++ -std=c++17 -O2 -Wall -Wextra -pedantic desktop/src/main.cpp -o desktop/snake.exe
.\desktop\snake.exe
```

### Compilação com CMake

```powershell
cmake -S desktop -B desktop/build
cmake --build desktop/build --config Release
```

O código usa `windows.h` e `conio.h`, além de sequências ANSI. Execute-o em um terminal Windows compatível. Controles: setas ou `WASD`, `P` para pausa, `R` para reiniciar após o fim e `Q`/`Esc` para sair.
