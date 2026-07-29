# Guia da entrega da Semana 1

Este documento transforma o enunciado em uma lista verificável. Ele não comprova ações externas que ainda não foram executadas, como a publicação da Release e o envio no Moodle.

## Identificação do relatório

Preencher antes de gerar o PDF:

| Campo | Valor |
|---|---|
| Instituição | `[preencher]` |
| Disciplina | `[preencher]` |
| Docente | `[preencher]` |
| Equipe e matrícula | `[preencher]` |
| Projeto | Snake Game para ESP32-C3 |
| Repositório | <https://github.com/UserVesper/Snake-Game-esp32> |
| Release | `v0.1.0` |
| Data da entrega | `[preencher]` |

## 1. Repositório público e organizado

O remoto `origin` aponta para <https://github.com/UserVesper/Snake-Game-esp32>. Em 29 de julho de 2026, uma consulta Git somente leitura ao remoto retornou a branch `main` sem autenticação, evidência de acesso público naquele momento. Ainda assim, confirme a visibilidade na página do GitHub imediatamente antes da entrega.

Checklist:

- [ ] a página abre em uma janela anônima, sem login;
- [ ] a branch padrão é `main`;
- [ ] o README aparece na página inicial;
- [ ] nenhum SSID, senha pessoal, token ou arquivo sensível foi publicado;
- [ ] todos os links relativos do README funcionam;
- [ ] o commit final contém apenas arquivos intencionais;
- [ ] a equipe escolheu e adicionou uma licença, caso as orientações da disciplina exijam permissão explícita de reutilização;
- [ ] integrantes e orientações gerais da disciplina foram conferidos.

## 2. Documentação Markdown

Conteúdo preparado:

- motivação, problema, objetivos, público, escopo e restrições;
- requisitos funcionais e não funcionais com critérios de aceite;
- regras, interfaces e rastreabilidade;
- arquitetura, componentes, estados, protocolo, decisões e riscos;
- instalação, uso, pinagem e diagnóstico;
- plano de testes e registro de evidências;
- roadmap, notas de Release e changelog.

Os relatórios anteriores mencionados no enunciado não existem entre os arquivos do repositório analisado. Se estiverem no Moodle, Drive ou em outro local, a equipe deve comparar seu conteúdo com `docs/01-motivacao-e-objetivos.md`, `docs/02-requisitos.md` e `docs/03-arquitetura.md`, incorporando decisões ainda válidas e registrando mudanças.

## 3. Primeira Release no GitHub

Não havia tag local no momento da preparação desta documentação. Depois dos testes mínimos e do commit final, publique `v0.1.0` apontando para o commit entregue.

### Pela interface do GitHub

1. Abra a página do repositório e acesse **Releases**.
2. Selecione **Draft a new release**.
3. Crie a tag `v0.1.0` a partir de `main`.
4. Use o título `Snake Game ESP32-C3 — Entrega da Semana 1`.
5. Copie o conteúdo de `RELEASE_NOTES_v0.1.0.md` para a descrição.
6. Se houver binário validado, anexe-o como artefato; não é obrigatório duplicar fontes, pois o GitHub os gera automaticamente.
7. Confira o commit-alvo e publique como Release normal, não como rascunho.
8. Abra a Release publicada e guarde seu link para o Moodle.

### Com Git e GitHub CLI

Execute apenas após revisar e enviar o commit final:

```bash
git tag -a v0.1.0 -m "Primeira entrega documentada do Snake Game para ESP32-C3"
git push origin v0.1.0
gh release create v0.1.0 --title "Snake Game ESP32-C3 — Entrega da Semana 1" --notes-file RELEASE_NOTES_v0.1.0.md
```

Se a tag for criada no commit errado, não a publique; corrija a referência local antes do `push`. Tags já publicadas devem ser tratadas como imutáveis sempre que possível.

## 4. Geração do PDF

Uma forma reproduzível é usar Pandoc. O comando abaixo compila a capa/guia e os documentos técnicos em um único PDF; execute na raiz do repositório após preencher esta seção e registrar os testes:

```bash
pandoc \
  docs/07-guia-de-entrega.md \
  docs/01-motivacao-e-objetivos.md \
  docs/02-requisitos.md \
  docs/03-arquitetura.md \
  docs/04-instalacao-e-uso.md \
  docs/05-testes-e-validacao.md \
  docs/06-roadmap.md \
  RELEASE_NOTES_v0.1.0.md \
  CHANGELOG.md \
  --from=gfm \
  --toc \
  --number-sections \
  -V lang=pt-BR \
  -V geometry:margin=2.5cm \
  -o snake-game-esp32-semana-1.pdf
```

O Pandoc requer um mecanismo de PDF, como LaTeX. Diagramas Mermaid permanecem como blocos de código nesse fluxo básico. Caso o PDF precise mostrar os diagramas renderizados, use uma extensão compatível com Mermaid ou exporte-os para imagens versionadas e atualize os links antes da compilação.

Alternativa sem Pandoc: abrir os Markdown renderizados no GitHub, reuni-los na ordem indicada e usar a função de impressão para PDF. Confira que tabelas e blocos não foram cortados.

Não versione o PDF se a orientação da disciplina pedir apenas os Markdown no GitHub e o arquivo no Moodle.

## 5. Revisão do PDF

- [ ] capa/identificação sem campos `[preencher]`;
- [ ] sumário e numeração legíveis;
- [ ] motivação, requisitos e arquitetura presentes;
- [ ] diagramas compreensíveis;
- [ ] tabelas não cortadas;
- [ ] código e caminhos legíveis;
- [ ] resultados de testes refletem o que foi realmente executado;
- [ ] URL do repositório e versão da Release corretas;
- [ ] arquivo abre em outro dispositivo;
- [ ] nome do PDF segue a convenção exigida pela disciplina.

## 6. Envio no Moodle

1. Acesse a atividade correta da Semana 1.
2. Confira prazo, formato e convenção de nome.
3. Anexe o PDF revisado.
4. Inclua o link do repositório e da Release se houver campo de texto.
5. Finalize o envio; apenas carregar o arquivo pode não concluir a submissão.
6. Verifique o recibo/status e guarde uma captura de confirmação.

## Checklist final

- [ ] código e documentação enviados para `main`;
- [ ] repositório confirmado como público;
- [ ] testes mínimos executados e registrados;
- [ ] Release `v0.1.0` publicada no commit correto;
- [ ] PDF gerado a partir dos Markdown e revisado;
- [ ] PDF enviado no Moodle dentro do prazo;
- [ ] confirmação do envio arquivada pela equipe.
