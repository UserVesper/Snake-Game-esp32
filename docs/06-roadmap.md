# Roadmap

O roadmap distingue evidência existente de intenção futura. Datas devem ser definidas pela equipe conforme o cronograma da disciplina.

## Marco 0 — Exploração concluída

- protótipo Snake autônomo para navegador;
- protótipo C++17 para terminal Windows;
- organização inicial por plataforma;
- interface responsiva e controles por teclado/toque.

## Marco 1 — Entrega da Semana 1

- [x] repositório Git organizado por plataforma;
- [x] motivação e objetivos refinados a partir da implementação;
- [x] requisitos funcionais e não funcionais rastreáveis;
- [x] arquitetura proposta e protocolo documentados;
- [x] instruções de instalação, teste e uso;
- [x] notas da versão inicial preparadas;
- [ ] executar e registrar os testes mínimos em hardware;
- [ ] preencher metadados acadêmicos do relatório;
- [ ] publicar a Release `v0.1.0` no GitHub;
- [ ] gerar e revisar o PDF;
- [ ] enviar o PDF no Moodle.

## Marco 2 — Modularização e qualidade

- separar o sketch em módulos de configuração, jogo, rede e página web;
- extrair regras testáveis sem dependência direta do Arduino;
- automatizar verificação de JavaScript e build em integração contínua;
- remover o binário desktop do versionamento futuro e gerar binários em Releases;
- registrar versões exatas da placa e bibliotecas utilizadas;
- adicionar testes de protocolo e de colisões nas bordas.

## Marco 3 — Confiabilidade no dispositivo

- executar testes prolongados de heap, Wi-Fi e reconexão;
- corrigir o evento de pontuação para suportar 16 bits integralmente;
- persistir recorde e configuração com `Preferences`/NVS;
- adicionar configuração de Wi-Fi sem credenciais no fonte;
- validar diferentes modelos de ESP32-C3 e tornar pinos configuráveis;
- definir comportamento explícito para tabuleiro completamente ocupado.

## Marco 4 — Produto e experiência

- avaliar autenticação ou isolamento adequado para a rede local;
- oferecer indicação de conexão e latência na interface;
- melhorar acessibilidade, incluindo contraste e mensagens com acentuação;
- permitir instalação da interface como PWA, se houver benefício demonstrado;
- projetar montagem física ou gabinete para botões e placa;
- decidir entre controle compartilhado e sessões independentes para vários clientes.

## Critérios de priorização

1. Falhas que impedem compilar, conectar ou jogar.
2. Estabilidade de memória e reconexão.
3. Segurança de credenciais e configuração reproduzível.
4. Testabilidade e redução do acoplamento do sketch.
5. Melhorias visuais e funcionalidades opcionais.

