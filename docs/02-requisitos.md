# Especificação de requisitos

## Convenções

- `RF`: requisito funcional.
- `RNF`: requisito não funcional.
- Prioridade `M`: obrigatório para o protótipo; `S`: desejável; `C`: evolução possível.
- Estado `Implementado` significa que existe código correspondente no repositório. Não substitui a validação em hardware descrita no plano de testes.

## Requisitos funcionais

| ID | Prioridade | Requisito | Critério de aceite resumido | Estado |
|---|:---:|---|---|---|
| RF-01 | M | Manter uma partida em um tabuleiro de `24 × 24` células no firmware. | O estado contém cobra, comida, direção, pontuação e situação da partida. | Implementado |
| RF-02 | M | Movimentar a cobra nas quatro direções e impedir reversão direta. | Um comando oposto à direção corrente é ignorado. | Implementado |
| RF-03 | M | Atualizar a partida automaticamente em intervalos regulares. | A cobra avança enquanto a partida está ativa e não pausada. | Implementado |
| RF-04 | M | Posicionar a comida aleatoriamente apenas em uma célula livre. | A nova comida nunca ocupa um segmento da cobra. | Implementado |
| RF-05 | M | Fazer a cobra crescer e incrementar a pontuação ao comer. | A cauda não é removida e a pontuação aumenta em um. | Implementado |
| RF-06 | M | Encerrar a partida ao atingir parede ou o próprio corpo. | O movimento para e a interface recebe o evento de fim. | Implementado |
| RF-07 | M | Permitir iniciar, pausar/continuar e reiniciar a partida. | Comandos alteram o estado conforme a ação solicitada. | Implementado |
| RF-08 | S | Aumentar gradualmente a velocidade, respeitando um limite. | O passo parte de 150 ms e não fica abaixo de 100 ms no firmware. | Implementado |
| RF-09 | M | Servir a interface web diretamente pelo ESP32. | Uma requisição HTTP a `/` retorna a aplicação do jogo. | Implementado |
| RF-10 | M | Receber comandos e publicar atualizações em tempo real por WebSocket. | A porta 81 aceita comandos textuais e transmite frames binários. | Implementado |
| RF-11 | M | Aceitar controles web por teclado e direcional de toque. | Setas/WASD e o D-pad enviam direções; teclado/botões enviam ações. | Implementado |
| RF-12 | S | Aceitar quatro botões físicos opcionais. | GPIOs 2, 3, 4 e 5 com `INPUT_PULLUP` comandam as direções. | Implementado |
| RF-13 | M | Conectar como estação ou criar um Access Point após timeout. | Após 20 s sem conexão, a placa oferece uma rede própria. | Implementado |
| RF-14 | S | Indicar estados pelo LED integrado. | Pronto, jogando, pausado e fim de jogo têm padrões distintos. | Implementado |
| RF-15 | M | Sincronizar completamente um cliente novo ou defasado. | Ao conectar ou enviar `sync`, o cliente recebe um estado completo. | Implementado |
| RF-16 | S | Manter o maior placar da sessão do firmware. | O recorde é atualizado ao final da partida e permanece até reiniciar a placa. | Implementado |
| RF-17 | C | Persistir configurações e recorde após desligamento. | Dados continuam disponíveis após reinicialização. | Planejado |
| RF-18 | C | Separar partidas ou permissões entre clientes. | Um cliente não interfere indevidamente em outra partida. | Fora do protótipo atual |

## Requisitos não funcionais

| ID | Categoria | Requisito verificável | Estado/evidência atual |
|---|---|---|---|
| RNF-01 | Desempenho | O intervalo da lógica do firmware deve permanecer entre 100 e 150 ms, conforme a pontuação. | Implementado em `currentStepMs()`. |
| RNF-02 | Eficiência | Movimentos comuns devem usar mensagens pequenas e evitar o envio contínuo do estado completo. | Deltas de 2 ou 4 bytes; estado completo sob demanda. |
| RNF-03 | Memória | O estado completo deve usar buffer estático, evitando alocação repetida no envio. | Buffer máximo de 1.162 bytes definido no firmware. |
| RNF-04 | Confiabilidade | O loop deve ceder tempo às tarefas internas do ESP32 e permitir observar a heap. | `delay(5)` e log de heap a cada 30 s. |
| RNF-05 | Recuperação | O cliente deve tentar reconectar após perda do WebSocket e solicitar sincronização ao voltar à aba. | Reconexão em 2 s e comando `sync`. |
| RNF-06 | Usabilidade | A interface deve adaptar controles e layout a mouse/teclado e toque. | CSS responsivo e D-pad condicionado ao tipo de ponteiro. |
| RNF-07 | Portabilidade do cliente | A interface deve funcionar em navegador moderno com Canvas, WebSocket e JavaScript habilitados. | Implementado; requer teste cruzado. |
| RNF-08 | Manutenibilidade | Constantes de pinos, rede, tabuleiro e temporização devem estar identificadas no código. | Constantes centralizadas no início do sketch. |
| RNF-09 | Reprodutibilidade | Instalação, dependências, pinagem e controles devem estar documentados. | Coberto em `docs/04-instalacao-e-uso.md`. |
| RNF-10 | Segurança | A implantação deve ser limitada a rede confiável enquanto não houver TLS e autenticação. | Restrição documentada; proteção adicional planejada. |

## Regras de negócio

1. A cobra começa com quatro segmentos no centro, movendo-se para a direita.
2. Apenas uma comida existe por vez.
3. Uma direção imediatamente oposta à direção corrente não é aceita.
4. Ocupar a posição da cauda é permitido quando a cauda sairá naquele mesmo passo; ao comer, toda a cobra participa da colisão.
5. Cada comida vale um ponto e reduz o intervalo do passo em 4 ms no firmware, até o mínimo de 100 ms.
6. O tabuleiro cheio encerra a partida por não haver célula livre para nova comida.
7. No firmware, todos os clientes conectados compartilham o mesmo estado e recebem os mesmos eventos.

## Interfaces externas

### Entradas

- navegador: comandos WebSocket `dir:up`, `dir:down`, `dir:left`, `dir:right`, `action:start`, `action:pause`, `action:restart` e `sync`;
- teclado: setas ou `WASD`, `Espaço`, `P` e `R`;
- toque/mouse: botões de ação e direcional;
- hardware: botões ativos em nível baixo nos GPIOs 2, 3, 4 e 5.

### Saídas

- HTTP porta 80: interface em `/` e plano de fundo opcional em `/bg`;
- WebSocket porta 81: estado, deltas e eventos em frames binários;
- Serial a 115200 baud: diagnóstico, endereço de acesso e heap;
- LED no GPIO 8, ativo em nível baixo no hardware considerado pelo código.

## Matriz de rastreabilidade

| Elemento | Implementação principal | Validação |
|---|---|---|
| RF-01 a RF-08, RF-16 | `esp32/esp32.ino`, seção “Lógica do jogo” | CT-01 a CT-08 |
| RF-09 e RF-13 | `esp32/esp32.ino`, handlers HTTP e Wi-Fi | CT-09 e CT-10 |
| RF-10 e RF-15 | `esp32/esp32.ino`, protocolo e handler WebSocket | CT-11 a CT-13 |
| RF-11 | página `HTML_PAGE` embutida no sketch | CT-14 e CT-15 |
| RF-12 | `readPhysicalButtons()` | CT-16 |
| RF-14 | `setLedPattern()` e `updateLed()` | CT-17 |
| RNF-01 a RNF-05 | temporização, buffers, deltas e loop do sketch | CT-18 a CT-20 |
| RNF-06 e RNF-07 | HTML/CSS/JS embutidos | CT-14 e CT-15 |

Os identificadores `CT` remetem a [Testes e validação](05-testes-e-validacao.md).

