# Relatório da Semana 1 — Snake Game para ESP32-C3

## Resumo

Este relatório apresenta a motivação, os requisitos e a arquitetura do Snake Game embarcado, refinando as decisões registradas em relatórios anteriores. A proposta inicial considerava uma Raspberry Pi 3B, aplicação C++, sensores analógicos conectados por MCP3008, botões tratados por interrupção, feedback com LED RGB e servo e um bot baseado em BFS ou A*. A implementação atual migrou o alvo para ESP32-C3 e entrega o núcleo jogável, servidor HTTP, WebSocket, interface web, controles remotos e botões direcionais. Para as próximas semanas, está planejada uma arquitetura híbrida: os controles direcionais principais — tanto na configuração com quatro botões quanto na alternativa com um joystick — serão prototipados em uma Raspberry Pi 3B com aproveitamento da estrutura do kit Freenove para Raspberry Pi. O ESP32-C3 continuará responsável pela lógica e pelo estado oficial do jogo, além de receber e executar eventuais controles de estado ligados a ele, como o reset. Os demais recursos permanecem como evolução arquitetural. A distinção explícita entre proposta, implementação e trabalho futuro evita afirmar como concluído aquilo que ainda precisa ser desenvolvido ou validado.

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
12. Integrar, nas próximas semanas, uma Raspberry Pi 3B como unidade de aquisição dos comandos direcionais, avaliando quatro botões e um joystick do kit Freenove, sem transferir para ela a lógica nem o estado oficial mantidos pelo ESP32-C3.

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

### 3.3 Arquitetura híbrida planejada para as próximas semanas

A próxima etapa prevê reintroduzir a Raspberry Pi 3B com uma função delimitada: adquirir os comandos direcionais do jogador. Serão prototipadas duas opções de controle principal, aproveitando a estrutura e os componentes do kit Freenove para Raspberry Pi:

- quatro botões digitais, um para cada direção;
- um joystick, convertido em comandos discretos de cima, baixo, esquerda e direita.

Em ambas as opções, a Raspberry Pi deverá normalizar a entrada e encaminhar apenas o comando direcional ao ESP32-C3 por uma interface entre as placas que ainda será definida e validada. Isso não representa a migração do jogo de volta para a Raspberry Pi: o `Game Engine`, as regras, as colisões, a pontuação e o estado autoritativo continuarão designados e executados no ESP32-C3. Eventuais botões que alterem o estado da partida, como reset e, se adicionados, iniciar ou pausar, também permanecerão associados ao ESP32-C3. Essa separação permite experimentar as duas formas de controle do kit Freenove sem criar duas autoridades sobre a partida.

### 3.4 Estado real da implementação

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
- bot BFS/A*;
- documentação e preparação da Release `v0.1.0`.

### 4.2 Fora da linha de base atual

- potenciômetro e LDR;
- LED RGB e servo;
- botão físico dedicado de iniciar/reset;
- interrupções de hardware para os botões;
- armadilhas e obstáculos;
- autenticação e TLS;
- partidas independentes por cliente;
- persistência do recorde no firmware.
- integração híbrida entre Raspberry Pi 3B e ESP32-C3;
- controles direcionais por quatro botões ou por joystick conectados à Raspberry Pi 3B.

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
| RF9 | C | Oferecer bot BFS ou A*. | Bot alcança comida evitando parede, corpo e obstáculos quando existe caminho. | Implementado |
| RF10 | M | Servir a aplicação e sincronizar clientes em rede local. | `/` responde por HTTP e a porta 81 troca comandos e estados. | Implementado |
| RF11 | M | Conectar a Wi-Fi de 2,4 GHz ou criar Access Point de contingência. | Após 20 s sem conexão, AP e IP são informados na Serial. | Implementado |
| RF12 | M | Ressincronizar clientes novos ou reconectados. | Conexão ou comando `sync` recebe um estado completo válido. | Implementado |
| RF13 | S | Persistir recorde e parâmetros após reinicialização. | Valores permanecem após desligar e religar a placa. | Planejado |
| RF14 | S | Receber no ESP32-C3 os comandos direcionais adquiridos por uma Raspberry Pi 3B. | As configurações com quatro botões e com um joystick do kit Freenove produzem os mesmos eventos direcionais; o ESP32-C3 permanece como autoridade da partida e executa localmente controles de estado, como reset. | Planejado para as próximas semanas |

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
    subgraph RPI[Raspberry Pi 3B — controles Freenove]
        B[Quatro botões direcionais] --> RC[Controlador direcional]
        J[Joystick] --> RC
    end

    subgraph ESP[ESP32-C3 — lógica e estado autoritativo]
        BS[Botões de estado<br/>ex.: reset] -->|ISR/edge| QI[Fila de entradas]
        P[Potenciômetro] --> ADC[Gerenciador ADC]
        L[LDR] --> ADC
        AI[Bot BFS/A*] --> QI

        NET[Tarefa de rede] -->|comandos| QI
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
    end

    U[Usuário] --> B
    U --> J
    U --> NAV[Navegador]
    RC -->|comando direcional<br/>enlace a definir| QI
    NAV <-->|HTTP :80 / WebSocket :81| NET
    NET -->|estado e deltas| NAV
```

O diagrama incorpora o plano das próximas semanas sem alterar a autoridade do sistema: a Raspberry Pi 3B concentra somente a leitura dos controles direcionais do kit Freenove, enquanto o ESP32-C3 processa esses comandos, executa a lógica e mantém o estado oficial. Botões de estado, como reset, continuam no domínio do ESP32-C3. O MCP3008 deixa de ser obrigatório para os sensores que permanecerem no ESP32-C3 porque a placa possui ADC interno; a tecnologia do enlace entre as duas placas ainda deverá ser escolhida a partir de testes de latência, confiabilidade e complexidade de integração.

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
| `Directional Controller` (Raspberry Pi 3B) | Ler quatro botões direcionais ou um joystick do kit Freenove e produzir comandos equivalentes. | Prototipar as duas configurações, aplicar debounce/limiares e transmitir somente eventos de direção ao ESP32-C3. |
| `Input Manager` (ESP32-C3) | Normalizar direções vindas da Raspberry Pi, do navegador e do bot, além de início, pausa e reset locais. | Consumir fila; rejeitar reversão e preservar o ESP32-C3 como único consumidor capaz de alterar o estado do jogo. |
| ISR de GPIO (ESP32-C3) | Capturar bordas de botões de estado, como reset, com latência curta. | Apenas registrar timestamp/evento em fila; sem lógica pesada na ISR. |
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

1. **Controle híbrido:** teclado/toque chegam pelo `Network Manager`; no planejamento das próximas semanas, os quatro botões direcionais ou o joystick chegam primeiro à Raspberry Pi 3B, que encaminha eventos de direção ao `Input Manager` do ESP32-C3. A direção pendente somente é efetivada pelo `Game Engine` no ESP32-C3.
2. **Iniciar/reset:** pinos dedicados no ESP32-C3 enfileiram eventos `START` e `RESET`. O reset força a transição para `Reset`, limpa cobra, obstáculos e placar e retorna ao menu; essa responsabilidade não é transferida para a Raspberry Pi.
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

Essa pinagem descreve apenas a implementação atual. Na etapa híbrida planejada para as próximas semanas, os GPIOs direcionais deixarão de ser a interface principal do ESP32-C3: os quatro botões ou, alternativamente, o joystick serão montados na Raspberry Pi 3B com a estrutura do kit Freenove. O ESP32-C3 continuará executando o jogo e receberá diretamente os botões de estado que vierem a ser instalados, como reset.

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
| CT16 | RF14 | Jogar separadamente com quatro botões e com um joystick ligados à Raspberry Pi 3B, incluindo comandos rápidos e direções opostas. | As duas configurações geram eventos equivalentes no ESP32-C3, sem dupla movimentação nem mudança da autoridade do jogo. | Planejado para as próximas semanas |
| CT17 | RF5/RF14 | Acionar no ESP32-C3 o botão de estado definido para reset durante a integração com a Raspberry Pi. | O ESP32-C3 reinicia o estado oficial corretamente, independentemente do controle direcional usado na Raspberry Pi. | Bloqueado pela implementação |

Verificações estáticas:

```bash
node --check web/game.js
```

Em Windows, compilar o desktop com avisos habilitados. Na Arduino IDE, registrar versão do core, biblioteca WebSockets, modelo da placa, uso de memória e resultado da compilação.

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
| Falha ou atraso no enlace Raspberry Pi–ESP32 | Comandos direcionais podem chegar tarde, duplicados ou fora de ordem. | Definir protocolo simples com identificação de comando, timeout e medições de latência nas duas configurações do controle. |
| Responsabilidades ambíguas entre as placas | Duas autoridades poderiam produzir transições inconsistentes. | Limitar a Raspberry Pi à aquisição direcional e manter lógica, estado oficial e botões de estado no ESP32-C3. |

## 11. Conclusão

O projeto já demonstra integração entre jogo, firmware, rede e interface web, mas a implementação não deve ser confundida com toda a arquitetura prevista nos relatórios anteriores. A linha de base migrou a execução da Raspberry Pi 3B para o ESP32-C3, preservando C++ e simplificando a aquisição analógica. Para as próximas semanas, a Raspberry Pi 3B volta ao desenho em um papel complementar e delimitado: hospedar os controles direcionais por quatro botões ou por um joystick, aproveitando o kit Freenove, e encaminhar esses comandos ao ESP32-C3. A lógica, o estado autoritativo e eventuais botões de estado, como reset, permanecem designados e executados no ESP32-C3. Essa arquitetura híbrida, combinada a filas, tarefa periódica do jogo e gerenciadores de entrada, sensores e saídas, oferece uma evolução coerente sem criar duas autoridades nem comprometer reatividade e previsibilidade.

# Relatório da Semana 2 — Evolução do Snake Game para ESP32-C3

## 1. Resumo da semana

Na Semana 2, o trabalho concentrou-se na reorganização do firmware, na redução do custo de processamento e memória, na correção do comportamento da inteligência artificial, na persistência do recorde e no aprimoramento da interface web. Também foram criados os arquivos necessários para integrar uma Raspberry Pi 3B como controle físico. Embora o software dessa integração esteja presente no repositório, os testes realizados ainda não resultaram em uma comunicação funcional entre as placas.

## 2. Reformulação da arquitetura e modularização

O arquivo monolítico `esp32.ino`, que possuía aproximadamente 1.943 linhas, foi reduzido a um ponto de entrada responsável essencialmente por `setup()` e `loop()`. As demais responsabilidades foram distribuídas entre sete módulos especializados:

| Arquivo ou módulo | Responsabilidade |
|---|---|
| `esp32.ino` | Inicialização da placa e laço principal de execução. |
| `config.h` | Parâmetros globais, enums, macros e vetores de direção `DX` e `DY`. |
| `game_logic.h/.cpp` | Laço do jogo, colisões, geração da comida, pontuação e modo reverso. |
| `ai_bot.h/.cpp` | Algoritmos A*, BFS, Ciclo Hamiltoniano e Flood Fill usados pelo robô jogador. |
| `network_manager.h/.cpp` | Servidor HTTP, WebSocket e Access Point Wi-Fi. |
| `led_control.h/.cpp` | Padrões de iluminação do LED integrado à placa. |
| `buttons.h/.cpp` | Debounce e tratamento dos botões físicos. |
| `web_page.h` | Interface web completa armazenada e servida por `PROGMEM`. |

Essa divisão reduz o acoplamento do sketch principal e organiza o código por responsabilidade, facilitando manutenção, diagnóstico e evolução dos componentes.

## 3. Otimizações de desempenho e memória

### 3.1 Grid de ocupação com acesso O(1)

Foi adicionado o buffer `s_occupiedGrid[24][24]`, com 576 posições, para representar diretamente as células ocupadas pela cobra. Com isso, `cellHasSnake()` deixou de percorrer linearmente todos os segmentos e passou a consultar a ocupação em tempo constante, O(1).

O grid é reconstruído antes da decisão da IA, após cada atualização da cobra e depois da inversão do corpo no modo reverso, mantendo a estrutura auxiliar sincronizada com o estado oficial do jogo.

### 3.2 Geração otimizada da comida

A função `spawnFood()` passou a percorrer o tabuleiro uma única vez, coletando as posições livres em um buffer e escolhendo uma delas aleatoriamente. A complexidade foi reduzida para O(`BOARD_SIZE²`), eliminando, no pior caso registrado, aproximadamente 330 mil comparações por fruta.

### 3.3 Serialização e limpeza do código

A criação do pacote binário de estado completo foi centralizada na função auxiliar `buildFullStatePacket()`, em `network_manager.cpp`. Assim, o envio por broadcast e o envio direcionado a um cliente utilizam a mesma rotina de serialização.

O código morto relacionado aos deltas binários `MSG_DELTA_MOVE` e `MSG_DELTA_EAT` foi removido. Logs seriais e métricas de heap também passaram a ser controlados pela diretiva `#if DEBUG`, permitindo excluí-los da compilação de produção.

## 4. Correções e ajustes da inteligência artificial

Foi corrigido um comportamento em que o bot podia se destruir nos cantos do tabuleiro por volta de 22 pontos. Entre a estratégia de atalhos e o Flood Fill de emergência, foi adicionado um fallback que obriga a IA a seguir exatamente o próximo passo do Ciclo Hamiltoniano quando esse movimento for válido. Isso evita que o encerramento de uma janela de atalho leve diretamente a uma escolha insegura do Flood Fill.

Também foram realizados os seguintes ajustes:

- reconstrução do grid de ocupação antes de cada decisão da IA;
- nova sincronização do grid depois da inversão da cobra no modo reverso;
- inicialização correta de `s_aiStartMs` antes de executar a IA, garantindo a medição adequada de seu orçamento de tempo.

## 5. Persistência do recorde em NVS

A biblioteca `<Preferences.h>` foi integrada ao firmware para armazenar `bestScore` na memória flash não volátil do ESP32-C3. O valor é carregado ao reiniciar o estado do jogo e atualizado quando a partida termina com um novo recorde. Dessa forma, a maior pontuação deixa de ser limitada à sessão atual e permanece disponível após desligar ou reiniciar a placa.

## 6. Melhorias da interface web

A interface embarcada recebeu três aprimoramentos principais:

1. **Controle por swipe:** gestos de deslizar diretamente sobre o Canvas são convertidos em comandos direcionais, melhorando o uso em dispositivos móveis.
2. **Indicador de WebSocket:** um ponto no cabeçalho informa visualmente se o navegador está conectado ou desconectado do ESP32-C3.
3. **Efeito ao pontuar:** a coleta da comida dispara uma animação de anel brilhante e expansivo ao redor da maçã.

## 7. Plano de fundo embarcado

Foi incluído suporte a uma imagem ou GIF de fundo sem ocupar a SRAM com o arquivo completo:

- `background.h` armazena o conteúdo convertido para Base64 na memória flash por meio de `PROGMEM`;
- a macro `ENABLE_BACKGROUND_IMAGE`, em `config.h`, permite excluir o recurso em compilações de teste e reduzir o tempo de compilação;
- a rota HTTP `/bg` entrega o conteúdo Base64 ao navegador;
- o JavaScript de `web_page.h` detecta GIF, PNG ou JPEG, monta o Data URI correspondente e aplica a imagem ao contêiner do tabuleiro com posicionamento central e preenchimento proporcional;
- nas telas inicial e de pausa, o Canvas se torna transparente para permitir a visualização do plano de fundo.

## 8. Arquivos para integração com Raspberry Pi 3B

### 8.1 `rpi_controller.py`

O script principal criado para a Raspberry Pi contempla:

- leitura dos eixos X e Y do joystick pelo conversor ADC I2C ADS7830, nos canais CH0 e CH1;
- aplicação de zona morta e histerese para converter os valores analógicos em comandos de cima, baixo, esquerda e direita;
- botão Start no GPIO 16;
- botão Pause no GPIO 21;
- botão Restart no GPIO 26;
- botão Speed no GPIO 20, alternando entre as velocidades Lento, Normal, Rápido e Turbo;
- conexão com `ws://192.168.4.1:81/` e envio dos comandos pelo mesmo protocolo textual utilizado pelo navegador;
- tentativas automáticas de reconexão ao Wi-Fi do ESP32-C3 e ao WebSocket após perda de sinal.

### 8.2 `setup_wifi.sh`

O script de instalação foi preparado para:

- configurar no NetworkManager as credenciais do Access Point `Snake_ESP32_C3`;
- habilitar a interface I2C por meio de `raspi-config`;
- instalar as dependências Python necessárias ao controlador.

### 8.3 Estado da integração

Apesar da criação dos scripts e da definição das conexões, a integração com a Raspberry Pi ainda não funcionou durante a Semana 2. Portanto, essa parte deve ser considerada implementada apenas em software e pendente de diagnóstico, teste em hardware e validação da comunicação ponta a ponta. Não há evidência suficiente para marcar o requisito RF14 ou os casos de teste CT16 e CT17 da Semana 1 como concluídos.

## 9. Conclusão da Semana 2

A segunda semana transformou o protótipo monolítico em uma base de código modular, reduziu operações custosas no tabuleiro, consolidou o protocolo de estado completo, tornou o recorde persistente e ampliou a experiência da interface web. As correções da IA aumentaram a segurança de navegação, especialmente nos cantos, enquanto o suporte a imagem de fundo passou a aproveitar a memória flash do microcontrolador.

A integração com a Raspberry Pi avançou na preparação do software, da pinagem e da instalação automática, mas permanece incompleta por não ter funcionado nos testes realizados. A próxima etapa deve priorizar o diagnóstico do Wi-Fi, do I2C/ADS7830 e do WebSocket, seguido por testes separados de cada fonte de entrada antes da validação integrada.
