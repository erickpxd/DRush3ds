# Registro de testes

| Comando | Resultado observado |
| --- | --- |
| `make` no scaffold recebido | Saída 2. `DEVKITPRO is not set. Install devkitPro and source its environment.` |
| `curl -IL` para `pkg.devkitpro.org` e `raw.githubusercontent.com` | Saída 6 em ambos. `Could not resolve host`. |
| `git ls-remote https://github.com/devkitPro/3ds-examples.git HEAD` | `Could not resolve host: github.com`. |
| `docker run --rm devkitpro/devkitarm:latest arm-none-eabi-gcc --version` | Saída 1. `permission denied while trying to connect to the docker API at unix:///var/run/docker.sock`. |
| Build no Docker com `devkitpro/devkitarm:20260610` | Saída 1 antes de baixar a imagem. A sessão bloqueou `sudo -n` com `no new privileges` e negou acesso ao socket do Docker na tentativa sem `sudo`. |
| `make PROFILE=release` e `make PROFILE=debug` após a alteração | Saída 2 em ambos. `DEVKITPRO is not set. See docs/BUILD.md`. |
| `env DEVKITPRO=/opt/devkitpro make PROFILE=release` | Saída 2. `No rule to make target '/opt/devkitpro/devkitARM/3ds_rules'`. |
| `git rev-parse --show-toplevel` | `fatal: not a git repository (or any of the parent directories): .git`. |

## Build confirmado no terminal do Ubuntu

A imagem `devkitpro/devkitarm:20260610` foi baixada no terminal do usuário. A primeira execução retornou `arm-none-eabi-gcc: command not found`. Com `PATH` explícito, devkitARM GCC 16.1.0 compilou e linkou os dois perfis e o empacotador gerou os dois .3dsx. A sessão conferiu os binários presentes no workspace com `file` e `sha256sum`.

| Perfil | Tamanho | SHA-256 |
| --- | ---: | --- |
| Release | 148420 bytes | `f87027f4a454c0e99538c2e517391e91082b0425023654edc0adc0b8fbc61220` |
| Debug | 148796 bytes | `388bc123e9a42b4be9bc50ac128da4795dfc840bed1b6bf2481547aa7984a200` |

No release, `readelf -A` indica ARMv6K para `main.o` e ARMv7 para o ELF final. O mapa confirma a seleção da multilib `armv6k/fpu` do devkitARM. A origem do atributo agregado ARMv7 ainda não foi isolada. A compatibilidade em execução continua pendente do teste físico.

## Roteiro pendente em hardware

1. Execute o debug no Old 3DS. A tela superior deve mostrar o tabuleiro e o quadrado amarelo. A inferior deve mostrar o texto de diagnóstico.
2. Pressione cada direção. Cada toque deve avançar uma célula livre. Tente atravessar as bordas ou a parede da linha 10 e passe pela abertura na coluna 9. Confira se o contador e a posição mudam na tela inferior.
3. Suspenda pelo HOME e retome onde o ambiente permitir. Pressione START, confira o retorno ao launcher e abra novamente.
4. Repita com o release no Old 3DS. Repita a sequência no New 3DS para verificar compatibilidade. Registre modelo, versão do launcher, variante e hash, além de foto ou mensagem de erro se houver falha.

Após a cópia verificada para o SD, o usuário confirmou que o debug abriu no **Old 3DS**, exibiu o tabuleiro e funcionou conforme o teste combinado de direcional, colisão e saída com START. Registro baseado no relato do usuário. Suspensão, release e teste no New 3DS seguem pendentes.

## Inventário de JAR no Linux

- `unzip -tq` passou nos seis arquivos fornecidos, incluindo a verificação de CRC.
- `python3 tools/jar_report.py ./*.jar` retornou seis relatórios sem erros. Foram lidas 252 tabelas de constantes de classes e os cabeçalhos dos recursos pertinentes.
- `python3 tools/jar_report.py Makefile` retornou saída 1 e um erro JSON de arquivo ZIP inválido.
- A inspeção foi estática. O boot de um MIDlet no 3DS segue pendente.
- Depois da inspeção, o usuário abriu ViMAP `(a)` no desktop e confirmou que era um jogo diferente. Nenhum JAR Gameloft 1.1.6 foi encontrado no workspace.

## Gameloft 1.0.2 no desktop

- `unzip -tq` e `tools/jar_report.py` passaram no arquivo fornecido.
- Verifiquei o SHA-256 do ZIP oficial do FreeJ2ME-Plus 1.52 e comparei os JARs extraídos com as entradas no ZIP.
- O frontend AWT reiniciou para aplicar a codificação esperada na primeira tentativa. Com a codificação explícita, parou com `java.awt.AWTError: Can't connect to X11 window server using ':0'`.
- Usei a interface Java Libretro sem janela. A configuração 320×240 cortou a parte inferior da interface. Em 240×320, os quadros mostraram o menu completo, carregamento, primeira fase, movimento à direita e chegada a um checkpoint. O áudio estava desativado. Persistência entre sessões e desempenho no 3DS continuam pendentes.

O teste é reproduzível com o frontend Java da distribuição oficial e o JAR local:

```sh
python3 tools/test_j2me_desktop.py \
  /caminho/privado/freej2me-lr.jar \
  DiamondRush_Nokia_N95_EN_IGP_102.jar \
  --width 240 --height 320 --keys 9 9 9 7 9 7 9 7 3 3 3 3 16 16 2
```

O roteiro simula teclas e captura quadros em `private/`. A navegação depende da temporização e o sucesso do processo indica que os quadros foram recebidos. A confirmação da fase e da movimentação foi visual. [Protocolo do frontend](https://github.com/TASEmulators/freej2me-plus/blob/1.52/src/org/recompile/freej2me/Libretro.java)

O FreeJ2ME criou arquivos RMS depois do teste com checkpoint. Reabri o JAR em um processo novo, copiando apenas a pasta RMS com `--save-from`. O menu exibiu `New Game` e a primeira fase começou pelo tutorial. A existência dos arquivos confirma gravação no desktop, mas o teste não demonstrou retomada do checkpoint depois de fechar o processo. O teste havia encerrado o emulador após capturar os quadros; um roteiro com saída limpa pelo menu do jogo segue pendente.

## Diagnóstico de vídeo em retrato

O teste C no Linux passou com AddressSanitizer e UndefinedBehaviorSanitizer. Ele verifica a ordem de todos os pixels, a preservação do preenchimento e a proporção. A primeira execução falhou porque o LeakSanitizer não conseguiu operar sob a sessão isolada. A repetição usou `ASAN_OPTIONS=detect_leaks=0`.

```sh
test_dir=$(mktemp -d)
cc -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined \
  -Isource source/portrait.c tools/test_portrait.c -o "$test_dir/test_portrait" &&
ASAN_OPTIONS=detect_leaks=0 "$test_dir/test_portrait"
```

A primeira tentativa de build ARM parou por falta de acesso ao socket Docker nesta sessão. O usuário executou o script no terminal do Ubuntu e os dois .3dsx foram gerados. A sessão confirmou o formato 3DSX, a presença de `portrait.o` em ambos os perfis e de `portrait_pack_rgb565` no ELF debug.

| Perfil | Tamanho | SHA-256 |
| --- | ---: | --- |
| Release | 154308 bytes | `fe47dc38898555b016ba943b8ab6d7a9c9292660f0d1bed5fbfc6629f662d355` |
| Debug | 154332 bytes | `cc8795cb7760aa182768222cdb8e58aeb9219592438c42b7a624e67e5a7722de` |

O usuário confirmou que realizou com sucesso o teste do debug no Old 3DS. O roteiro consistiu em alternar com SELECT entre tabuleiro e retrato, conferir a borda branca e os quadrantes vermelho e verde acima de azul e amarelo, e sair com START. O resultado é baseado no relato do usuário. O release, o New 3DS e o vídeo alimentado pela VM ainda precisam de validação.

## Preparação do NanoCoat no Linux

O checkout local na revisão `76f78ed` está disponível. Na sessão do agente, CMake, Ninja e JDK 11 estão ausentes. A consulta do APT mostra candidatos para os três pacotes. A tentativa sem privilégios de baixar CMake falhou com `Temporary failure resolving 'br.archive.ubuntu.com'`. O script de build e execução ainda não pôde completar a primeira etapa nesta sessão.

No terminal normal do Ubuntu, instale os pré-requisitos e execute:

```sh
sudo apt install cmake ninja-build openjdk-11-jdk
bash tools/test_nanocoat.sh
```

O script compila o launcher C e a biblioteca otimizada, separadamente, dentro de `private/nanocoat-host/`. Depois abre o JAR original local. O primeiro build da biblioteca baixa o Gradle e dependências. Para validar a compatibilidade, registre se o jogo chega ao menu e à primeira fase, ou a primeira mensagem de erro. [Documentação de build do SquirrelJME](https://github.com/SquirrelJME/SquirrelJME/blob/76f78ede288cf6625dbf3725e26996c8918a5870/building.mkd)

O usuário executou o script no terminal do Ubuntu. O launcher compilou e o Gradle 7.6.6 terminou com `BUILD SUCCESSFUL`, 411 tarefas e duração de 3m17s. O JAR otimizado `squirreljme-0.3.1-fast.jar` foi gerado e passou em `unzip -tq`. As mensagens sobre Huffman e timestamp vieram do escritor ZIP Java na etapa de build.

Na execução, o NanoCoat abortou em `src/romSuiteZip.c:452`, na função `sjme_nvm_rom_zipSingleSuiteInit`, que contém um TODO fatal e retorna “não implementado”. Reproduzi o mesmo aborto com um JAR mínimo criado localmente, sem classes ou recursos do jogo. O teste mostrou que a falha está na abertura de JAR externo antes do início do MIDlet. O frontend Libretro da mesma revisão também encaminha o conteúdo externo com `-jar`, usando o mesmo caminho de boot.

## Preparação do Nano Java

O clone do upstream pelo terminal do agente falhou com `Could not resolve host: github.com`. O Ubuntu oferece um pacote `openjdk-8-jdk`, ausente na sessão. O [Makefile upstream](https://github.com/mostazaniikkkk/Nano-Java/blob/main/Makefile) usa alvos `classlib`, `host` e `test`. O roteiro local segue esses alvos e executa o JAR 1.0.2 com capturas privadas.

```sh
sudo apt install openjdk-8-jdk
bash tools/test_nanojava.sh
```

O usuário executou o script com OpenJDK 8 e o checkout Nano Java `12e4f9bcd8dd898ae84a9d9bc16680d40b0a2784`. Os 7 testes upstream passaram. O compilador registrou um aviso de fallthrough em `src/audio/synth.c`. Conferi as capturas em 240×320 na pasta privada: elas mostraram o menu completo, a primeira fase e a chegada ao checkpoint após comandos. O WAV estéreo a 32768 Hz continha 164275 amostras não nulas entre 1048786 amostras totais, com pico absoluto de 24300. Isso confirma saída de áudio no teste Linux, com o sintetizador de desktop.

## Integração Nano Java no 3DS

A implementação experimental usa o código portátil do Nano Java, carrega os JARs separados e apresenta os quadros da VM pelo Citro2D. O teste C foi repetido com sanitizadores e passou também na conversão das cores RGB555 utilizadas pelo Nano Java. Não foram encontrados nomes duplicados entre os objetos C selecionados. O script Docker passou na verificação de sintaxe, mas a chamada ao Docker nesta sessão falhou por permissão no socket.

No terminal do usuário, a primeira compilação ARM do runtime parou em `runtime_3ds.c` com `conflicting types for 'Thread'`. Os avisos de parâmetros não usados no Nano Java não interromperam o build. A correção separou a inicialização e o controle da VM em `nanojava_bridge.c`, que não inclui libctru. A ponte compilou no Linux com `-Werror` e, ligada ao frontend host do Nano Java, carregou o JAR, apresentou 81 quadros em quatro segundos e encerrou com status 0 a pedido do teste.

A repetição do build ARM passou nos dois perfis. Confirmei localmente que os dois produtos são 3DSX e que o ELF debug exporta `nanojava_run`, `vm_boot` e `portrait_pack_ds_rgb555`. O SD estava disponível somente para leitura nesta sessão e a pasta do runtime ainda não existia.

| Perfil | SHA-256 |
| --- | --- |
| Debug | `64fed3bdbc6967dfde50f12c879831e82b7111b6892ac7b714dc0121d5410f1c` |
| Release | `f9d6878fa6d17446a2fa05b1ea764ca781e9a1acd415a52d80c1d0d77435779e` |

Depois do build, teste primeiro o perfil debug no Old 3DS. Confira abertura até o menu, escolha de som desligado, primeira fase, movimento e saída com START. Se houver falha, registre o texto da tela inferior. Testes físicos de RMS, áudio e desempenho seguem pendentes.

O usuário confirmou que o jogo funcionou no Old 3DS e observou que a imagem em retrato ficava pequena. A revisão seguinte mantém o modo padrão e acrescenta filtro linear e rotação 1:1. As opções precisam de novo build ARM e teste físico. Ao alternar com SELECT, confira o HUD inteiro nos três modos. No modo girado, confira que o direcional acompanha as direções visuais. Confira também a volta ao retrato e a saída com START.

A primeira compilação dos modos de vídeo parou com `'KEY_DPAD' undeclared` na libctru 2.7.0-1. A correção usou `KEY_DUP`, `KEY_DDOWN`, `KEY_DLEFT` e `KEY_DRIGHT`. Após o rebuild, o SHA-256 do debug e da cópia no SD coincidiu em `96141c19d6f792c20516692f88f290d8c54731711e5a633dfaa0884fc3fe97c8`. A foto do console mostrou a primeira fase e o console debug ocupando a tela inferior. A foto confirma o modo retrato. Os outros modos ainda precisam de confirmação física.

## Painel inferior e áudio NDSP

O painel usa a tela de toque para os comandos de menu esquerdo/direito e a troca de vídeo. Ele recebe os rótulos do MIDlet e atualiza apenas quando algo muda. Os logs de rotina ficam ocultos durante a apresentação do painel. Erros fatais voltam ao console de texto.

O mixer compilou em Linux com AddressSanitizer e UndefinedBehaviorSanitizer e passou no teste de silêncio inicial, PCM estéreo, controle de volume, sequência MIDI e parada. Confirmei que `/3ds/dspfirm.cdc` já existe no cartão do usuário.

Os perfis ARM debug e release foram gerados no terminal do usuário. O ELF debug contém `runtime_panel_draw`, `runtime_audio_init` e `audio_mixer_render`. Seu .3dsx tem SHA-256 `44e6ff12003f61103157ead51e3f24dff5518b3f354e0a3cac26a47c5fe00dec`; o release tem `0ba80ef4e52380f6a67f417b5dcc97e0ab6e5ad334e0c650c4774b7da0d90cab`. O SD estava com a versão anterior e somente leitura nesta sessão. A validação dos alto-falantes, do toque e da qualidade dos modos de vídeo no Old 3DS continua pendente.

## HUD em duas telas

O usuário confirmou que a revisão anterior ficou boa e sugeriu tirar as barras da tela superior. As linhas de separação foram conferidas nos quadros locais do Nano Java. O modo opcional reserva as linhas 0–39 e 280–319 para a tela inferior e as linhas 40–279 para a fase. O teste C com sanitizadores passou na conversão de cores, nos limites dos recortes e na detecção de alterações em cada barra. Mudanças só na fase não sinalizam alteração no HUD.

O build ARM passou no terminal do usuário. O ELF debug contém o rótulo `Split HUD 1:1`. O SHA-256 do debug é `9ea2daec165923fad5954237881f34149f4d800d6594b021071bc6f93bbc6f70` e o do release é `60e94525e99378e9b599b246ca328f9338534b0c81cea15ef2f0acf4f4b62719`. Na verificação desta sessão, o cartão montado ainda apresentava o hash do debug anterior. A execução do modo dividido em hardware ainda precisa de confirmação.

No primeiro teste físico, entre na fase antes de selecionar **Split HUD 1:1** e confira as duas barras. Colete um item para conferir a atualização dos contadores e pressione SELECT novamente para verificar a volta ao quadro inteiro. Teste também os atalhos de toque e o áudio dessa revisão.

## Apresentação automática e volume

O teclado numérico experimental foi removido a pedido do usuário. O painel dá acesso aos comandos contextuais e ao volume. **X** mantém o mapeamento para o dígito 5, e **B** usa o mesmo comando de voltar de R. O teste C passou no Linux com sanitizadores, incluindo a verificação do ganho em 100% e 200%. A detecção de HUD passou em um teste com 16 capturas locais. Reconheceu os dois quadros da primeira fase com HUD e manteve a apresentação inteira na abertura, nos menus, no carregamento e no diálogo.

Os dois perfis ARM passaram no terminal do Ubuntu. Confirmei os símbolos do detector e do ganho no ELF debug e que o arquivo no SD é idêntico ao novo debug.

- Debug: `2dec5e60f72cb80320e1ee034fbe84bb783b2a261e6b2a1bd09756380bfe99d4`.
- Release: `b62c5c8f67da3ae747f3a222b9ae08f24b05e83fa26f97dfffe6ccf03b7d7c0b`.

Em hardware, confira se o modo Automático entra e sai do HUD separado nos momentos certos, se X responde ao **Press 5** e se o padrão de 200% é audível sem distorção. Outras fases ainda não foram avaliadas com o detector. **Tela inteira** é a opção manual para voltar à apresentação completa.

O usuário relatou recortes no menu e elementos do HUD aparecendo em cima. A revisão corretiva volta a usar quadro inteiro por padrão. O modo dividido é opcional e só recorta após detectar as duas barras. O detector exige uma margem preta em quatro linhas consecutivas, e o teste de geometria passou no Linux com sanitizadores. O botão **Y** envia `*` e **SELECT+Y** preserva o `0`. A verificação em hardware deve cobrir menu inicial, troca de modo, retorno da fase ao menu e os dois atalhos de Y. O novo build ARM ainda não foi validado.

## Protótipo de camadas no Linux

```sh
bash tools/test_nanojava.sh --trace-draw
```

O script verifica o SHA-256 do JAR 1.0.2, executa os testes existentes do Nano Java e compila um binário de diagnóstico com `-Werror`. A saída em `private/nanojava-test.*` inclui `draw.tsv`, `stage-layer.ppm` (240×240) e `hud-layer.ppm` (240×83). O script exige as duas imagens para retornar sucesso. Cada linha `hud` do log registra o quadro, o tempo, o número de chamadas, as divergências nos pixels das barras, as divergências na fase fora da sobreposição e os pixels alterados na faixa de sobreposição.

Os 7 testes do Nano Java passaram. Duas execuções do diagnóstico identificaram 37 quadros jogáveis em 318 e 35 em 319. Fora da faixa de sobreposição, as barras e a fase coincidiram pixel a pixel com as regiões correspondentes do quadro original em todos os 72 quadros identificados. A faixa de sobreposição teve até 190 pixels alterados pelo HUD em cada execução. A abertura, o menu, o carregamento e o primeiro diálogo mantiveram a apresentação inteira. O teste cobre a primeira fase e um caminho de entrada. O experimento de camadas roda no Linux e ainda precisa ser integrado ao renderer 3DS, compilado e medido no Old 3DS. Nesta sessão, a consulta ao Docker retornou `permission denied while trying to connect to the docker API at unix:///var/run/docker.sock`.

## Integração do modo Automático no renderer 3DS

```sh
bash tools/test_nanojava.sh --test-layers
```

O teste no Linux executou os mesmos hooks e o mesmo empacotamento da textura usados no renderer do 3DS. O último teste verificou os pixels após a conversão para RGB565 em 319 quadros, com 236 quadros inteiros antes de entrar na fase, 36 quadros com o HUD separado e 47 quadros inteiros a partir do primeiro diálogo. As três linhas restauradas tiveram 190 pixels por quadro diferentes da composição original. O teste de empacotamento em C também passou com AddressSanitizer e UndefinedBehaviorSanitizer.

O espaço adicional dos dois buffers de pixels é de 41.280 bytes. A textura existente de 256×512 armazena o HUD na área livre após a linha 319. Confirmei que o `game.jar` do SD corresponde à edição Nokia 1.0.2 testada.

O build do runtime falhou nesta sessão antes de iniciar o compilador. O Docker negou acesso a `/var/run/docker.sock` e o `sudo` foi bloqueado por `no new privileges`. O cartão apareceu montado somente para leitura nesta sessão. Os binários existentes são de uma revisão anterior. Após compilar e copiar o debug no terminal do Ubuntu, abra o jogo com Automático e confira menu inteiro, as duas barras na tela inferior durante a fase, diálogo inteiro, pausa e retorno, X para `5`, Y para `*` e áudio ativo. O custo no Old 3DS e o comportamento no New 3DS precisam de teste físico.

O build ARM dos dois perfis passou no terminal do usuário. Nesta sessão, confirmei o formato 3DSX do debug e a igualdade byte a byte entre o debug gerado e a cópia em `/3ds/DiamondRush3DS-runtime/DiamondRush3DS-runtime.3dsx` no cartão. Teste físico pendente.

| Perfil | SHA-256 |
| --- | --- |
| Release | `0e8e853b8c2bdd5446012907b575c2f987c2ab217f1c36d3294f5446a7e56d96` |
| Debug | `16b87dcba38fc5d5fd5b8d3ee84cee86e6216d202cc944e1089e72a1eb8910a0` |

## Transição para o diálogo no modo Automático

O usuário relatou que a apresentação quebra ao entrar no diálogo. Reproduzi no Linux a troca de 240×240 durante a fase para o quadro vertical de 240×320 reduzido, porque o diálogo suprime as chamadas do HUD. O rastro confirmou que o diálogo desenha sobre a fase e que o rodapé tem um comando separado, nas linhas 303–314 do primeiro diálogo.

O renderer mantém a área da fase durante os diálogos reconhecidos e reapresenta o comando do rodapé na tela inferior. O primeiro teste confirmou a abertura do diálogo. Ao pressionar a tecla de continuar, um segundo teste ainda encontrou seis quadros que voltavam ao quadro vertical. Nesse intervalo o JAR redesenha o cenário e conserva o comando no buffer anterior. A correção reaproveita o comando enquanto ele corresponde aos pixels do quadro apresentado.

O teste final `bash tools/test_nanojava.sh --test-layers` verificou 339 quadros. Foram 236 quadros inteiros antes da fase, 60 de fase (24 após fechar o diálogo) e 43 de diálogo e fechamento, sem voltar ao quadro vertical durante a transição. O teste também confirmou a posição dos pixels nas regiões da textura usadas pelo 3DS. O Docker continuou negando acesso nesta sessão e o SD estava desconectado. O novo código está pendente de build ARM e teste no Old 3DS.
