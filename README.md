# DiamondRush3DS

Projeto homebrew para Nintendo 3DS com dois modos de compilação. O diagnóstico
exibe um tabuleiro próprio com colisão e movimento pelo direcional. START encerra
o aplicativo.

O runtime experimental usa Nano Java para executar um MIDlet Java ME a partir de
um JAR local. Ele inclui modos de apresentação para as duas telas, controles por
toque e áudio NDSP. O runtime usa uma cópia legítima do JAR fornecida pelo usuário.

- [Compilação e instalação](docs/BUILD.md)
- [Resultados e roteiro de teste](docs/TESTS.md)
- [Pesquisa e decisão de arquitetura](docs/RESEARCH.md)
- [Memória e desempenho](docs/PERFORMANCE.md)
