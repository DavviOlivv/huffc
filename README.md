# huffc

Compressor e descompressor de arquivos por linha de comando (CLI) escrito em **C17** puro, baseado na **Codificação de Huffman**, com min-heap determinística, manipulação bit a bit (MSB-first), cabeçalho binário portável e suíte automatizada de testes unitários e de integração.

## Recursos

- **Padrão C17 estrito** (`-std=c17 -Wall -Wextra -Werror -pedantic`), compatível com `gcc` e `clang`, sem dependências externas além da biblioteca padrão C.
- **Arquitetura modular**: separação clara entre domínio (`freq`, `minheap`, `huff_tree`, `bitstream`, `header`, `huff_codec`, `huff_error`) e a camada fina de CLI (`main.c`).
- **Suporte completo a arquivos binários**: opera sobre todos os 256 valores de byte (`uint8_t`) em *streaming* com buffer de 64 KiB.
- **Códigos de até 255 bits**: representação em array de 32 bytes (`HuffCode`), evitando estouro de `uint64_t` em distribuições altamente desbalanceadas.
- **Tratamento robusto de casos de borda**:
  - Arquivo vazio (`0` bytes).
  - Arquivo com um único símbolo repetido (ex.: 500× `'a'`), gerando payload de `0` bytes.
  - Arquivos binários arbitrários com controle exato do *padding* no último byte.
  - Detecção de assinatura inválida, versão não suportada, cabeçalho truncado/inconsistente, fluxo corrompido e bytes extras após o fim do arquivo.
  - Limpeza garantida de memória e remoção de arquivos parciais de saída em qualquer caminho de erro.

---

## Como o Algoritmo Funciona

1. **Contagem de frequências (`freq`)**: lê o arquivo de entrada em blocos e contabiliza a ocorrência de cada um dos 256 bytes possíveis.
2. **Construção da árvore (`minheap` + `huff_tree`)**:
   - Insere uma folha para cada símbolo com frequência maior que zero em uma min-heap binária.
   - Em caso de empate na frequência, o desempate usa o menor valor de símbolo da subárvore (`min_symbol`), tornando a topologia da árvore **100% determinística** entre plataformas.
   - Combina repetidamente os dois nós de menor frequência até restar apenas a raiz.
3. **Geração de códigos livres de prefixo**: percorre a árvore em profundidade (`0` à esquerda, `1` à direita) para gerar o código binário de cada símbolo.
4. **Serialização e fluxo de bits (`header` + `bitstream`)**:
   - Grava o cabeçalho binário explícito em *Little-Endian*.
   - Empacota os códigos bit a bit em ordem **MSB-first** e preenche eventuais bits restantes do último byte com zeros (*padding*).
5. **Descompressão**: lê e valida o cabeçalho, reconstrói exatamente a mesma árvore, decodifica `original_size` bytes navegando a árvore bit a bit (ignorando o *padding* final após atingir o tamanho original) e valida que os bits de *padding* são nulos e não há dados excedentes.

---

## Formato Binário do Cabeçalho

Todos os inteiros multibyte são gravados explicitamente em **Little-Endian** (sem serialização direta de `struct`):

| Campo | Tamanho | Descrição |
| :--- | :--- | :--- |
| `magic` | 4 bytes | Assinatura fixa `"HUFF"` (`0x48 0x55 0x46 0x46`) |
| `version` | 1 byte (`uint8_t`) | Versão do formato (`1`) |
| `flags` | 1 byte (`uint8_t`) | Reservado (`0`) |
| `symbol_count` | 2 bytes (`uint16_t` LE) | Quantidade de símbolos presentes (`0..256`) |
| `original_size` | 8 bytes (`uint64_t` LE) | Tamanho exato original em bytes |
| `entries` | `9 × symbol_count` bytes | Pares esparsos `(uint8_t symbol, uint64_t freq LE)` |

---

## Estrutura do Projeto

```text
huffc/
├── Makefile
├── README.md
├── .gitignore
├── include/
│   ├── bitstream.h
│   ├── freq.h
│   ├── header.h
│   ├── huff_codec.h
│   ├── huff_error.h
│   ├── huff_tree.h
│   └── minheap.h
├── src/
│   ├── bitstream.c
│   ├── freq.c
│   ├── header.c
│   ├── huff_codec.c
│   ├── huff_error.c
│   ├── huff_tree.c
│   ├── main.c
│   └── minheap.c
└── tests/
    ├── test_framework.h
    ├── test_integration.c
    └── test_unit.c
```

---

## Compilação e Testes

```bash
# Compilar binário otimizado (GCC padrão)
make all

# Compilar com símbolos de depuração, AddressSanitizer e UndefinedBehaviorSanitizer
make debug

# Executar suíte completa de testes unitários e de integração (com ASan + UBSan)
make test

# Compilar e testar usando Clang
make clean && make CC=clang all && make CC=clang test

# Limpar arquivos gerados
make clean
```

---

## Uso da CLI

```bash
# Comprimir um arquivo
./huffc compress entrada.txt entrada.huff

# Exemplo de saída:
# Compressed 'entrada.txt' -> 'entrada.huff'
#   Original bytes   : 12000
#   Compressed bytes : 6842
#   Reduction        : 42.98%

# Descomprimir um arquivo
./huffc decompress entrada.huff restaurado.txt

# Exemplo de saída:
# Decompressed 'entrada.huff' -> 'restaurado.txt'
#   Compressed bytes : 6842
#   Restored bytes   : 12000
```

---

## Validação de Memória (ASan / UBSan e Valgrind)

### AddressSanitizer + UndefinedBehaviorSanitizer
Os alvos `make debug` e `make test` compilam com `-g -O0 -fsanitize=address,undefined`, verificando automaticamente acessos fora dos limites, *use-after-free*, comportamento indefinido e vazamentos de memória (via LeakSanitizer):

```bash
make test
make debug
./huffc compress arquivo.bin arquivo.huff
./huffc decompress arquivo.huff arquivo_out.bin
```

### Valgrind
Para validar um binário compilado sem sanitizers (ex.: `make all` ou `-g -O0` sem `-fsanitize=address`):

```bash
make all
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes --error-exitcode=1 \
  ./huffc compress arquivo.bin arquivo.huff
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes --error-exitcode=1 \
  ./huffc decompress arquivo.huff arquivo_out.bin
```
