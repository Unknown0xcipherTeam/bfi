// ============================================================
// BFI — interpretador de Brainfuck em C11
//
// Build:
//   cc -std=c11 -O2 -Wall -Wextra -pedantic bfi.c -o bfi
//
// Uso:
//   bfi hello.bf
//   bfi -e "++++++++[>++++++++<-]>+."
//   bfi -m 65536 -s 10000000 programa.bf
// ============================================================

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEFAULT_TAPE_SIZE 30000u

static const char *COMMANDS = "><+-.,[]";

static bool is_command(char c)
{
    return c != '\0' && strchr(COMMANDS, c) != NULL;
}

static void usage(FILE *out, const char *program)
{
    fprintf(out,
            "BFI — interpretador de Brainfuck\n"
            "\n"
            "Uso:\n"
            "  %s [opções] <arquivo.bf>\n"
            "  %s -e \"<código>\"\n"
            "\n"
            "Opções:\n"
            "  -e, --eval <código>   executa o código passado na linha de comando\n"
            "  -m, --tape <n>        células da fita (padrão: %u)\n"
            "  -s, --steps <n>       limite de passos (padrão: sem limite)\n"
            "  -v, --verbose         mostra estatísticas ao final\n"
            "  -h, --help            mostra esta ajuda\n"
            "\n"
            "Use '-' como arquivo para ler da entrada padrão.\n",
            program, program, DEFAULT_TAPE_SIZE);
}

static char *read_stream(FILE *stream, size_t *length)
{
    size_t capacity = 4096;
    size_t used = 0;
    char *buffer = malloc(capacity);
    if (buffer == NULL) {
        return NULL;
    }

    int ch;
    while ((ch = fgetc(stream)) != EOF) {
        if (used + 1 >= capacity) {
            size_t next = capacity * 2;
            char *grown = realloc(buffer, next);
            if (grown == NULL) {
                free(buffer);
                return NULL;
            }
            buffer = grown;
            capacity = next;
        }
        buffer[used++] = (char)ch;
    }

    buffer[used] = '\0';
    *length = used;
    return buffer;
}

static bool parse_ull(const char *text, unsigned long long *value)
{
    if (text == NULL || *text == '\0') {
        return false;
    }
    char *end = NULL;
    unsigned long long parsed = strtoull(text, &end, 10);
    if (end == NULL || *end != '\0') {
        return false;
    }
    *value = parsed;
    return true;
}

int main(int argc, char **argv)
{
    const char *expression = NULL;
    const char *filename = NULL;
    unsigned long long tape_size = DEFAULT_TAPE_SIZE;
    unsigned long long max_steps = 0;
    bool verbose = false;

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];

        if (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0) {
            usage(stdout, argv[0]);
            return 0;
        } else if (strcmp(arg, "-e") == 0 || strcmp(arg, "--eval") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "erro: %s exige um valor\n", arg);
                return 2;
            }
            expression = argv[++i];
        } else if (strcmp(arg, "-m") == 0 || strcmp(arg, "--tape") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "erro: %s exige um valor\n", arg);
                return 2;
            }
            if (!parse_ull(argv[++i], &tape_size) || tape_size == 0 ||
                tape_size > (1ULL << 30)) {
                fprintf(stderr, "erro: tamanho de fita inválido\n");
                return 2;
            }
        } else if (strcmp(arg, "-s") == 0 || strcmp(arg, "--steps") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "erro: %s exige um valor\n", arg);
                return 2;
            }
            if (!parse_ull(argv[++i], &max_steps)) {
                fprintf(stderr, "erro: limite de passos inválido\n");
                return 2;
            }
        } else if (strcmp(arg, "-v") == 0 || strcmp(arg, "--verbose") == 0) {
            verbose = true;
        } else if (arg[0] == '-' && arg[1] != '\0') {
            fprintf(stderr, "erro: opção desconhecida: %s\n", arg);
            usage(stderr, argv[0]);
            return 2;
        } else if (filename != NULL) {
            fprintf(stderr, "erro: apenas um arquivo por execução\n");
            return 2;
        } else {
            filename = arg;
        }
    }

    if (expression != NULL && filename != NULL) {
        fprintf(stderr, "erro: use -e ou um arquivo, não os dois\n");
        return 2;
    }
    if (expression == NULL && filename == NULL) {
        usage(stderr, argv[0]);
        return 2;
    }

    char *raw = NULL;
    size_t raw_length = 0;

    if (expression != NULL) {
        raw_length = strlen(expression);
        raw = malloc(raw_length + 1);
        if (raw != NULL) {
            memcpy(raw, expression, raw_length + 1);
        }
    } else if (strcmp(filename, "-") == 0) {
        raw = read_stream(stdin, &raw_length);
    } else {
        FILE *file = fopen(filename, "rb");
        if (file == NULL) {
            perror(filename);
            return 2;
        }
        raw = read_stream(file, &raw_length);
        fclose(file);
    }

    if (raw == NULL) {
        fprintf(stderr, "erro: não foi possível ler o código\n");
        return 2;
    }

    /* Filtra apenas comandos Brainfuck. */
    char *code = malloc(raw_length + 1);
    if (code == NULL) {
        free(raw);
        fprintf(stderr, "erro: memória insuficiente\n");
        return 2;
    }

    size_t code_length = 0;
    for (size_t i = 0; i < raw_length; i++) {
        if (is_command(raw[i])) {
            code[code_length++] = raw[i];
        }
    }
    code[code_length] = '\0';
    free(raw);

    if (code_length == 0) {
        free(code);
        fprintf(stderr, "erro: nenhum comando Brainfuck encontrado\n");
        return 2;
    }

    /* Pré-compila os saltos de colchetes. */
    long *jump = malloc(code_length * sizeof(*jump));
    size_t *stack = malloc(code_length * sizeof(*stack));
    if (jump == NULL || stack == NULL) {
        free(code);
        free(jump);
        free(stack);
        fprintf(stderr, "erro: memória insuficiente\n");
        return 2;
    }

    for (size_t i = 0; i < code_length; i++) {
        jump[i] = -1;
    }

    size_t stack_size = 0;
    for (size_t i = 0; i < code_length; i++) {
        if (code[i] == '[') {
            stack[stack_size++] = i;
        } else if (code[i] == ']') {
            if (stack_size == 0) {
                fprintf(stderr, "erro: ']' sem '[' na posição %zu\n", i);
                free(code);
                free(jump);
                free(stack);
                return 2;
            }
            size_t open = stack[--stack_size];
            jump[open] = (long)i;
            jump[i] = (long)open;
        }
    }

    if (stack_size != 0) {
        fprintf(stderr, "erro: '[' sem ']' na posição %zu\n", stack[stack_size - 1]);
        free(code);
        free(jump);
        free(stack);
        return 2;
    }

    uint8_t *tape = calloc((size_t)tape_size, sizeof(*tape));
    if (tape == NULL) {
        free(code);
        free(jump);
        free(stack);
        fprintf(stderr, "erro: memória insuficiente para a fita\n");
        return 2;
    }

    size_t pointer = 0;
    size_t max_pointer = 0;
    unsigned long long steps = 0;
    size_t ip = 0;
    int status = 0;

    while (ip < code_length) {
        steps++;
        if (max_steps > 0 && steps > max_steps) {
            fprintf(stderr, "\nerro: limite de %llu passos excedido (loop infinito?)\n",
                    max_steps);
            status = 3;
            goto done;
        }

        switch (code[ip]) {
        case '>':
            if (pointer + 1 >= (size_t)tape_size) {
                fprintf(stderr, "\nerro: ponteiro passou do fim da fita\n");
                status = 2;
                goto done;
            }
            pointer++;
            if (pointer > max_pointer) {
                max_pointer = pointer;
            }
            break;

        case '<':
            if (pointer == 0) {
                fprintf(stderr, "\nerro: ponteiro antes do início da fita\n");
                status = 2;
                goto done;
            }
            pointer--;
            break;

        case '+':
            tape[pointer]++;
            break;

        case '-':
            tape[pointer]--;
            break;

        case '.':
            putchar(tape[pointer]);
            break;

        case ',':
            {
                int ch = getchar();
                tape[pointer] = (ch == EOF) ? 0 : (uint8_t)ch;
            }
            break;

        case '[':
            if (tape[pointer] == 0) {
                ip = (size_t)jump[ip];
            }
            break;

        case ']':
            if (tape[pointer] != 0) {
                ip = (size_t)jump[ip];
            }
            break;

        default:
            break;
        }

        ip++;
    }

done:
    fflush(stdout);

    if (verbose) {
        fprintf(stderr,
                "\n[bfi] %zu comandos · %llu passos · célula máxima %zu · fita %llu\n",
                code_length, steps, max_pointer, tape_size);
    }

    free(tape);
    free(jump);
    free(stack);
    free(code);
    return status;
}
