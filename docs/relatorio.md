# Relatório da Semana 1 — Snake Game para ESP32-C3

| Campo | Informação |
|---|---|
| Instituição | `[preencher]` |
| Disciplina | `[preencher]` |
| Docente | `[preencher]` |
| Equipe e matrículas | `[preencher]` |
| Projeto | Snake Game para ESP32-C3 |
| Repositório | <https://github.com/UserVesper/Snake-Game-esp32> |
| Versão da entrega | `v0.1.0` |
| Data | `[preencher]` |

## Resumo

Este relatório apresenta a motivação, os requisitos e a arquitetura do Snake Game embarcado, refinando as decisões registradas em relatórios anteriores à luz do código disponível no repositório. A proposta inicial considerava uma Raspberry Pi 3B, aplicação C++, sensores analógicos conectados por MCP3008, botões tratados por interrupção, feedback com LED RGB e servo e um bot baseado em BFS ou A*. A implementação atual migrou o alvo para ESP32-C3 e entrega o núcleo jogável, servidor HTTP, WebSocket, interface web, controles remotos e botões direcionais. Os demais recursos permanecem como evolução arquitetural. A distinção explícita entre proposta, implementação e trabalho futuro evita afirmar como concluído aquilo que ainda precisa ser desenvolvido ou validado.

**Palavras-chave:** ESP32-C3; sistemas embarcados; Snake; WebSocket; tempo real; C++.

## 1. Introdução e motivação

Sistemas embarcados interativos precisam coordenar entrada, processamento, comunicação e saída com recursos limitados. O Snake oferece um domínio conhecido e verificável para estudar esses problemas: as regras são pequenas, mas exigem temporização, leitura de controles, detecção de colisões, geração de comida, atualização visual e resposta previsível ao usuário.

O projeto usa um navegador como tela e controle, reduzindo a necessidade de display dedicado. O ESP32-C3 mantém a partida oficial, hospeda a interface por HTTP e sincroniza clientes por WebSocket. Essa organização permite exercitar programação C++, GPIO, Wi-Fi, protocolos, gerenciamento de memória e interfaces responsivas em uma demonstração acessível.

Os protótipos web e desktop permitem validar jogabilidade e apresentação sem depender continuamente do hardware. A arquitetura proposta amplia esse núcleo com sensores, atuadores, obstáculos e inteligência artificial.

## 2. Objetivos

### 2.1 Objetivo geral

Desenvolver um jogo Snake em C++ para uma plataforma embarcada, com controle híbrido, interface web responsiva, realimentação física e arquitetura previsível o suficiente para evoluir com sensores e um bot de busca de caminhos.

### 2.2 Objetivos específicos

1. Implementar movimento, crescimento, comida aleatória, pontuação, colisões, pausa e reinício.
2. Manter o estado oficial da partida no dispositivo embarcado.
3. Hospedar uma interface web utilizável em computador e celular.
4. Aceitar comandos de teclado, toque e botões físicos por uma abstração comum de entrada.
5. Medir e controlar a velocidade por potenciômetro.
6. Alternar o tema visual conforme a luminosidade medida por LDR.
7. Indicar estados por LED RGB e representar a pontuação com servo.
8. Adicionar dificuldades por armadilhas e obstáculos.
9. Criar um modo automático com BFS ou A* para buscar a comida sem colidir.
10. Separar processamento temporalmente crítico das tarefas de rede e interface.
11. Documentar requisitos, arquitetura, testes, riscos e processo de entrega.

## 3. Evolução da proposta

### 3.1 Arquitetura dos relatórios anteriores

Os relatórios anteriores propuseram uma Raspberry Pi 3B executando C++, com uma biblioteca gráfica leve como SFML, SDL2 ou ncurses. A escolha de C++ em lugar de Python foi associada à previsibilidade de execução, acesso direto aos periféricos e ausência de pausas de um coletor de lixo. A justificativa citou Tanenbaum e Bos (2016) para relacionar baixa latência e controle de interrupções a sistemas de tempo real.

Como a Raspberry Pi 3B não possui ADC interno, a proposta utilizava um MCP3008 via SPI para ler:

- canal 0: potenciômetro de ajuste da velocidade;
- canal 1: LDR para ativação do modo escuro.

O SPI foi escolhido por sua comunicação síncrona e baixa sobrecarga, conforme a fundamentação atribuída a Mazidi, Rolin e Mazidi (2013). Os botões seriam processados por detecção de borda com `libgpiod` ou `wiringPi`, evitando polling contínuo e reduzindo o tempo entre o evento físico e seu tratamento, conforme Barrett e Pack (2013).

### 3.2 Refinamento para o repositório atual

O repositório adotou o ESP32-C3 como plataforma principal. Essa mudança preserva C++ e controle de periféricos, mas altera decisões importantes:

| Aspecto | Proposta anterior | Refinamento para ESP32-C3 |
|---|---|---|
| Plataforma | Raspberry Pi 3B | ESP32-C3 |
| Execução | Linux e aplicação C++ | Arduino core/FreeRTOS e firmware C++ |
| Interface | SFML, SDL2 ou ncurses | Página Canvas hospedada pela placa |
| Conversão analógica | MCP3008 externo via SPI | ADC interno do ESP32-C3; MCP3008 apenas se medições exigirem ADC externo |
| Botões | Interrupções com biblioteca Linux | GPIO/`attachInterrupt`; implementação atual ainda usa polling com debounce |
| Comunicação | Não detalhada | HTTP porta 80 e WebSocket porta 81 |
| Concorrência | Processo/tarefas no Linux | Tarefas FreeRTOS e filas na arquitetura-alvo; laço cooperativo no código atual |
| Feedback | LED RGB e servo | LED simples atual; RGB e servo permanecem planejados |
| IA | BFS ou A* | Planejada e ainda não implementada |

O ADC interno torna desnecessário o MCP3008 no cenário básico, reduzindo componentes e conexões. Entretanto, os pinos ADC, faixa de tensão, atenuação e compatibilidade com Wi-Fi devem ser validados para a placa específica. Um ADC externo continua sendo alternativa se forem necessários mais canais, melhor linearidade ou isolamento das limitações do conversor interno.

### 3.3 Estado real da implementação

O firmware atual usa um único `loop()` cooperativo. Ele atende HTTP, processa WebSocket, lê quatro botões por polling, atualiza a partida, controla o LED e executa `delay(5)` para ceder CPU às tarefas internas do ESP32. Esse desenho é funcional para o protótipo, mas ainda não corresponde à separação por tarefas e interrupções prevista na arquitetura-alvo.

Também existem duas referências de software:

- `web/`: Snake autônomo no navegador, com Canvas, teclado, toque e recorde em `localStorage`;
- `desktop/`: Snake C++17 para terminal Windows, usado como protótipo das regras.

## 4. Escopo

### 4.1 Incluído na primeira linha de base

- firmware ESP32-C3 em C++/Arduino;
- Snake em tabuleiro 24 × 24;
- interface web embarcada;
- comandos por teclado, toque e quatro botões direcionais;
- HTTP, WebSocket e Access Point de contingência;
- LED simples de estado;
- protótipos web e desktop;
- documentação e preparação da Release `v0.1.0`.

### 4.2 Fora da linha de base atual

- potenciômetro e LDR;
- LED RGB e servo;
- botão físico dedicado de iniciar/reset;
- interrupções de hardware para os botões;
- armadilhas e obstáculos;
- bot BFS/A*;
- autenticação e TLS;
- partidas independentes por cliente;
- persistência do recorde no firmware.

### 4.3 Partes interessadas

- equipe responsável pelo desenvolvimento e manutenção;
- usuários que jogam pela rede local;
- docentes e avaliadores que reproduzem e inspecionam o projeto.

## 5. Especificação de requisitos

### 5.1 Requisitos recebidos dos relatórios anteriores

A tabela abaixo transcreve e normaliza a especificação fornecida pela equipe.

| ID | Tipo | Requisito | Descrição original | Teste original | Situação no código atual |
|---|---|---|---|---|---|
| RF1 | Funcional | Lógica do jogo | Snake em matriz 20 × 20, colisão e comida aleatória. | Simular 100 movimentos e verificar detecção de colisão. | Parcial: regras implementadas, mas o tabuleiro é 24 × 24. |
| RF2 | Funcional | Interface web | Jogo, botões direcionais e placar. | Teste visual. | Implementado. |
| RF3 | Funcional | Feedback físico | LED RGB por estado; servo como medidor de pontuação. | Verificar LED RGB por estado e servo como medidor. | Parcial: existe LED simples; RGB e servo não estão implementados. |
| RNF1 | Não funcional | Desempenho | Latência menor que 100 ms entre comando web e atualização do estado. | Medir 10 comandos; mediana menor que 100 ms. | Não comprovado; o passo atual varia de 100 a 150 ms. |
| RNF2 | Não funcional | Confiabilidade | Sistema reinicia corretamente ao pressionar botão físico. | Pressionar o botão 30 vezes; 100% de reinícios bem-sucedidos. | Não implementado: não existe botão físico dedicado de reset. |
| RNF3 | Não funcional | Usabilidade | Interface jogável em celular sem instrução extra. | Usuários jogam via celular sem instrução. | Interface responsiva implementada; teste com usuários pendente. |

### 5.2 Requisitos funcionais refinados

Prioridades: `M` obrigatório, `S` desejável e `C` evolução. O estado `Implementado` significa que há código correspondente, não que o teste de hardware já foi registrado.

| ID | Pri. | Requisito refinado | Critério de aceite | Estado |
|---|:---:|---|---|---|
| RF1 | M | Executar a lógica Snake em uma matriz configurável, usando 24 × 24 na linha de base. | Movimento, comida livre, crescimento e colisões funcionam por pelo menos 100 passos simulados. | Implementado; teste pendente |
| RF2 | M | Exibir tabuleiro, placar, recorde e controles em interface web responsiva. | Interface abre em desktop e celular e permite concluir uma partida. | Implementado; teste cruzado pendente |
| RF3 | S | Indicar estados com LED RGB e posicionar um servo segundo o placar. | Cores correspondem ao estado e o servo segue a escala definida. | Planejado; apenas LED simples existe |
| RF4 | M | Unificar teclado, toque e botões físicos em um `Input Manager`. | Todas as fontes geram os mesmos eventos de direção e ação. | Parcial |
| RF5 | M | Permitir iniciar, pausar, continuar e reiniciar. | Cada comando produz transição válida e estado sincronizado. | Web implementado; botão físico dedicado pendente |
| RF6 | S | Ajustar a velocidade com potenciômetro. | ADC de 0 a 4095 é mapeado para 50–500 ms, faixa proposta anteriormente, sem saltos instáveis. | Planejado |
| RF7 | S | Alternar automaticamente o modo escuro por LDR. | Tema muda ao cruzar limiar com histerese, sem oscilar próximo ao limite. | Planejado |
| RF8 | S | Adicionar armadilhas conforme a dificuldade. | Obstáculos não nascem sobre cobra/comida e colisão encerra a partida. | Planejado |
| RF9 | C | Oferecer bot BFS ou A*. | Bot alcança comida evitando parede, corpo e obstáculos quando existe caminho. | Planejado |
| RF10 | M | Servir a aplicação e sincronizar clientes em rede local. | `/` responde por HTTP e a porta 81 troca comandos e estados. | Implementado |
| RF11 | M | Conectar a Wi-Fi de 2,4 GHz ou criar Access Point de contingência. | Após 20 s sem conexão, AP e IP são informados na Serial. | Implementado |
| RF12 | M | Ressincronizar clientes novos ou reconectados. | Conexão ou comando `sync` recebe um estado completo válido. | Implementado |
| RF13 | S | Persistir recorde e parâmetros após reinicialização. | Valores permanecem após desligar e religar a placa. | Planejado |

### 5.3 Requisitos não funcionais refinados

| ID | Categoria | Requisito mensurável | Estado |
|---|---|---|---|
| RNF1 | Desempenho | Mediana da latência comando web–estado visível menor que 100 ms em 10 comandos, na rede de teste definida. | Pendente; arquitetura atual não garante |
| RNF2 | Confiabilidade | Botão físico de reset deve concluir 30 de 30 reinícios sem travamento. | Pendente de implementação |
| RNF3 | Usabilidade | Pelo menos 80% dos participantes devem iniciar e jogar em celular sem orientação verbal adicional. | Pendente de ensaio |
| RNF4 | Determinismo | A tarefa do jogo deve executar em período fixo, com jitter máximo definido após medição. | Planejado com FreeRTOS |
| RNF5 | Memória | Memória livre não deve apresentar queda contínua em sessão de 30 minutos. | Instrumentação existente; ensaio pendente |
| RNF6 | Recuperação | Cliente deve reconectar e receber estado completo após perda temporária da rede. | Implementado; ensaio pendente |
| RNF7 | Manutenibilidade | Jogo, entradas, sensores, rede e atuadores devem ser módulos separados. | Pendente; sketch atual é monolítico |
| RNF8 | Segurança | Credenciais reais não devem ser versionadas; acesso sem TLS deve ficar restrito a rede confiável. | Processo documentado; TLS não implementado |
| RNF9 | Portabilidade | Interface deve operar em navegador moderno com Canvas e WebSocket. | Implementado; matriz de navegadores pendente |

### 5.4 Regras do jogo

1. A cobra inicia com quatro segmentos no centro, movendo-se para a direita.
2. Apenas uma comida existe por vez e ela nunca ocupa a cobra ou um obstáculo.
3. Uma direção imediatamente oposta à atual é rejeitada.
4. Cada comida aumenta a cobra e o placar em uma unidade.
5. Colisão com parede, corpo ou armadilha encerra a partida.
6. Na linha de base, o intervalo começa em 150 ms, diminui 4 ms por ponto e não fica abaixo de 100 ms.
7. No modo automático, o bot deve obedecer às mesmas regras do usuário.
8. Todos os clientes atuais compartilham uma única partida autoritativa.

## 6. Arquitetura da solução

### 6.1 Princípios

- **Autoridade única:** somente o `Game Engine` altera o estado oficial.
- **Entrada orientada a eventos:** teclado, WebSocket, toque, bot e interrupções geram comandos no mesmo formato.
- **Separação temporal:** tarefas de rede e apresentação não podem bloquear o passo do jogo.
- **Comunicação por filas:** ISRs e tarefas produtoras não modificam diretamente o vetor da cobra.
- **Estado observável:** interface e atuadores recebem eventos depois de uma atualização confirmada.
- **Degradação segura:** falha de sensor ou cliente não deve interromper o núcleo da partida.

### 6.2 Diagrama de blocos da arquitetura-alvo

```mermaid
flowchart LR
    subgraph Entradas
        B[Botões físicos] -->|ISR/edge| QI[Fila de entradas]
        P[Potenciômetro] --> ADC[Gerenciador ADC]
        L[LDR] --> ADC
        AI[Bot BFS/A*] --> QI
    end

    U[Usuário] --> NAV[Navegador]
    NAV <-->|HTTP :80 / WebSocket :81| NET[Tarefa de rede]
    NET -->|comandos| QI

    QI --> IM[Input Manager]
    ADC -->|velocidade e luminosidade| CFG[Configuração da partida]
    IM --> GAME[Tarefa determinística do jogo]
    CFG --> GAME
    GAME <--> STATE[(Estado autoritativo)]
    STATE --> AI

    GAME --> QO[Fila de saídas]
    QO --> NET
    QO --> RGB[LED RGB/PWM]
    QO --> SERVO[Servo de pontuação]
    NET -->|estado e deltas| NAV
```

O diagrama refina o modelo anterior: o MCP3008 deixa de ser obrigatório porque o ESP32-C3 possui ADC, e as bibliotecas Linux de GPIO são substituídas pelas APIs Arduino/ESP-IDF. Se a equipe mantiver a Raspberry Pi em outra variante, o bloco ADC pode voltar a usar MCP3008/SPI sem alterar as interfaces lógicas dos sensores.

### 6.3 Arquitetura implementada atualmente

```mermaid
flowchart LR
    U[Usuário] -->|teclado ou D-pad| B[Navegador]
    B <-->|HTTP :80| H[WebServer]
    B <-->|WebSocket :81| W[WebSocketsServer]
    PB[Botões GPIO 2–5] -->|polling| LOOP[loop cooperativo]
    H --> LOOP
    W --> LOOP
    LOOP --> G[Lógica do jogo]
    G <--> S[(Estado global)]
    G --> W
    LOOP --> LED[LED simples GPIO 8]
```

Essa versão não separa tarefas críticas das tarefas de interface. O `delay(5)` reduz risco de esgotamento de recursos internos do Wi-Fi, mas o tempo de resposta ainda depende do atendimento sequencial do laço.

### 6.4 Componentes da arquitetura-alvo

| Componente | Responsabilidade | Estratégia proposta |
|---|---|---|
| `Input Manager` | Normalizar direção, início, pausa e reset. | Consumir fila; rejeitar reversão e aplicar debounce lógico. |
| ISR de GPIO | Capturar bordas dos botões com latência curta. | Apenas registrar timestamp/evento em fila; sem lógica pesada na ISR. |
| `Sensor Manager` | Amostrar potenciômetro e LDR. | ADC periódico, média/filtro e histerese do modo escuro. |
| `Game Engine` | Atualizar cobra, comida, colisões, armadilhas e placar. | Tarefa de prioridade definida com `vTaskDelayUntil`. |
| `Path Planner` | Calcular decisão do bot. | BFS como baseline; A* se o custo medido justificar. |
| `State Store` | Manter estado oficial e snapshot consistente. | Escrita exclusiva do jogo; leitura por snapshot/fila. |
| `Network Manager` | Servir página, receber comandos e publicar estado. | Tarefa separada; nunca bloquear a tarefa do jogo. |
| `Output Manager` | Atualizar LED RGB e servo. | PWM/LEDC, eventos de estado e limite de frequência do servo. |
| `Persistence` | Salvar recorde e parâmetros. | `Preferences`/NVS, com escrita apenas quando necessário. |

### 6.5 Máquina de estados

```mermaid
stateDiagram-v2
    [*] --> Inicializando
    Inicializando --> Menu: hardware e rede prontos
    Menu --> Jogando: iniciar/direção
    Jogando --> Pausado: pausar
    Pausado --> Jogando: continuar
    Jogando --> Boost: comida coletada
    Boost --> Jogando: tempo do efeito concluído
    Jogando --> GameOver: colisão
    Boost --> GameOver: colisão
    GameOver --> Reset: botão/comando reset
    Reset --> Menu: estado reconstruído
```

Mapeamento de feedback proposto:

| Estado | LED RGB proposto | Implementação atual |
|---|---|---|
| Menu/aguardando | Pisca lentamente | LED simples aceso |
| Jogando | Verde constante | LED simples apagado |
| Pausado | Amarelo intermitente | LED simples pisca a cada 500 ms |
| Boost | Azul temporário | Não implementado |
| Game Over | Vermelho | LED simples pisca rápido por 3 s |

### 6.6 Diagrama de sequência

```mermaid
sequenceDiagram
    actor Usuario
    participant Entrada as GPIO/WebSocket
    participant Fila as Fila de entradas
    participant Jogo as Game Engine
    participant Estado as Estado autoritativo
    participant Saida as Output Manager
    participant Web as Navegador

    Usuario->>Entrada: pressiona direção
    Entrada->>Fila: enfileira comando + timestamp
    Jogo->>Fila: consome no próximo tick
    Jogo->>Jogo: valida reversão
    Jogo->>Estado: calcula próximo estado
    alt colisão
        Jogo->>Estado: define Game Over
        Jogo->>Saida: LED vermelho
    else comida coletada
        Jogo->>Estado: cresce, pontua e gera comida
        Jogo->>Saida: boost azul + servo
    else movimento comum
        Jogo->>Estado: move cabeça e cauda
    end
    Jogo-->>Web: publica delta/estado
    Web->>Web: atualiza Canvas e placar
```

O timestamp do evento e o momento da renderização permitem medir RNF1 sem confundir latência de rede com o período do jogo.

### 6.7 Fluxograma da lógica

```mermaid
flowchart TD
    A[Inicializar GPIO, ADC, rede, filas e estado] --> B[Exibir menu]
    B --> C{Comando iniciar?}
    C -- não --> B
    C -- sim --> D[Iniciar tarefa periódica]
    D --> E[Ler fila e sensores]
    E --> F{Pausado ou reset?}
    F -- reset --> R[Limpar cobra, placar e obstáculos] --> B
    F -- pausado --> E
    F -- não --> G{Modo bot?}
    G -- sim --> H[Executar BFS/A*]
    G -- não --> I[Usar última direção válida]
    H --> J[Calcular próxima cabeça]
    I --> J
    J --> K{Colisão?}
    K -- sim --> L[Game Over e feedback vermelho]
    L --> M{Reset?}
    M -- não --> L
    M -- sim --> R
    K -- não --> N{Comeu?}
    N -- sim --> O[Crescer, pontuar e aplicar boost]
    N -- não --> P[Mover e remover cauda]
    O --> Q[Publicar estado e atualizar saídas]
    P --> Q
    Q --> E
```

### 6.8 Suporte da arquitetura aos requisitos anteriores

1. **Controle híbrido:** teclado/toque chegam pelo `Network Manager`; botões físicos chegam por ISR. Ambos produzem eventos para o `Input Manager` e atualizam a direção pendente somente no `Game Engine`.
2. **Iniciar/reset:** pinos dedicados enfileiram eventos `START` e `RESET`. O reset força a transição para `Reset`, limpa cobra, obstáculos e placar e retorna ao menu.
3. **Potenciômetro:** o `Sensor Manager` lê um canal ADC, filtra o valor e o mapeia para o período do jogo. No ADC de 12 bits do ESP32, a faixa nominal de software é 0–4095, diferente dos 0–1023 do MCP3008 de 10 bits.
4. **Modo escuro com LDR:** outro canal ADC mede luminosidade. Dois limiares implementam histerese para impedir troca rápida de tema perto do ponto de corte.
5. **Armadilhas:** o `Game Engine` mantém conjunto de células bloqueadas. Geração e colisão usam a mesma função de ocupação utilizada pela cobra e pela comida.
6. **LED de estado:** o `Output Manager` traduz transições em cor e padrão PWM, sem bloquear o jogo.
7. **Servo de pontuação:** o placar é mapeado para um intervalo angular limitado e atualizado em frequência controlada.
8. **Bot de IA:** o `Path Planner` recebe snapshot imutável, calcula o próximo passo e envia uma direção pela mesma fila das entradas humanas.

## 7. Detalhes da implementação atual

### 7.1 Estado e memória

O tabuleiro atual possui 576 células. A cobra é armazenada em vetor estático de `Point`, cada ponto com coordenadas `int8_t`. O maior frame completo usa um buffer estático de 1.162 bytes (`10 + 576 × 2`), evitando alocação repetida durante transmissões.

### 7.2 Rede

1. O ESP32 tenta conexão em modo estação por 20 segundos.
2. Se falhar, cria um Access Point.
3. A Serial informa SSID e IP.
4. O navegador carrega `/` pela porta 80.
5. O JavaScript abre `ws://<host>:81/`.
6. O servidor envia estado completo ao novo cliente.
7. Em desconexão, o cliente tenta reconectar após 2 segundos e pode solicitar `sync`.

### 7.3 Protocolo WebSocket

Comandos do navegador são textuais: `dir:up`, `dir:down`, `dir:left`, `dir:right`, `action:start`, `action:pause`, `action:restart` e `sync`.

| Tipo | Código | Conteúdo | Tamanho |
|---|---:|---|---:|
| Estado completo | `0x01` | flags, placar, recorde, comida, tamanho e segmentos | `10 + 2 × comprimento` bytes |
| Movimento | `0x02` | tipo e direção | 2 bytes |
| Alimentação | `0x03` | tipo, direção e nova comida | 4 bytes |
| Evento | `0x04` | tipo, evento e byte baixo do placar | 3 bytes |

O estado completo serve para conexão e recuperação; deltas reduzem tráfego nos passos comuns. O evento atual de fim usa apenas oito bits para a pontuação e deverá ser ampliado ou seguido de estado completo.

## 8. Instalação e uso

### 8.1 Firmware

Materiais e dependências:

- placa ESP32-C3 e cabo USB de dados;
- Arduino IDE e pacote de placas `esp32`;
- biblioteca **WebSockets**, do projeto `arduinoWebSockets`;
- navegador moderno;
- opcionalmente, quatro botões momentâneos.

Procedimento:

1. Abra `esp32/esp32.ino`.
2. Preencha `WIFI_SSID` e `WIFI_PASSWORD` apenas na cópia local.
3. Instale as dependências e selecione a placa correta.
4. Compile, envie e abra a Serial em `115200` baud.
5. Acesse o IP informado; se necessário, conecte ao AP criado pela placa.

Pinagem atual dos botões, ligados ao `GND` e configurados com `INPUT_PULLUP`:

| Direção | GPIO |
|---|---:|
| Cima | 2 |
| Baixo | 3 |
| Esquerda | 4 |
| Direita | 5 |

O LED atual usa GPIO 8 e é considerado ativo em nível baixo. O pinout deve ser conferido para cada variante da placa.

### 8.2 Protótipo web

Abra `web/index.html`. Controles: setas/WASD, `Espaço` ou `Enter`, `P`, `R`, D-pad e gesto de deslizar. Esse protótipo não se conecta ao ESP32.

### 8.3 Protótipo desktop

No Windows:

```powershell
g++ -std=c++17 -O2 -Wall -Wextra -pedantic desktop/src/main.cpp -o desktop/snake.exe
.\desktop\snake.exe
```

Controles: setas/WASD, `P` para pausar, `R` para reiniciar depois do fim e `Q`/`Esc` para sair.

## 9. Plano de testes

Estados: `Inspecionado` indica evidência no código; `Pendente` exige execução; `Aprovado/Reprovado` deve conter data, ambiente e responsável.

| ID | Requisito | Procedimento | Resultado esperado | Estado |
|---|---|---|---|---|
| CT01 | RF1 | Simular no mínimo 100 movimentos, incluindo parede, corpo e coleta. | Todas as posições e colisões são corretas. | Pendente |
| CT02 | RF2 | Jogar em navegador desktop e celular. | Tabuleiro, botões e placar permanecem utilizáveis. | Pendente |
| CT03 | RF3 | Percorrer menu, jogo, boost e fim; variar o placar. | LED RGB e servo seguem o mapeamento. | Bloqueado pela implementação |
| CT04 | RNF1 | Registrar 10 comandos com timestamp no envio e na renderização. | Mediana menor que 100 ms. | Pendente |
| CT05 | RNF2 | Pressionar reset físico 30 vezes. | 30 reinícios completos, sem travamento. | Bloqueado pela implementação |
| CT06 | RNF3 | Entregar o celular sem instruções a participantes definidos. | Pelo menos 80% iniciam e jogam. | Pendente |
| CT07 | RF4 | Testar teclado, toque e os quatro botões. | Fontes produzem direções equivalentes e não revertem a cobra. | Pendente |
| CT08 | RF6 | Percorrer todo o potenciômetro e medir o passo. | Velocidade varia na faixa definida, com estabilidade. | Bloqueado pela implementação |
| CT09 | RF7 | Variar a luz em torno dos limiares. | Tema muda com histerese e sem cintilação. | Bloqueado pela implementação |
| CT10 | RF8 | Colidir e desviar de armadilhas. | Colisão encerra; posições inválidas não são geradas. | Bloqueado pela implementação |
| CT11 | RF9 | Executar mapas com e sem caminho para a comida. | Bot evita colisões e trata ausência de caminho. | Bloqueado pela implementação |
| CT12 | RF10/RF12 | Conectar dois clientes, desconectar um e retornar. | Ambos sincronizam; reconectado recebe estado completo. | Pendente |
| CT13 | RF11 | Usar credencial inválida. | AP inicia após cerca de 20 s e permite acesso. | Pendente |
| CT14 | RNF5 | Jogar por 30 minutos e registrar heap a cada 30 s. | Sem reinício ou queda contínua da heap. | Pendente |
| CT15 | RNF4 | Medir período e jitter da tarefa do jogo sob tráfego. | Valores atendem ao limite definido após protótipo. | Bloqueado pela arquitetura atual |

Verificações estáticas:

```bash
node --check web/game.js
```

Em Windows, compilar o desktop com avisos habilitados. Na Arduino IDE, registrar versão do core, biblioteca WebSockets, modelo da placa, uso de memória e resultado da compilação.

Registro de execução:

| Data | Responsável | Hardware/software | Casos | Resultado | Evidência |
|---|---|---|---|---|---|
| AAAA-MM-DD | Nome | Placa, core, navegador e SO | CTxx | Aprovado/Reprovado | Link, captura ou log |

## 10. Riscos e limitações

| Risco/limitação | Impacto | Mitigação |
|---|---|---|
| HTTP/WebSocket sem TLS e autenticação | Cliente na rede pode controlar a partida. | Usar rede confiável; avaliar autenticação. |
| Credenciais no sketch | Publicação acidental e recompilação. | Manter placeholders; provisionamento/NVS futuro. |
| Laço cooperativo único | Rede pode aumentar latência e jitter. | Migrar para tarefas, filas e período fixo. |
| Processamento pesado do bot | Pode atrasar jogo e rede. | Snapshot, orçamento temporal e busca incremental. |
| ISR com lógica excessiva | Instabilidade e bloqueios. | ISR apenas enfileira eventos. |
| ADC ruidoso | Velocidade/tema oscilam. | Filtro, calibração e histerese. |
| Servo e Wi-Fi elevam picos de corrente | Reinícios e ruído elétrico. | Fonte adequada, desacoplamento e terra comum. |
| Uma partida global | Clientes interferem entre si. | Declarar comportamento ou criar sessões futuras. |
| Recorde volátil | Dado perdido ao reiniciar. | Persistir em NVS. |
| Sketch monolítico | Dificulta testes e evolução. | Modularizar por responsabilidade. |

## 11. Roadmap

### Marco 1 — Entrega documental

- [x] repositório público organizado por plataforma;
- [x] relatório Markdown único;
- [x] requisitos anteriores transcritos e refinados;
- [x] arquitetura anterior reconciliada com ESP32-C3;
- [x] licença GNU GPL v3;
- [ ] preencher identificação acadêmica;
- [ ] executar testes mínimos no hardware;
- [ ] publicar Release `v0.1.0`;
- [ ] gerar, revisar e enviar o PDF no Moodle.

### Marco 2 — Requisitos físicos

- modularizar firmware;
- criar `Input Manager` e botão físico de reset;
- substituir polling direcional por interrupções e fila;
- integrar potenciômetro e LDR pelo ADC;
- integrar LED RGB e servo com alimentação adequada;
- validar RNF1, RNF2 e RNF3.

### Marco 3 — Determinismo e dificuldade

- criar tarefa periódica do jogo e separar rede/saídas;
- medir latência, jitter, heap e reconexão;
- implementar armadilhas e níveis;
- persistir configurações e recorde em NVS;
- automatizar testes das regras e do protocolo.

### Marco 4 — Inteligência artificial

- implementar BFS como referência;
- comparar BFS e A* em tempo, memória e taxa de sucesso;
- executar busca em snapshot sem bloquear o jogo;
- definir comportamento seguro quando não houver caminho.

## 12. Entrega da Semana 1

### 12.1 Repositório e Release

O remoto configurado é <https://github.com/UserVesper/Snake-Game-esp32>. Antes da entrega, verificar em janela anônima se o repositório continua público e se não há credenciais reais.

Após testes e commit final:

```bash
git tag -a v0.1.0 -m "Primeira entrega do Snake Game para ESP32-C3"
git push origin v0.1.0
```

No GitHub, criar a Release a partir dessa tag e usar como descrição um resumo, funcionalidades, instalação e limitações extraídos deste relatório.

### 12.2 Geração do PDF

```bash
pandoc docs/relatorio.md \
  --from=gfm \
  --toc \
  --number-sections \
  -V lang=pt-BR \
  -V geometry:margin=2.5cm \
  -o snake-game-esp32-semana-1.pdf
```

Diagramas Mermaid precisam ser renderizados por filtro compatível ou exportados para imagens antes do PDF final. Conferir identificação, tabelas, figuras, resultados reais de testes e ausência de campos `[preencher]`.

### 12.3 Checklist final

- [ ] identificação acadêmica preenchida;
- [ ] código e relatório enviados para `main`;
- [ ] repositório público e sem segredos;
- [ ] testes executados e evidências registradas;
- [ ] Release `v0.1.0` publicada no commit correto;
- [ ] PDF gerado e revisado em outro dispositivo;
- [ ] PDF enviado no Moodle e confirmação arquivada.

## 13. Conclusão

O projeto já demonstra integração entre jogo, firmware, rede e interface web, mas a implementação não deve ser confundida com toda a arquitetura prevista nos relatórios anteriores. A migração de Raspberry Pi 3B para ESP32-C3 mantém a escolha de C++ e simplifica a aquisição analógica, ao mesmo tempo que exige um desenho cuidadoso de concorrência em um microcontrolador com recursos mais restritos. A arquitetura-alvo com filas, tarefa periódica do jogo, gerenciadores de entrada, sensores e saídas oferece uma evolução coerente para incorporar os requisitos físicos e o bot sem comprometer reatividade e previsibilidade.

## Referências

BARRETT; PACK. Referência de sistemas embarcados e interfaces de hardware citada nos relatórios anteriores, 2013. **Dados bibliográficos completos devem ser conferidos pela equipe na fonte original antes da entrega.**

MAZIDI; ROLIN; MAZIDI. Referência de microcontroladores e comunicação SPI citada nos relatórios anteriores, 2013. **Dados bibliográficos completos devem ser conferidos pela equipe na fonte original antes da entrega.**

TANENBAUM, Andrew S.; BOS, Herbert. Referência de sistemas operacionais citada nos relatórios anteriores, 2016. **Edição e dados bibliográficos completos devem ser conferidos pela equipe na fonte original antes da entrega.**

SNAKE GAME ESP32. Código-fonte do projeto. Disponível em: <https://github.com/UserVesper/Snake-Game-esp32>. Acesso em: `[preencher]`.
