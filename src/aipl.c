#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STACK_MAX 1024
#define VAR_MAX 256
#define TOKEN_MAX 128

typedef struct {
    char name[32];
    long value;
    int used;
} Var;

typedef struct {
    long stack[STACK_MAX];
    int sp;
    Var vars[VAR_MAX];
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
    char *w = s;
    for (char *r = s; *r; r++) {
        if (!isspace((unsigned char)*r)) *w++ = *r;
    }
    *w = 0;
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
    if (strcmp(op, "lt") == 0) return push(vm, a < b);
    if (strcmp(op, "gt") == 0) return push(vm, a > b);
    fprintf(stderr, "unknown binop: %s\n", op);
    return 0;
}

static int exec_token(VM *vm, char *tok) {
    trim(tok);
    if (!tok[0]) return 1;

    if (strncmp(tok, "i,", 2) == 0) {
        return push(vm, strtol(tok + 2, NULL, 10));
    }
    if (strncmp(tok, "s,", 2) == 0) {
        long v;
        Var *var = var_find(vm, tok + 2, 1);
        if (!var || !pop(vm, &v)) return 0;
        var->value = v;
        return 1;
    }
    if (strncmp(tok, "g,", 2) == 0) {
        Var *var = var_find(vm, tok + 2, 0);
        if (!var) { fprintf(stderr, "undefined var: %s\n", tok + 2); return 0; }
        return push(vm, var->value);
    }
    if (strcmp(tok, "add") == 0 || strcmp(tok, "sub") == 0 || strcmp(tok, "mul") == 0 ||
        strcmp(tok, "div") == 0 || strcmp(tok, "mod") == 0 || strcmp(tok, "eq") == 0 ||
        strcmp(tok, "lt") == 0 || strcmp(tok, "gt") == 0) {
        return binop(vm, tok);
    }
    if (strcmp(tok, "dup") == 0) {
        long v;
        if (!pop(vm, &v)) return 0;
        return push(vm, v) && push(vm, v);
    }
    if (strcmp(tok, "drop") == 0) {
        long v;
        return pop(vm, &v);
    }
    if (strcmp(tok, "swap") == 0) {
        long a, b;
        if (!pop(vm, &a) || !pop(vm, &b)) return 0;
        return push(vm, a) && push(vm, b);
    }
    if (strcmp(tok, "out") == 0) {
        long v;
        if (!pop(vm, &v)) return 0;
        printf("%ld\n", v);
        return 1;
    }
    if (strcmp(tok, "dump") == 0) {
        printf("stack[%d]", vm->sp);
        for (int i = 0; i < vm->sp; i++) printf(" %ld", vm->stack[i]);
        printf("\n");
        return 1;
    }

    fprintf(stderr, "unknown token: %s\n", tok);
    return 0;
}

static int run(VM *vm, char *src) {
    strip_comments(src);
    char *save = NULL;
    int pos = 0;
    for (char *tok = strtok_r(src, ";\n", &save); tok; tok = strtok_r(NULL, ";\n", &save)) {
        pos++;
        if (!exec_token(vm, tok)) {
            fprintf(stderr, "failed at token %d: %s\n", pos, tok);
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
    VM vm;
    vm_init(&vm);
    int ok = run(&vm, src);
    free(src);
    return ok ? 0 : 1;
}
