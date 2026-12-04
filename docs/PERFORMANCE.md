# Desempenho

O protótipo usa um tabuleiro de 300 bytes e desenha 301 retângulos por quadro. A capacidade do Citro2D foi ajustada para esse total. A biblioteca dimensiona os buffers de vértices e índices em função dessa capacidade. O armazenamento do tabuleiro e o desenho não usam alocação explícita no loop da aplicação. [Implementação de C2D_Init](https://github.com/devkitPro/citro2d/blob/master/source/base.c)

O diagnóstico sincroniza a renderização com o Citro3D. A variante debug imprime uma amostra a cada 120 quadros renderizados. O cronômetro de desenho cobre a fila do Citro3D, incluindo a transferência de tela. O cronômetro de processamento cobre o trabalho de submissão do quadro no Citro3D. As amostras exibidas não representam o tempo total da lógica nem um perfil de distribuição de frames. [Implementação dos cronômetros](https://github.com/devkitPro/citro3d/blob/master/source/renderqueue.c)

Faltam medições físicas de pico de heap, memória linear e VRAM, além de tempos de CPU e GPU no Old 3DS. Para o runtime, meça separadamente o início da VM, decodificação de imagens e jogabilidade. Registre as alocações da VM e a memória linear e VRAM disponíveis nos pontos de maior uso. Preserve o relógio do MIDlet e avalie o custo de apresentar regiões alteradas antes de escolher o caminho de renderização. A taxa de atualização do jogo ainda precisa ser medida.

Para a variante ViMAP `(a)`, a soma dos PNGs em RGBA8 seria de 2218016 bytes se todos estivessem decodificados ao mesmo tempo. A maior entrada descompactada do ZIP tem 122402 bytes. São estimativas de componentes. O pico de RAM depende dos recursos carregados ao mesmo tempo, do decodificador, das texturas da GPU, do heap da VM e das pilhas.

Para a edição Gameloft 1.0.2 validada no desktop, um framebuffer de 240×320 ocupa 153600 bytes em RGB565, antes de alinhamento e buffers adicionais. Na tela superior do 3DS, manter a proporção e exibir toda a imagem na orientação normal resulta em 180×240. RGB565 e o reescalonamento precisam de teste visual e medição em hardware antes da escolha do formato do runtime.

O diagnóstico de retrato aloca sob demanda uma textura 256×512 em RGB565 (262144 bytes de memória linear). O padrão de teste usa um buffer temporário de 153600 bytes durante o primeiro SELECT, liberado após o empacotamento. A textura é enviada ao cache da GPU uma vez e reutilizada. O custo de converter quadros produzidos por uma VM em tempo real ainda não foi medido.

O runtime experimental configura 8 MiB de heap Java a partir da configuração host validada. Usa uma textura RGB565 de 256 KiB e converte diretamente do buffer da VM para ela, sem buffer de conversão intermediário. A cadência é a de apresentação do MIDlet. O host do Nano Java relatou 319 apresentações em 16038 ms, aproximadamente 19,9 fps, para o roteiro de desktop. Isso é uma contagem de apresentações nesse teste, sem medida de desempenho no Old 3DS.

Os modos de vídeo reutilizam a mesma textura e o mesmo canvas. A filtragem e a rotação são feitas no GPU. Ao alternar, o último quadro é reapresentado sem nova conversão ou cópia. O custo no Old 3DS ainda precisa ser medido.

O painel inferior só é desenhado quando seu estado muda. O mixer NDSP usa três blocos de 512 quadros estéreo PCM16 a 32768 Hz, somando 6144 bytes de memória linear. A fila cheia representa cerca de 47 ms de áudio. O custo de mixagem e o risco de falhas durante carregamento de fases ainda precisam de medição no Old 3DS.

O modo Split HUD apresenta três regiões da mesma textura e não aloca outro framebuffer. A fase usa 240×240 na escala 1:1. A comparação dos pixels das barras acontece durante a conversão, apenas no modo dividido, e evita a renderização do painel quando o HUD e os controles não mudam. O custo dessa comparação e da apresentação em duas telas ainda não foi medido em hardware.
