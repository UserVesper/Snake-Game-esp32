# Snake Game ESP32-C3 — v0.1.0

Primeira entrega documentada do projeto. Esta versão estabelece uma linha de base reproduzível para o jogo embarcado, seus protótipos e a documentação da Semana 1.

## Destaques

- jogo Snake autoritativo no ESP32-C3, em tabuleiro 24 × 24;
- interface responsiva hospedada pela própria placa;
- comandos por teclado, D-pad web e botões físicos opcionais;
- servidor HTTP na porta 80 e WebSocket na porta 81;
- protocolo binário compacto com estado completo, deltas e eventos;
- modo Wi-Fi estação com fallback para Access Point;
- padrões de LED para pronto, jogando, pausado e fim;
- protótipos independentes para navegador e terminal Windows;
- documentação de motivação, requisitos, arquitetura, uso, testes e roadmap.

## Dependências do firmware

- placa ESP32-C3 compatível;
- Arduino core para ESP32;
- biblioteca **WebSockets** do projeto `arduinoWebSockets` (`WebSocketsServer.h`).

## Limitações conhecidas

- HTTP e WebSocket não usam criptografia nem autenticação;
- credenciais Wi-Fi são configuradas no sketch antes da compilação;
- todos os clientes controlam a mesma partida;
- o recorde do firmware não persiste após reiniciar a placa;
- o evento de fim transmite somente o byte baixo da pontuação;
- pino e polaridade do LED dependem da variante da placa;
- a versão desktop é exclusiva para Windows;
- validações de longa duração e em múltiplos dispositivos devem ser anexadas pela equipe após execução.

## Como experimentar

Consulte [Instalação e uso](docs/04-instalacao-e-uso.md). Para critérios de qualidade e testes pendentes, consulte [Testes e validação](docs/05-testes-e-validacao.md).

## Integridade da entrega

Antes de publicar esta Release, substitua resultados pendentes pelos resultados efetivamente observados, confirme que nenhuma credencial real foi versionada e faça a tag apontar para o commit final da Semana 1.
