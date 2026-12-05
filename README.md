# BFI

Interpretador de Brainfuck em C11, sem dependências.

## Recursos

- Executa arquivos `.bf`, entrada padrão (`-`) ou código inline (`-e`).
- Pré-compila os saltos de `[` e `]` em uma tabela — loops não varrem o código.
- Fita configurável (padrão: 30.000 células).
- Limite de passos opcional para pegar loop infinito.
- Validação de colchetes com posição do erro.
- Estatísticas com `-v`.

## Build

```bash
cc -std=c11 -O2 -Wall -Wextra -pedantic bfi.c -o bfi
```

Ou:

```bash
make
./bfi -e "++++++++[>++++++++<-]>+."
```

Windows com MSVC:

```bat
cl /std:c11 /O2 bfi.c
```

## Uso

```bash
bfi programa.bf
bfi -e ",[.,]"
bfi -m 65536 programa.bf
bfi -s 10000000 programa.bf
bfi -v programa.bf
cat programa.bf | bfi -
```

| Opção | Descrição |
| --- | --- |
| `-e`, `--eval <código>` | executa o código passado na linha de comando |
| `-m`, `--tape <n>` | número de células da fita (padrão 30000) |
| `-s`, `--steps <n>` | limite de passos (padrão sem limite) |
| `-v`, `--verbose` | imprime estatísticas no final |
| `-h`, `--help` | ajuda |

## Exemplos

Hello World:

```bash
bfi -e "++++++++[>++++[>++>+++>+++>+<<<<-]>+>+>->>+[<]<-]>>.>---.+++++++..+++.>>.<-.<.+++.------.--------.>>+.>++."
```

Eco até EOF:

```bash
bfi -e ",[.,]"
```

## Como funciona

1. O código-fonte é lido inteiro e filtrado: só `><+-.,[]` sobrevivem.
2. Uma passada com pilha monta `jump[i]`: para cada `[`, o índice do `]`
   correspondente; para cada `]`, o índice do `[`.
3. A execução é um laço sobre a lista de comandos. `[` e `]` saltam direto pelo
   índice pré-calculado, então o custo de um loop é proporcional às iterações,
   não ao tamanho do bloco.
4. A fita é um `uint8_t *` alocado com `calloc`; incrementos e decrementos
   dão a volta em 0/255 naturalmente.

## Licença

MIT.
