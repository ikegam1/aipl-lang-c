#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STACK_MAX 1024
#define VAR_MAX 256
#define MEM_MAX 65536
#define TOKEN_MAX 8192
#define NAME_MAX_LEN 32

typedef struct {
    char name[NAME_MAX_LEN];
    long value;
    int used;
} Var;

typedef struct {
    char *tokens[TOKEN_MAX];
    int count;
} Program;

typedef struct {
    long stack[STACK_MAX];
    int sp;
    Var vars[VAR_MAX];
    long mem[MEM_MAX];
} VM;

static void vm_init(VM *vm) {
    memset(vm, 0, sizeof(*vm));
}

static int push(VM *vm, long v) {
    if (vm->sp >= STACK_MAX) {
        fprintf(stderr, "stack overflow\n");
        return 0;
    }
    vm->stack[vm->sp++] = v;
    return 1;
}

static int pop(VM *vm, long *out) {
    if (vm->sp <= 0) {
        fprintf(stderr, "stack underflow\n");
        return 0;
    }
    *out = vm->stack[--vm->sp];
    return 1;
}

static int mem_check(long addr) {
    if (addr < 0 || addr >= MEM_MAX) {
        fprintf(stderr, "memory address out of range: %ld\n", addr);
        return 0;
    }
    return 1;
}

static Var *var_find(VM *vm, const char *name, int create) {
    for (int i = 0; i < VAR_MAX; i++) {
        if (vm->vars[i].used && strcmp(vm->vars[i].name, name) == 0) return &vm->vars[i];
    }
    if (!create) return NULL;
    for (int i = 0; i < VAR_MAX; i++) {
        if (!vm->vars[i].used) {
            vm->vars[i].used = 1;
            snprintf(vm->vars[i].name, sizeof(vm->vars[i].name), "%s", name);
            vm->vars[i].value = 0;
            return &vm->vars[i];
        }
    }
    fprintf(stderr, "too many vars\n");
    return NULL;
}

static void strip_comments(char *src) {
    int comment = 0;
    for (char *p = src; *p; p++) {
        if (*p == '#') comment = 1;
        if (comment && *p != '\n') *p = ' ';
        if (*p == '\n') comment = 0;
    }
}

static void trim(char *s) {
    char *start = s;
    while (isspace((unsigned char)*start)) start++;
    if (start != s) memmove(s, start, strlen(start) + 1);

    size_t n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1])) s[--n] = 0;
}

static int parse_program(char *src, Program *p) {
    strip_comments(src);
    memset(p, 0, sizeof(*p));
    char *save = NULL;
    for (char *tok = strtok_r(src, ";\n", &save); tok; tok = strtok_r(NULL, ";\n", &save)) {
        trim(tok);
        if (!tok[0]) continue;
        if (p->count >= TOKEN_MAX) {
            fprintf(stderr, "too many tokens\n");
            return 0;
        }
        p->tokens[p->count++] = tok;
    }
    return 1;
}

static int find_label(Program *p, const char *name) {
    char needle[NAME_MAX_LEN + 3];
    snprintf(needle, sizeof(needle), "lb,%s", name);
    for (int i = 0; i < p->count; i++) {
        if (strcmp(p->tokens[i], needle) == 0) return i;
    }
    fprintf(stderr, "unknown label: %s\n", name);
    return -1;
}

static void emit_utf8(long cp) {
    if (cp < 0) return;
    if (cp <= 0x7F) {
        putchar((unsigned char)cp);
    } else if (cp <= 0x7FF) {
        putchar((unsigned char)(0xC0 | ((cp >> 6) & 0x1F)));
        putchar((unsigned char)(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        putchar((unsigned char)(0xE0 | ((cp >> 12) & 0x0F)));
        putchar((unsigned char)(0x80 | ((cp >> 6) & 0x3F)));
        putchar((unsigned char)(0x80 | (cp & 0x3F)));
    } else if (cp <= 0x10FFFF) {
        putchar((unsigned char)(0xF0 | ((cp >> 18) & 0x07)));
        putchar((unsigned char)(0x80 | ((cp >> 12) & 0x3F)));
        putchar((unsigned char)(0x80 | ((cp >> 6) & 0x3F)));
        putchar((unsigned char)(0x80 | (cp & 0x3F)));
    }
}

static int binop(VM *vm, const char *op) {
    long b, a;
    if (!pop(vm, &b) || !pop(vm, &a)) return 0;
    if (strcmp(op, "add") == 0) return push(vm, a + b);
    if (strcmp(op, "sub") == 0) return push(vm, a - b);
    if (strcmp(op, "mul") == 0) return push(vm, a * b);
    if (strcmp(op, "div") == 0) {
        if (b == 0) { fprintf(stderr, "division by zero\n"); return 0; }
        return push(vm, a / b);
    }
    if (strcmp(op, "mod") == 0) {
        if (b == 0) { fprintf(stderr, "mod by zero\n"); return 0; }
        return push(vm, a % b);
    }
    if (strcmp(op, "eq") == 0) return push(vm, a == b);
    if (strcmp(op, "ne") == 0) return push(vm, a != b);
    if (strcmp(op, "lt") == 0) return push(vm, a < b);
    if (strcmp(op, "le") == 0) return push(vm, a <= b);
    if (strcmp(op, "gt") == 0) return push(vm, a > b);
    if (strcmp(op, "ge") == 0) return push(vm, a >= b);
    if (strcmp(op, "and") == 0) return push(vm, a && b);
    if (strcmp(op, "or") == 0) return push(vm, a || b);
    fprintf(stderr, "unknown binop: %s\n", op);
    return 0;
}

static int exec_program(VM *vm, Program *p) {
    for (int ip = 0; ip < p->count; ip++) {
        char *tok = p->tokens[ip];

        if (strncmp(tok, "i,", 2) == 0) {
            if (!push(vm, strtol(tok + 2, NULL, 0))) return 0;
        } else if (strncmp(tok, "s,", 2) == 0) {
            long v;
            Var *var = var_find(vm, tok + 2, 1);
            if (!var || !pop(vm, &v)) return 0;
            var->value = v;
        } else if (strncmp(tok, "g,", 2) == 0) {
            Var *var = var_find(vm, tok + 2, 0);
            if (!var) { fprintf(stderr, "undefined var: %s\n", tok + 2); return 0; }
            if (!push(vm, var->value)) return 0;
        } else if (strcmp(tok, "mget") == 0) {
            long addr;
            if (!pop(vm, &addr) || !mem_check(addr)) return 0;
            if (!push(vm, vm->mem[addr])) return 0;
        } else if (strcmp(tok, "mset") == 0) {
            long value, addr;
            if (!pop(vm, &value) || !pop(vm, &addr) || !mem_check(addr)) return 0;
            vm->mem[addr] = value;
        } else if (strncmp(tok, "lb,", 3) == 0) {
            continue;
        } else if (strncmp(tok, "jmp,", 4) == 0) {
            int next = find_label(p, tok + 4);
            if (next < 0) return 0;
            ip = next;
        } else if (strncmp(tok, "jz,", 3) == 0) {
            long cond;
            if (!pop(vm, &cond)) return 0;
            if (cond == 0) {
                int next = find_label(p, tok + 3);
                if (next < 0) return 0;
                ip = next;
            }
        } else if (strncmp(tok, "jnz,", 4) == 0) {
            long cond;
            if (!pop(vm, &cond)) return 0;
            if (cond != 0) {
                int next = find_label(p, tok + 4);
                if (next < 0) return 0;
                ip = next;
            }
        } else if (strcmp(tok, "add") == 0 || strcmp(tok, "sub") == 0 || strcmp(tok, "mul") == 0 ||
                   strcmp(tok, "div") == 0 || strcmp(tok, "mod") == 0 || strcmp(tok, "eq") == 0 ||
                   strcmp(tok, "ne") == 0 || strcmp(tok, "lt") == 0 || strcmp(tok, "le") == 0 ||
                   strcmp(tok, "gt") == 0 || strcmp(tok, "ge") == 0 || strcmp(tok, "and") == 0 ||
                   strcmp(tok, "or") == 0) {
            if (!binop(vm, tok)) return 0;
        } else if (strcmp(tok, "not") == 0) {
            long v;
            if (!pop(vm, &v)) return 0;
            if (!push(vm, !v)) return 0;
        } else if (strcmp(tok, "dup") == 0) {
            long v;
            if (!pop(vm, &v)) return 0;
            if (!push(vm, v) || !push(vm, v)) return 0;
        } else if (strcmp(tok, "drop") == 0) {
            long v;
            if (!pop(vm, &v)) return 0;
        } else if (strcmp(tok, "swap") == 0) {
            long a, b;
            if (!pop(vm, &a) || !pop(vm, &b)) return 0;
            if (!push(vm, a) || !push(vm, b)) return 0;
        } else if (strcmp(tok, "out") == 0) {
            long v;
            if (!pop(vm, &v)) return 0;
            printf("%ld\n", v);
        } else if (strcmp(tok, "emit") == 0) {
            long v;
            if (!pop(vm, &v)) return 0;
            putchar((unsigned char)v);
        } else if (strcmp(tok, "uc") == 0) {
            long v;
            if (!pop(vm, &v)) return 0;
            emit_utf8(v);
        } else if (strcmp(tok, "nl") == 0) {
            putchar('\n');
        } else if (strcmp(tok, "dump") == 0) {
            printf("stack[%d]", vm->sp);
            for (int i = 0; i < vm->sp; i++) printf(" %ld", vm->stack[i]);
            printf("\n");
        } else {
            fprintf(stderr, "unknown token at %d: %s\n", ip + 1, tok);
            return 0;
        }
    }
    return 1;
}

static char *read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    rewind(f);
    char *buf = malloc((size_t)n + 1);
    if (!buf) { fclose(f); return NULL; }
    size_t got = fread(buf, 1, (size_t)n, f);
    buf[got] = 0;
    fclose(f);
    return buf;
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s file.aipl\n", argv[0]);
        return 2;
    }
    char *src = read_file(argv[1]);
    if (!src) { perror(argv[1]); return 1; }

    Program p;
    VM vm;
    vm_init(&vm);

    int ok = parse_program(src, &p) && exec_program(&vm, &p);
    free(src);
    return ok ? 0 : 1;
}
