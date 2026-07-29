# Motivação e objetivos

## Contexto

Aplicações embarcadas conectadas precisam conciliar limites de memória e processamento com interação rápida e acessível. Um jogo conhecido como Snake é um domínio adequado para experimentar essa integração: possui regras pequenas, resposta visual imediata e estados bem definidos, mas ainda exige temporização, leitura de entradas, detecção de colisões, comunicação em rede e renderização.

## Problema

O desafio é disponibilizar um jogo interativo em uma placa ESP32-C3 sem depender de tela dedicada. O dispositivo deve executar as regras da partida e permitir que um usuário utilize o navegador de um computador ou celular como tela e controle. Mesmo quando a rede Wi-Fi configurada não estiver disponível, o sistema deve oferecer uma forma local de acesso.

## Motivação

O projeto foi escolhido por combinar, em uma demonstração curta e compreensível:

- programação de um sistema embarcado com recursos finitos;
- integração entre firmware, rede e interface web;
- entradas heterogêneas: teclado, toque e botões conectados a GPIOs;
- comunicação bidirecional de baixa latência;
- estudo de confiabilidade, uso de memória e experiência do usuário;
- evolução incremental por meio de protótipos web e desktop.

Além do valor didático, usar o navegador como interface reduz a quantidade de hardware necessária e permite que diferentes dispositivos acessem a mesma placa.

## Objetivo geral

Desenvolver um Snake para ESP32-C3 cujo estado seja processado no microcontrolador e apresentado em uma interface web responsiva, com controles remotos e físicos e funcionamento em rede local.

## Objetivos específicos

1. Implementar movimento, crescimento, pontuação, colisões, pausa e reinício.
2. Hospedar a interface do jogo no próprio ESP32-C3.
3. Sincronizar estado e comandos por WebSocket com baixa sobrecarga.
4. Permitir conexão como estação Wi-Fi e oferecer Access Point como contingência.
5. Aceitar teclado, controles de toque e quatro botões físicos opcionais.
6. Informar estados relevantes por meio do LED integrado.
7. Manter protótipos independentes para validar regras e interface sem depender do hardware.
8. Documentar requisitos, arquitetura, instalação, testes e processo de entrega.

## Público e partes interessadas

- jogadores conectados à mesma rede local ou ao Access Point da placa;
- equipe de desenvolvimento, responsável por firmware, interface e testes;
- docentes e avaliadores, que precisam reproduzir e inspecionar o projeto;

## Escopo da primeira entrega

Inclui:

- código-fonte do firmware ESP32-C3;
- interface web embarcada;
- protótipo web autônomo;
- protótipo C++17 para terminal Windows;
- documentação inicial em Markdown;
- preparação das notas e do processo da Release `v0.1.0`;
- procedimento para gerar o PDF de entrega.

Não inclui nesta etapa:

- hospedagem na internet ou controle fora da rede local;
- autenticação, criptografia TLS ou gerenciamento seguro de credenciais;
- placar persistente no firmware após reinicialização;
- partidas independentes para vários jogadores;
- aplicativo móvel nativo;
- eletrônica definitiva, gabinete ou placa de circuito impresso.

## Premissas e restrições

- O firmware tem como alvo uma placa ESP32-C3 compatível com o perfil de pinos documentado.
- O modo estação depende de uma rede Wi-Fi de 2,4 GHz.
- Todos os navegadores conectados observam e controlam uma única partida global.
- A aplicação embarcada usa HTTP e WebSocket sem criptografia, sendo indicada para rede local confiável.
- Os relatórios anteriores citados no enunciado não estão presentes no repositório analisado. Este documento refina a proposta a partir do código e do histórico Git disponíveis; conteúdo anterior deve ser incorporado pela equipe caso exista fora do repositório.

## Critérios de sucesso

Considera-se que o protótipo atende ao objetivo quando:

- a placa inicia sem bloqueio e informa um endereço acessível;
- um navegador abre a interface hospedada e recebe o estado inicial;
- comandos válidos alteram a direção sem permitir reversão imediata;
- comida, crescimento, pontuação, colisão, pausa e reinício funcionam conforme os requisitos;
- a interface se mantém utilizável em computador e celular;
- uma desconexão temporária pode ser seguida de reconexão e ressincronização;
- o procedimento pode ser reproduzido a partir da documentação.
