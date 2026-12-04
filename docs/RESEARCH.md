# Pesquisa e decisão de arquitetura

## Referências

| Projeto | Proveniência e versão | Arquitetura e licença observada |
| --- | --- | --- |
| [rohit746/diamond-rush-web](https://github.com/rohit746/diamond-rush-web) | Gameloft, Nokia J2ME 1.1.6, viewport 320×240 segundo o mantenedor | TeaVM traduz o bytecode para JavaScript, com implementações de MIDP 2.0, RMS e MMAPI no navegador. MIT para componentes próprios. A árvore de jogo decompilada está explicitamente fora dessa licença. |
| [palaceswitcher/Diamond-Rush-Decomp](https://github.com/palaceswitcher/Diamond-Rush-Decomp) | Gameloft, Sony Ericsson S700 1.2.0, variante sem cadeado segundo o mantenedor | Decompilação Java ME voltada a Eclipse e KEmulator, com árvore de recursos. A raiz consultada não exibe arquivo de licença. |
| [VuqarAhadli/DRVM](https://github.com/VuqarAhadli/DRVM) | Ferramenta independente com extração do jogo no repositório. A versão do JAR não foi confirmada. | GPL-3.0 para o projeto C++20, que usa CMake e OpenSSL. Inclui desmontador e VM em desenvolvimento. O mantenedor descreve execução de classes sem bibliotecas externas. A licença da ferramenta não estabelece direitos sobre os arquivos extraídos. |

A busca por `Diamond Rush Nintendo 3DS homebrew port` e `DiamondRush3DS` não confirmou um port 3DS mantido com release .3dsx. É uma conclusão limitada ao material encontrado. A versão web usa APIs do navegador. O [FreeJ2ME para libretro](https://github.com/libretro/docs/blob/master/docs/library/freej2me.md) depende de um processo Java separado, útil como referência de desktop. [SquirrelJME](https://github.com/SquirrelJME/SquirrelJME) é um candidato a avaliar como VM embarcada. A documentação consultada não confirmou execução desse título no Old 3DS.

## Decisão

Seguir com um runtime J2ME que carregue o JAR legítimo do usuário como entrada local. Assim, regras, estados e timing vêm do bytecode original. Uma reconstrução em C ou C++ teria menor custo de execução em potencial, mas exigiria reproduzir o jogo e validar manualmente a equivalência de regras, mapas, eventos e temporização. O diagnóstico atual mede apenas a camada de vídeo e entrada do 3DS.

O primeiro alvo recomendado é o Nokia 1.1.6 porque a referência web descreve seu viewport, as APIs de que depende e um método de teste diferencial. A variante 1.2.0 exige um levantamento independente do manifesto e das dependências. Antes de escolher definitivamente uma VM, valide ciclo do MIDlet, Canvas e eventos de teclado com um MIDlet próprio, depois prove inicialização e navegação com o JAR legítimo e registre o custo no Old 3DS. O protótipo da VM deve expor erros de API ausente durante a validação. RMS e áudio exigem testes próprios.

## Inventário dos arquivos locais

Os seis JARs fornecidos identificam `ViMAP`, versão `2.0.0`, entrada `app.StartMidlet`, perfil MIDP 2.0 e configuração CLDC 1.0. Nenhum corresponde aos alvos Gameloft identificados nas referências. A comparação local direta das versões Nokia 1.1.6 e Sony Ericsson 1.2.0 segue pendente.

| Sufixo do arquivo | Imagens compatíveis com perfil de tela | Dados descompactados no ZIP | PNGs em RGBA8 simultaneamente |
| --- | --- | ---: | ---: |
| `(a)` | 320×240 | 579584 B | 2218016 B |
| Sem sufixo e `(a1)` | 240×320 | 565734 / 565403 B | 2230144 B |
| `(a2)` | 360×640 | 653188 B | 4129200 B |
| `(a3)` e `(a4)` | 240×400 | 567515 / 570017 B | 2333600 B |

As dimensões vêm de cabeçalhos de imagens. O viewport efetivo precisa de execução para ser confirmado. Os seis arquivos contêm 42 classes cada (formato major 45), imagens PNG em entradas separadas, um WAV por variante, metadados ZIP e configurações. Os pools de constantes sugerem dependências de LCDUI, Sprite, RecordStore, MMAPI, HTTP e SAX. Isso indica candidatos a dependências; a análise estática não confirma quais caminhos são executados.

A variante ViMAP `(a)` foi escolhida para um teste de referência por ter imagens de 320×240. O usuário conseguiu abri-la no FreeJ2ME-Plus e confirmou visualmente que se trata de outro jogo. O alvo volta a ser o Diamond Rush da Gameloft, edição Nokia 1.1.6 descrita em [diamond-rush-web](https://github.com/rohit746/diamond-rush-web). O repositório web exige o JAR original para executar o jogo. O checkout e o teste do runtime do jogo só serão úteis quando esse arquivo estiver disponível. O [roteiro ViMAP](VIMAP.md) registra o teste separado.

O inventário pode ser repetido com `python3 tools/jar_report.py /caminho/privado/*.jar`. O utilitário lê o ZIP sem executar classes ou extrair arquivos. Sua saída vai para stdout e inclui metadados locais. Guarde a saída completa em local privado se precisar persistir o relatório.

## Edição Gameloft disponível para testes

O JAR local `DiamondRush_Nokia_N95_EN_IGP_102.jar` declara Gameloft SA, versão 1.0.2, MIDP 2.0, CLDC 1.0 e classe principal `GloftDIRU`. O SHA-256 `2e55649f88ff74f29b269ac4161e04dede4169f4371d1e32ad0f0e01d635fdd0` é diferente do hash da 1.1.6 publicada como referência no repositório web. A análise estática encontrou 11 classes, recursos PNG, recipientes `.f` e `.bin`, e referências a GameCanvas, MMAPI e RMS. O teste de desktop confirmou jogabilidade inicial em 240×320. Esta é a edição de referência executável disponível no workspace.

O port seguirá a estratégia de carregar um JAR local em um runtime Java ME. [SquirrelJME NanoCoat](https://github.com/SquirrelJME/SquirrelJME) é o candidato inicial porque seu motor em C pode executar sem uma JVM do sistema e o projeto já fornece uma fronteira Libretro. O primeiro teste dessa VM deve medir se o JAR abre a fase e confirmar as lacunas de compatibilidade antes da integração completa. O FreeJ2ME-Plus continua sendo a referência de desktop. Nenhuma VM foi ligada ao .3dsx nesta iteração.

O [Buildbot oficial](https://buildbot.libretro.com/nightly/linux/x86_64/latest/) lista `squirreljme_libretro.so.zip` para Linux x86-64. O core também procura a biblioteca de classes do SquirrelJME em JARs separados. Use o core e a biblioteca da mesma revisão quando possível. O alvo `romRelease` descrito pelo projeto produz a biblioteca otimizada. O teste deve confirmar que o jogo abriu, pois inicializar o core sem conteúdo só verifica o frontend. Não encontrei um core SquirrelJME na listagem oficial de nightly para 3DS consultada. [Informações do core](https://github.com/libretro/libretro-super/blob/master/dist/info/squirreljme_libretro.info) · [Instruções de build](https://github.com/SquirrelJME/SquirrelJME/blob/trunk/building.mkd)

A tentativa de baixar o core Linux terminou com `curl: (6) Could not resolve host: buildbot.libretro.com` na sessão do agente. Nenhuma execução do NanoCoat foi observada.

O checkout local do SquirrelJME foi confirmado na revisão `76f78ede288cf6625dbf3725e26996c8918a5870`. O código reconhece o alvo Nintendo 3DS e registra limitações de pthreads do devkitPro. O launcher nativo e o alvo `romRelease` compilaram no Linux. A execução de JAR externo bateu em uma função ainda sem implementação no caminho de boot. O frontend Libretro dessa revisão usa o mesmo caminho. Uma revisão ou VM candidata deve passar primeiro pelo teste de JAR externo no desktop antes de virar dependência do build ARMv6K.

## Candidato seguinte para o runtime nativo

A investigação do NanoCoat também encontrou a função `sjme_nvm_rom_suiteFromMerge` sem implementação. Ela seria chamada para combinar a biblioteca Java ME com o JAR após corrigir o carregador. Isso torna insuficiente resolver apenas o primeiro aborto.

[Nano Java 2.x](https://github.com/mostazaniikkkk/Nano-Java) é o novo candidato de teste. O upstream declara VM portátil em C, biblioteca CLDC/MIDP, GameCanvas, RMS e MMAPI. A versão 2.x nasceu para Nintendo DS e tem um frontend Linux sem janela, com entrada programável e captura de vídeo e áudio. A licença do projeto é CC0 com uma licença separada para a fonte embutida. A adaptação para 3DS ainda exige uma camada de plataforma própria, em especial para vídeo, entrada, tempo, armazenamento e áudio. O host primeiro precisa demonstrar a abertura do JAR 1.0.2 e a chegada à primeira fase.

## Camadas de desenho antes da composição

No JAR Nokia 1.0.2, o Nano Java recebe chamadas distintas para desenhar a fase e o HUD num buffer intermediário de 240×320. A fase usa uma área de desenho de 240×240 nas linhas 40–279. Os ícones da barra inferior começam na linha 277, o que explica o vazamento de três linhas para a tela superior quando o recorte é feito sobre o quadro final. O jogo reaproveita o conteúdo das barras entre quadros. No teste, as primeiras chamadas pintaram o fundo e os contadores, e alguns quadros seguintes redesenharam apenas os ícones. O diálogo observado seguiu outro caminho de desenho.

O protótipo Linux identifica a chamada do HUD pela pilha da VM dessa versão exata do JAR. Ele repete os comandos do HUD num buffer persistente e captura a área da fase antes da primeira chamada do HUD no quadro. As duas imagens são locais e vêm da execução do JAR. Para o Old 3DS, a cópia do diagnóstico pode ser reduzida preservando apenas as linhas de sobreposição e reutilizando o upload de vídeo existente. Antes de adotar essa otimização, é preciso medir transições e outras fases para confirmar os limites da sobreposição.
