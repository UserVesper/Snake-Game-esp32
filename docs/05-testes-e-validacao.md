# Testes e validação

## Estratégia

A validação combina inspeção estática, testes rápidos dos protótipos e testes manuais no ESP32-C3. Como uma execução no navegador não prova o comportamento do firmware, os resultados devem registrar separadamente ambiente, versão da placa, versão das dependências e evidência observada.

Estados usados neste documento:

- `Inspecionado`: existe evidência direta no código, mas não houve execução de hardware registrada.
- `Pendente`: requer execução e evidência da equipe.
- `Aprovado` ou `Reprovado`: deve ser atribuído após o teste, com data e responsável.

## Verificações estáticas

| Verificação | Comando/procedimento | Resultado esperado |
|---|---|---|
| Sintaxe do JavaScript autônomo | `node --check web/game.js` | Código de saída zero, sem mensagens de erro |
| Configuração CMake | `cmake -S desktop -B <diretório-build>` em Windows | Configuração concluída |
| Avisos do desktop | Compilar com `-Wall -Wextra -pedantic` em Windows | Sem erros; avisos justificados |
| Firmware | `Verify/Compile` na Arduino IDE para a placa selecionada | Compilação e uso de memória reportados sem erro |
| Links Markdown | Abrir o README no GitHub e percorrer os links relativos | Todos os documentos abrem |
| Segredos | Buscar SSIDs/senhas reais antes do push | Apenas placeholders ou credenciais de demonstração autorizadas |

## Casos de teste funcionais

| ID | Requisito | Procedimento | Resultado esperado | Estado inicial |
|---|---|---|---|---|
| CT-01 | RF-01 | Reiniciar a placa e abrir a interface. | Tabuleiro 24 × 24, cobra com 4 segmentos e placar zero. | Inspecionado |
| CT-02 | RF-02 | Durante movimento à direita, enviar esquerda; depois enviar cima. | Esquerda é ignorada e cima é aceita. | Inspecionado |
| CT-03 | RF-03 | Iniciar e não fornecer novas entradas. | Cobra continua avançando no intervalo atual. | Inspecionado |
| CT-04 | RF-04 | Jogar por várias comidas e observar os novos locais. | Nenhuma comida aparece sobre a cobra. | Inspecionado |
| CT-05 | RF-05 | Alcançar uma comida. | Cobra ganha um segmento e placar aumenta em um. | Inspecionado |
| CT-06 | RF-06 | Colidir com parede e, em nova partida, com o corpo. | Ambas encerram o jogo e mostram o placar final. | Inspecionado |
| CT-07 | RF-07 | Iniciar, pausar, continuar e reiniciar. | Movimento e interface refletem cada estado. | Inspecionado |
| CT-08 | RF-08 | Aumentar o placar e medir intervalos. | Intervalo reduz 4 ms por ponto e para em 100 ms. | Inspecionado |
| CT-09 | RF-09 | Acessar `/` pelo IP da placa. | Resposta HTTP exibe a interface completa. | Pendente |
| CT-10 | RF-13 | Configurar credencial inválida e reiniciar. | Após aproximadamente 20 s, AP é criado e IP é informado. | Pendente |
| CT-11 | RF-10 | Conectar dois navegadores e jogar. | Ambos recebem os mesmos movimentos e eventos. | Pendente |
| CT-12 | RF-15 | Abrir um cliente durante uma partida. | Cliente entra com cobra, comida, placar e flags atuais. | Pendente |
| CT-13 | RF-15 | Derrubar Wi-Fi brevemente e restaurar. | Cliente reconecta e volta a refletir o estado oficial. | Pendente |
| CT-14 | RF-11 | Testar setas, WASD, Espaço, P e R. | Cada tecla produz a ação documentada. | Pendente |
| CT-15 | RF-11 | Testar em tela de toque, inclusive mudança de orientação. | D-pad e botões respondem sem rolagem indevida. | Pendente |
| CT-16 | RF-12 | Acionar individualmente os quatro botões físicos. | Cada botão envia sua direção e o debounce evita repetição espúria. | Pendente |
| CT-17 | RF-14 | Percorrer pronto, jogando, pausado e fim. | LED segue os quatro padrões documentados. | Pendente |
| CT-18 | RNF-01/02 | Capturar frames WebSocket durante partida. | Movimento tem 2 bytes; alimentação, 4 bytes; passo dentro dos limites. | Pendente |
| CT-19 | RNF-03/04 | Jogar por ao menos 30 min com um cliente. | Placa não reinicia e heap não apresenta queda contínua. | Pendente |
| CT-20 | RNF-05 | Repetir conexão/desconexão por 20 ciclos. | Sem falha permanente, reinício ou degradação progressiva. | Pendente |

## Testes dos protótipos

### Web autônomo

Verificar em pelo menos um navegador Chromium e um Firefox:

- carregamento sem erros no console;
- início por botão, teclado e primeira direção;
- bloqueio de reversão, crescimento e colisões;
- pausa e reinício;
- persistência do recorde ao recarregar;
- layout em largura estreita e controles por swipe/D-pad.

### Desktop

Em Windows 10 ou 11:

- compilar a partir do fonte;
- confirmar cores e bordas no terminal;
- testar WASD e setas;
- testar pausa, reinício e saída;
- confirmar restauração do cursor e dos modos do terminal ao sair.

## Registro de execução

Preencha uma linha para cada sessão relevante e anexe capturas/logs ao relatório ou à Release quando apropriado.

| Data | Responsável | Ambiente/placa | Casos executados | Resultado | Evidência |
|---|---|---|---|---|---|
| AAAA-MM-DD | Nome | ESP32-C3 / navegador / SO | CT-xx | Aprovado/Reprovado | link ou arquivo |

## Critério para a Release v0.1.0

Antes da publicação, devem estar aprovados pelo menos CT-01, CT-02, CT-05, CT-06, CT-07, CT-09, CT-10, CT-11, CT-14, CT-15 e CT-17. Falhas conhecidas não bloqueantes devem aparecer nas notas da Release; falhas que impedem iniciar, controlar ou visualizar a partida bloqueiam a entrega.

