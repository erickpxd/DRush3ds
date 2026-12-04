# Compilação

O alvo usa ARMv6K e ABI hard-float, conforme o [template oficial](https://github.com/devkitPro/3ds-examples/blob/master/templates/application/Makefile). As duas variantes usam o mesmo alvo, sem habilitar recursos exclusivos do New 3DS. Cada variante tem seu próprio diretório de objetos.

## Dependências no Linux

Configure o [gerenciador do devkitPro](https://devkitpro.org/wiki/devkitPro_pacman). Em uma instalação que usa o executável `dkp-pacman`, instale o grupo `3ds-dev`. Os nomes das bibliotecas são `libctru`, `citro2d` e `citro3d`. [Receitas oficiais](https://github.com/devkitPro/pacman-packages)

```sh
sudo dkp-pacman -Syu 3ds-dev
export DEVKITPRO=/opt/devkitpro
export DEVKITARM="$DEVKITPRO/devkitARM"
export PATH="$DEVKITPRO/tools/bin:$DEVKITARM/bin:$PATH"
dkp-pacman -Q devkitARM devkitarm-rules libctru citro2d citro3d
arm-none-eabi-gcc --version
make PROFILE=release
make PROFILE=debug
sha256sum build/{release,debug}/DiamondRush3DS.3dsx
```

Use `pacman` se esse for o executável configurado para os repositórios do devkitPro. Guarde a saída da listagem de versões junto aos hashes de cada build.

## Build no Docker

O instalador do Ubuntu retornou HTTP 403 no terminal do usuário. Os dois builds passaram usando a [imagem oficial do devkitPro](https://hub.docker.com/r/devkitpro/devkitarm/tags/) no terminal normal do Ubuntu, com devkitARM GCC 16.1.0. Execute na raiz do projeto.

```sh
sudo docker run --rm --user "$(id -u):$(id -g)" \
  --mount "type=bind,source=$PWD,target=/project" --workdir /project \
  devkitpro/devkitarm:20260610 bash -c '
    export DEVKITPRO=/opt/devkitpro
    export DEVKITARM="$DEVKITPRO/devkitARM"
    export PATH="$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH"
    arm-none-eabi-gcc --version &&
    make PROFILE=release &&
    make PROFILE=debug
  '
```

O Docker informou o digest `sha256:116afba8df8453961de2936ffab20dd441edf4d682856c1ec8b0e53d7ed0bbf5`. Para repetir a build com essa imagem fixada e registrar versões e hashes, execute `bash tools/build_3ds_docker.sh --sudo` no terminal normal do Ubuntu. Omita `--sudo` se o usuário já tiver acesso ao Docker. A imagem informou devkitARM r68-1, GCC 16.1.0, libctru 2.7.0-1, citro2d 1.7.0-1 e citro3d 1.7.1-2.

| Variante | Saída | Configuração |
| --- | --- | --- |
| Release (padrão) | `build/release/DiamondRush3DS.3dsx` | `-O2` |
| Debug | `build/debug/DiamondRush3DS.3dsx` | `-Og -g3`, com contagem de frames e métricas do Citro3D |

Depois de gerar os binários, copie o release para `/3ds/DiamondRush3DS/DiamondRush3DS.3dsx` no SD. Para testar o debug no mesmo cartão, coloque-o em `/3ds/DiamondRush3DS-debug/DiamondRush3DS-debug.3dsx`. Abra pelo Homebrew Launcher.

## Build experimental Java ME

Com o checkout em `private/Nano-Java` e a biblioteca de classes gerada pelo teste de desktop, execute `bash tools/build_3ds_docker.sh --sudo --runtime` no terminal do Ubuntu. Em uma instalação devkitPro local, use `make APP=runtime PROFILE=debug` ou `make APP=runtime PROFILE=release`. As saídas ficam em `build/runtime-debug/` e `build/runtime-release/`, separadas do diagnóstico.

Para o primeiro teste, coloque estes três arquivos na pasta `/3ds/DiamondRush3DS-runtime/` do cartão:

- `build/runtime-debug/DiamondRush3DS-runtime.3dsx` com seu nome original.
- `private/Nano-Java/build/classlib.jar` como `classlib.jar`.
- O JAR local legítimo do jogo como `game.jar`.

O runtime lê os dois JARs do SD. Eles ficam separados do .3dsx. O direcional envia setas, A é a ação, L/R são as teclas de menu esquerda/direita, X envia 5, Y envia `*` e START sai. O painel inferior mostra os comandos e oferece botões de toque equivalentes a L/R e SELECT.

A saída de áudio usa NDSP. Para a libctru, o firmware do próprio console deve estar em `/3ds/dspfirm.cdc` no cartão. Se faltar, a documentação do devkitPro orienta usar **Miscellaneous options → Dump DSP firmware** no menu Rosalina do Luma3DS. O painel informa quando o áudio está indisponível e ainda permite jogar. [Áudio homebrew no devkitPro](https://github.com/devkitPro/3ds-examples/blob/master/audio/README.md)

O modo padrão **Automático** apresenta a fase em 240×240 na tela superior e o HUD na inferior quando reconhece as chamadas de desenho do JAR Nokia 1.0.2. No diálogo da fase, a cena e o texto ficam na mesma área da tela superior e a indicação do botão vai para o rodapé da tela inferior. Menus e quadros cuja composição não foi confirmada aparecem inteiros. Solte SELECT ou toque e solte o botão de vídeo com o direcional solto para alternar entre **Automático**, **Tela inteira**, **Suave** e **Girado 1:1**. O jogo recebe um canvas de 240×320 em todos os modos.

**A** é ação, **B** é voltar, **X** responde ao aviso **Press 5** e **Y** envia `*`. Para enviar `0`, segure **SELECT** enquanto aperta **Y**. Esse atalho não troca o modo de vídeo. Toque em **Volume** para alternar entre 100%, 150% e 200%. O padrão é 200%, o dobro do ganho anterior antes do limitador de picos.
