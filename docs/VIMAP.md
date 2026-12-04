# Teste separado de ViMAP 2.0.0

O teste usou o JAR local com sufixo `(a)`. Ele contém duas imagens de 320×240 e declara MIDP 2.0 e CLDC 1.0. O hash é verificado pelo script de teste. O JAR fica no computador do usuário e fora do patch. O usuário confirmou que o jogo exibido era diferente do Diamond Rush que procura. O alvo do projeto é a edição Gameloft documentada em [RESEARCH.md](RESEARCH.md).

## Teste de referência no Ubuntu

Execute no terminal normal do Ubuntu, em uma sessão gráfica.

```sh
bash tools/run_vimap_desktop.sh
```

O script baixa e verifica o SHA-256 da distribuição oficial FreeJ2ME-Plus 1.52 e abre o JAR fornecido. O diretório de execução fica em `private/`, ignorado pelo Git. [Release oficial](https://github.com/TASEmulators/freej2me-plus/releases/tag/1.52)

Experimente a resolução 320×240 no menu do emulador e registre se o jogo chega ao menu, se aceita as setas e a tecla de ação, se exige interação por toque e se abre a primeira fase. O código do frontend 1.52 lê a largura e a altura de posições diferentes em dois trechos do parser de argumentos, por isso o script deixa a resolução para o menu. [Código do frontend](https://github.com/TASEmulators/freej2me-plus/blob/1.52/src/org/recompile/freej2me/FreeJ2ME.java)

## Resultado

O terminal do agente falhou na resolução de `github.com`. O usuário executou o script no Ubuntu e relatou que abriu outro jogo. O resultado serve para descartar os arquivos ViMAP como candidatos ao jogo da Gameloft. Compatibilidade, controles e desempenho do jogo da Gameloft seguem pendentes. O único .3dsx validado no Old 3DS continua sendo o diagnóstico debug.
