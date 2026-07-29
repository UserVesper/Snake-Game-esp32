# Arquitetura proposta

## Visão geral

A arquitetura principal é cliente-servidor em rede local. O ESP32-C3 é a autoridade sobre uma partida única: processa entradas, atualiza o estado e decide colisões. O navegador funciona como terminal gráfico e de controle. A página é entregue por HTTP e, após carregada, abre um WebSocket para comunicação bidirecional.

```mermaid
flowchart LR
    U[Usuário] -->|teclado ou toque| B[Navegador]
    PB[Botões físicos\nGPIO 2–5] --> C[Controle de entrada]
    B -->|HTTP :80| H[Servidor HTTP]
    H -->|HTML/CSS/JS embarcados| B
    B -->|comandos de texto\nWebSocket :81| W[Servidor WebSocket]
    W --> C
    C --> G[Motor do jogo]
    G <--> S[(Estado global\nSnake, comida, placar)]
    G -->|frames binários| W
    W -->|estado/deltas/eventos| B
    G --> L[LED de estado\nGPIO 8]
```

## Componentes

| Componente | Responsabilidade | Localização |
|---|---|---|
| Inicialização | Configurar Serial, pinos, estado, Wi-Fi, HTTP e WebSocket. | `setup()` em `esp32/esp32.ino` |
| Laço cooperativo | Atender rede, ler botões, atualizar jogo e LED sem bloquear longamente. | `loop()` |
| Motor do jogo | Regras, movimento, comida, colisão, pontuação e velocidade. | `resetGame()` a `updateGame()` |
| Entrada física | Ler quatro botões com pull-up e debounce de 100 ms. | `readPhysicalButtons()` |
| Gerência de rede | Tentar modo estação por 20 s e ativar o Access Point como fallback. | `connectToWiFiOrStartAP()` |
| Servidor HTTP | Entregar a interface e a configuração opcional de fundo. | `WebServer`, `handleRoot()` e `handleBg()` |
| Canal em tempo real | Receber comandos e transmitir estado, deltas e eventos. | `WebSocketsServer` e `webSocketEvent()` |
| Cliente embarcado | Renderizar Canvas, adaptar layout, enviar controles e espelhar estado. | constante `HTML_PAGE` |
| Indicação física | Traduzir estado do jogo em padrões do LED. | `updateLed()` |

## Modelo de execução

O firmware usa um laço principal cooperativo e não cria uma tarefa de aplicação adicional. A cada iteração ele:

1. atende uma requisição HTTP pendente;
2. processa eventos do WebSocket;
3. verifica botões físicos;
4. avança o jogo quando o intervalo atual venceu;
5. atualiza o padrão do LED;
6. executa `delay(5)` para permitir o trabalho das tarefas internas do sistema.

O uso de comparações com `millis()` evita pausas longas para temporização do jogo, debounce e LED.

## Estado e ciclo da partida

O estado autoritativo inclui o vetor estático de até 576 pontos, posição da comida, comprimento, pontuação, recorde da sessão, direção atual, direção pendente e flags `running`, `paused` e `gameOver`.

```mermaid
stateDiagram-v2
    [*] --> Pronto: reset
    Pronto --> Jogando: iniciar ou escolher direção
    Jogando --> Pausado: pausar
    Pausado --> Jogando: continuar
    Jogando --> Encerrado: colisão ou tabuleiro cheio
    Encerrado --> Jogando: reiniciar
    Pronto --> Pronto: reiniciar sem iniciar
```

A direção pendente desacopla a entrada recebida da atualização temporal. A validação contra reversão usa a direção do último passo confirmado.

## Protocolo de comunicação

Comandos do cliente para a placa permanecem textuais para simplicidade. Respostas da placa usam frames binários para reduzir tráfego.

| Tipo | Código | Formato | Tamanho |
|---|---:|---|---:|
| Estado completo | `0x01` | tipo, flags, score `uint16 LE`, recorde `uint16 LE`, comida `int8 x/y`, comprimento `uint16 LE`, segmentos `int8 x/y` | `10 + 2 × comprimento` bytes |
| Movimento | `0x02` | tipo, direção | 2 bytes |
| Alimentação | `0x03` | tipo, direção, nova comida x/y | 4 bytes |
| Evento | `0x04` | tipo, evento, byte baixo da pontuação | 3 bytes |

Nos flags do estado completo: bit 0 indica partida ativa, bit 1 pausa, bit 2 fim e bits 3–4 armazenam a direção. Direções: `0` cima, `1` baixo, `2` esquerda e `3` direita. Eventos: `0` reset, `1` início, `2` pausa, `3` continuação e `4` fim.

O cliente recebe um estado completo ao conectar e quando pede `sync`. Nos passos comuns, simula localmente apenas a alteração indicada pelo delta. Isso economiza banda, mas exige ressincronização se um frame for perdido ou inválido.

## Fluxo de conexão

1. A placa tenta conectar-se ao SSID configurado em modo estação.
2. Se não conectar em 20 segundos, cria seu próprio Access Point.
3. O endereço IP é mostrado pela Serial.
4. O navegador solicita `/` na porta 80.
5. O JavaScript conecta a `ws://<host>:81/`.
6. O servidor envia o estado completo apenas ao novo cliente.
7. Em queda do canal, o cliente tenta novamente após 2 segundos.

## Decisões e justificativas

- **ESP32 como autoridade:** evita divergência de regras entre clientes e permite controle físico e web sobre a mesma partida.
- **Interface embutida no sketch:** elimina hospedagem externa e simplifica a demonstração, ao custo de manter um arquivo-fonte grande.
- **Deltas binários:** reduzem o envio normal para 2 ou 4 bytes; o estado completo continua disponível para recuperação.
- **Buffer estático:** limita fragmentação de heap e torna conhecido o pior tamanho do frame completo: 1.162 bytes.
- **Fallback Access Point:** mantém a demonstração possível sem infraestrutura Wi-Fi previamente funcional.
- **Protótipos separados:** permitem validar jogabilidade e aparência sem gravar a placa, embora não compartilhem código diretamente com o firmware.

## Restrições, riscos e débitos técnicos

| Item | Impacto | Tratamento proposto |
|---|---|---|
| HTTP e WebSocket sem TLS/autenticação | Pessoas na rede podem observar ou controlar a partida. | Usar apenas em rede confiável; estudar autenticação ou isolamento. |
| Credenciais compiladas no código | Risco de publicação acidental e necessidade de recompilar. | Manter placeholders no Git; migrar para configuração local não versionada ou portal de provisionamento. |
| Senha padrão conhecida do Access Point | Não protege uma implantação real. | Alterar antes da demonstração e não registrar senha real no repositório. |
| Uma partida global | Todos os clientes podem interferir no mesmo jogo. | Declarar como comportamento do protótipo ou criar sessões futuras. |
| Recorde apenas em RAM | Valor é perdido ao reiniciar a placa. | Persistir em NVS/Preferences em marco futuro. |
| Pontuação de evento em 8 bits | Evento de fim representa apenas valores até 255 sem truncamento. | Migrar evento para dois bytes ou usar estado completo após fim. |
| Sketch monolítico | Aumenta custo de manutenção e teste. | Separar motor, rede, interface e configuração em módulos. |
| Compatibilidade de pinos entre placas | GPIO 8 pode não ser um LED ativo em LOW em todo ESP32-C3. | Confirmar pinout da placa antes de energizar e permitir configuração. |

## Protótipos auxiliares

O diretório `web/` implementa um Snake inteiramente no navegador, com recorde persistido em `localStorage`. Ele não se comunica com a placa. O diretório `desktop/` implementa regras equivalentes em C++17 e usa APIs de console exclusivas do Windows. Ambos apoiam exploração de interface e regras, mas a arquitetura de entrega principal é a do firmware descrita acima.

