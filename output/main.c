#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* ====================================================================
   PARTE 1 – ARBOL BINARIO PARA EXPRESIONES REGULARES
   ==================================================================== */

typedef struct Node {
    char type;              /* '|', '.', '*' o simbolo (letra/digito/E) */
    struct Node *left;
    struct Node *right;
} Node;

Node* createLeaf(char symbol) {
    Node* n = (Node*)malloc(sizeof(Node));
    if (!n) { perror("malloc"); exit(1); }
    n->type = symbol;
    n->left = n->right = NULL;
    return n;
}

Node* createOperator(char op, Node* left, Node* right) {
    Node* n = (Node*)malloc(sizeof(Node));
    if (!n) { perror("malloc"); exit(1); }
    n->type = op;
    n->left = left;
    n->right = right;
    return n;
}

void freeTree(Node* root) {
    if (!root) return;
    freeTree(root->left);
    freeTree(root->right);
    free(root);
}

/* ====================================================================
   PARTE 2 – SALIDA DOT PARA EL ARBOL
   ==================================================================== */

void generateDotTree(Node* root, FILE* out, int* nextId) {
    if (!root) return;
    int myId = (*nextId)++;
    fprintf(out, "  N%d[label=\"%c\"];\n", myId,
            root->type == 'E' ? 'E' : root->type);
    if (root->left) {
        int leftId = *nextId;
        generateDotTree(root->left, out, nextId);
        fprintf(out, "  N%d -> N%d;\n", myId, leftId);
    }
    if (root->right) {
        int rightId = *nextId;
        generateDotTree(root->right, out, nextId);
        fprintf(out, "  N%d -> N%d;\n", myId, rightId);
    }
}

void exportDotTree(Node* root, const char* filename) {
    FILE* out = fopen(filename, "w");
    if (!out) { perror("fopen"); return; }
    fprintf(out, "digraph G {\n");
    int id = 0;
    generateDotTree(root, out, &id);
    fprintf(out, "}\n");
    fclose(out);
    printf("Archivo DOT del arbol generado: %s\n", filename);
}

/* ====================================================================
   PARTE 3 – AUTOMATAS FINITOS NO DETERMINISTICOS (AFN)
   ==================================================================== */

typedef struct Transicion {
    char simbolo;               /* 'e' para epsilon, o caracter del alfabeto */
    struct Estado* destino;
    struct Transicion* sig;
} Transicion;

typedef struct Estado {
    int id;
    Transicion* transiciones;
} Estado;

typedef struct AFN {
    Estado* inicio;
    Estado* fin;
} AFN;

static int nextEstadoId = 0;
static Estado** tablaEstados = NULL;
static int maxEstados = 0;

Estado* crearEstado() {
    Estado* e = (Estado*)malloc(sizeof(Estado));
    if (!e) { perror("malloc"); exit(1); }
    e->id = nextEstadoId++;
    e->transiciones = NULL;
    /* Registrar en tabla global para acceso por id */
    if (e->id >= maxEstados) {
        int nuevoMax = e->id + 10;
        tablaEstados = (Estado**)realloc(tablaEstados, nuevoMax * sizeof(Estado*));
        if (!tablaEstados) { perror("realloc"); exit(1); }
        for (int i = maxEstados; i < nuevoMax; i++) tablaEstados[i] = NULL;
        maxEstados = nuevoMax;
    }
    tablaEstados[e->id] = e;
    return e;
}

void agregarTransicion(Estado* origen, char simbolo, Estado* destino) {
    Transicion* t = (Transicion*)malloc(sizeof(Transicion));
    if (!t) { perror("malloc"); exit(1); }
    t->simbolo = simbolo;
    t->destino = destino;
    t->sig = origen->transiciones;
    origen->transiciones = t;
}

void liberarTransiciones(Transicion* t) {
    while (t) {
        Transicion* aux = t;
        t = t->sig;
        free(aux);
    }
}

void liberarEstado(Estado* e) {
    if (!e) return;
    liberarTransiciones(e->transiciones);
    free(e);
}

void liberarAFN(AFN* afn) {
    if (!afn) return;
    liberarEstado(afn->inicio);
    liberarEstado(afn->fin);
    free(afn);
}

/* ----- 3a – Salida DOT para AFN ----- */
static void generarDotAFNRec(Estado* e, FILE* out, int* visitados, int numEstados) {
    if (!e || e->id >= numEstados || visitados[e->id]) return;
    visitados[e->id] = 1;

    Transicion* t = e->transiciones;
    while (t) {
        fprintf(out, "  q%d -> q%d [label=\"%c\"];\n",
                e->id, t->destino->id, t->simbolo == 'e' ? 'E' : t->simbolo);
        generarDotAFNRec(t->destino, out, visitados, numEstados);
        t = t->sig;
    }
}

void exportDotAFN(AFN* afn, const char* filename) {
    if (!afn) return;
    FILE* out = fopen(filename, "w");
    if (!out) { perror("fopen"); return; }

    fprintf(out, "digraph {\n");
    fprintf(out, "  inic[shape=point];\n");
    fprintf(out, "  inic->q%d;\n", afn->inicio->id);
    fprintf(out, "  q%d[shape=doublecircle];\n", afn->fin->id);

    int numEstados = nextEstadoId;
    int* visitados = (int*)calloc(numEstados, sizeof(int));
    if (!visitados) { perror("calloc"); exit(1); }
    generarDotAFNRec(afn->inicio, out, visitados, numEstados);
    free(visitados);

    fprintf(out, "}\n");
    fclose(out);
    printf("Archivo DOT del AFN generado: %s\n", filename);
}

/* ----- 3b – Union ----- */
AFN* unionAFN(AFN* A, AFN* B) {
    AFN* nuevo = (AFN*)malloc(sizeof(AFN));
    if (!nuevo) { perror("malloc"); exit(1); }

    Estado* nuevoInicio = crearEstado();
    Estado* nuevoFin = crearEstado();

    agregarTransicion(nuevoInicio, 'e', A->inicio);
    agregarTransicion(nuevoInicio, 'e', B->inicio);
    agregarTransicion(A->fin, 'e', nuevoFin);
    agregarTransicion(B->fin, 'e', nuevoFin);

    nuevo->inicio = nuevoInicio;
    nuevo->fin = nuevoFin;
    return nuevo;
}

/* ----- 3c – Concatenacion ----- */
AFN* concatAFN(AFN* A, AFN* B) {
    agregarTransicion(A->fin, 'e', B->inicio);
    AFN* nuevo = (AFN*)malloc(sizeof(AFN));
    if (!nuevo) { perror("malloc"); exit(1); }
    nuevo->inicio = A->inicio;
    nuevo->fin = B->fin;
    return nuevo;
}

/* ----- 3d – Clausura de Kleene ----- */
AFN* kleeneAFN(AFN* A) {
    AFN* nuevo = (AFN*)malloc(sizeof(AFN));
    if (!nuevo) { perror("malloc"); exit(1); }

    Estado* nuevoInicio = crearEstado();
    Estado* nuevoFin = crearEstado();

    agregarTransicion(nuevoInicio, 'e', A->inicio);
    agregarTransicion(nuevoInicio, 'e', nuevoFin);
    agregarTransicion(A->fin, 'e', A->inicio);
    agregarTransicion(A->fin, 'e', nuevoFin);

    nuevo->inicio = nuevoInicio;
    nuevo->fin = nuevoFin;
    return nuevo;
}

/* ====================================================================
   PARTE 4 – ALGORITMO DE THOMPSON (ER -> AFN)
   ==================================================================== */

AFN* thompson(Node* root) {
    if (!root) return NULL;

    switch (root->type) {
        case '|': {
            AFN* left = thompson(root->left);
            AFN* right = thompson(root->right);
            AFN* result = unionAFN(left, right);
            free(left);
            free(right);
            return result;
        }
        case '.': {
            AFN* left = thompson(root->left);
            AFN* right = thompson(root->right);
            AFN* result = concatAFN(left, right);
            free(left);
            free(right);
            return result;
        }
        case '*': {
            AFN* base = thompson(root->left);
            AFN* result = kleeneAFN(base);
            free(base);
            return result;
        }
        default: {
            /* Simbolo (incluye 'E' para lambda) */
            AFN* afn = (AFN*)malloc(sizeof(AFN));
            if (!afn) { perror("malloc"); exit(1); }
            Estado* ini = crearEstado();
            Estado* fin = crearEstado();
            agregarTransicion(ini, root->type, fin);
            afn->inicio = ini;
            afn->fin = fin;
            return afn;
        }
    }
}

/* ====================================================================
   PARTE 5 – CONVERSION AFN -> AFD (ALGORITMO DE SUBCONJUNTOS)
   ==================================================================== */

typedef struct Conjunto {
    int* elementos;
    int tam;
} Conjunto;

Conjunto* crearConjunto() {
    Conjunto* c = (Conjunto*)malloc(sizeof(Conjunto));
    if (!c) { perror("malloc"); exit(1); }
    c->elementos = NULL;
    c->tam = 0;
    return c;
}

void liberarConjunto(Conjunto* c) {
    if (c) {
        free(c->elementos);
        free(c);
    }
}

void agregarElemento(Conjunto* c, int id) {
    for (int i = 0; i < c->tam; i++) {
        if (c->elementos[i] == id) return;
    }
    c->elementos = (int*)realloc(c->elementos, (c->tam + 1) * sizeof(int));
    if (!c->elementos) { perror("realloc"); exit(1); }
    c->elementos[c->tam++] = id;
}

int conjuntosIguales(Conjunto* a, Conjunto* b) {
    if (a->tam != b->tam) return 0;
    for (int i = 0; i < a->tam; i++) {
        int encontrado = 0;
        for (int j = 0; j < b->tam; j++) {
            if (a->elementos[i] == b->elementos[j]) { encontrado = 1; break; }
        }
        if (!encontrado) return 0;
    }
    return 1;
}

/* Epsilon-clausura de un estado */
void epsClausuraEstado(Estado* e, Conjunto* c) {
    if (!e) return;
    agregarElemento(c, e->id);
    Transicion* t = e->transiciones;
    while (t) {
        if (t->simbolo == 'e') {
            int yaVisitado = 0;
            for (int i = 0; i < c->tam; i++) {
                if (c->elementos[i] == t->destino->id) { yaVisitado = 1; break; }
            }
            if (!yaVisitado) {
                epsClausuraEstado(t->destino, c);
            }
        }
        t = t->sig;
    }
}

Conjunto* epsClausuraConjunto(Conjunto* c) {
    Conjunto* resultado = crearConjunto();
    for (int i = 0; i < c->tam; i++) {
        Estado* e = tablaEstados[c->elementos[i]];
        if (e) epsClausuraEstado(e, resultado);
    }
    return resultado;
}

/* Mover: destinos con un simbolo dado */
Conjunto* mover(Conjunto* c, char simbolo) {
    Conjunto* destinos = crearConjunto();
    for (int i = 0; i < c->tam; i++) {
        Estado* e = tablaEstados[c->elementos[i]];
        if (!e) continue;
        Transicion* t = e->transiciones;
        while (t) {
            if (t->simbolo == simbolo) {
                agregarElemento(destinos, t->destino->id);
            }
            t = t->sig;
        }
    }
    return destinos;
}

/* Estructura AFD */
typedef struct AFD {
    int numEstados;
    Conjunto** conjuntos;
    int** transiciones;
    char* simbolos;
    int numSimbolos;
    int inicio;
    int* finales;
} AFD;

/* Obtener simbolos (no epsilon) del AFN */
char* obtenerSimbolos(AFN* afn, int* numSimbolos) {
    int presente[256] = {0};
    int count = 0;
    for (int i = 0; i < nextEstadoId; i++) {
        Estado* e = tablaEstados[i];
        if (!e) continue;
        Transicion* t = e->transiciones;
        while (t) {
            if (t->simbolo != 'e' && !presente[(unsigned char)t->simbolo]) {
                presente[(unsigned char)t->simbolo] = 1;
                count++;
            }
            t = t->sig;
        }
    }
    char* simbolos = (char*)malloc(count * sizeof(char));
    if (!simbolos) { perror("malloc"); exit(1); }
    int idx = 0;
    for (int c = 0; c < 256; c++) {
        if (presente[c]) simbolos[idx++] = (char)c;
    }
    *numSimbolos = count;
    return simbolos;
}

int buscarConjunto(Conjunto** lista, int num, Conjunto* c) {
    for (int i = 0; i < num; i++) {
        if (conjuntosIguales(lista[i], c)) return i;
    }
    return -1;
}

AFD* afnToAFD(AFN* afn) {
    if (!afn) return NULL;

    int numSimbolos;
    char* simbolos = obtenerSimbolos(afn, &numSimbolos);

    AFD* afd = (AFD*)malloc(sizeof(AFD));
    if (!afd) { perror("malloc"); exit(1); }
    afd->numSimbolos = numSimbolos;
    afd->simbolos = simbolos;
    afd->numEstados = 0;
    afd->conjuntos = NULL;
    afd->transiciones = NULL;
    afd->finales = NULL;

    /* Estado inicial: clausura del inicio del AFN */
    Conjunto* inicial = crearConjunto();
    agregarElemento(inicial, afn->inicio->id);
    Conjunto* clausuraIni = epsClausuraConjunto(inicial);
    liberarConjunto(inicial);

    afd->conjuntos = (Conjunto**)malloc(sizeof(Conjunto*));
    afd->conjuntos[0] = clausuraIni;
    afd->numEstados = 1;
    afd->inicio = 0;
    afd->finales = (int*)calloc(1, sizeof(int));
    if (!afd->finales) { perror("calloc"); exit(1); }
    for (int i = 0; i < clausuraIni->tam; i++) {
        if (clausuraIni->elementos[i] == afn->fin->id) {
            afd->finales[0] = 1;
            break;
        }
    }

    afd->transiciones = NULL;

    int marcados = 0;
    while (marcados < afd->numEstados) {
        Conjunto* actual = afd->conjuntos[marcados];
        for (int s = 0; s < numSimbolos; s++) {
            char sym = simbolos[s];
            Conjunto* dest = mover(actual, sym);
            Conjunto* clausuraDest = epsClausuraConjunto(dest);
            liberarConjunto(dest);

            int idx = buscarConjunto(afd->conjuntos, afd->numEstados, clausuraDest);
            if (idx == -1) {
                idx = afd->numEstados;
                afd->conjuntos = (Conjunto**)realloc(afd->conjuntos, (afd->numEstados + 1) * sizeof(Conjunto*));
                if (!afd->conjuntos) { perror("realloc"); exit(1); }
                afd->conjuntos[idx] = clausuraDest;
                afd->numEstados++;

                afd->finales = (int*)realloc(afd->finales, afd->numEstados * sizeof(int));
                if (!afd->finales) { perror("realloc"); exit(1); }
                afd->finales[idx] = 0;
                for (int i = 0; i < clausuraDest->tam; i++) {
                    if (clausuraDest->elementos[i] == afn->fin->id) {
                        afd->finales[idx] = 1;
                        break;
                    }
                }

                afd->transiciones = (int**)realloc(afd->transiciones, afd->numEstados * sizeof(int*));
                if (!afd->transiciones) { perror("realloc"); exit(1); }
                afd->transiciones[afd->numEstados - 1] = (int*)malloc(numSimbolos * sizeof(int));
                if (!afd->transiciones[afd->numEstados - 1]) { perror("malloc"); exit(1); }
                for (int k = 0; k < numSimbolos; k++) {
                    afd->transiciones[afd->numEstados - 1][k] = -1;
                }
            } else {
                liberarConjunto(clausuraDest);
            }
            if (afd->transiciones[marcados] == NULL) {
                afd->transiciones[marcados] = (int*)malloc(numSimbolos * sizeof(int));
                if (!afd->transiciones[marcados]) { perror("malloc"); exit(1); }
                for (int k = 0; k < numSimbolos; k++) {
                    afd->transiciones[marcados][k] = -1;
                }
            }
            afd->transiciones[marcados][s] = idx;
        }
        marcados++;
    }

    return afd;
}

/* ----- Salida DOT para AFD ----- */
void exportDotAFD(AFD* afd, const char* filename) {
    if (!afd) return;
    FILE* out = fopen(filename, "w");
    if (!out) { perror("fopen"); return; }

    fprintf(out, "digraph {\n");
    fprintf(out, "  inic[shape=point];\n");
    fprintf(out, "  inic->D%d;\n", afd->inicio);

    for (int i = 0; i < afd->numEstados; i++) {
        if (afd->finales[i]) {
            fprintf(out, "  D%d[shape=doublecircle];\n", i);
        } else {
            fprintf(out, "  D%d[shape=circle];\n", i);
        }
        for (int s = 0; s < afd->numSimbolos; s++) {
            int dest = afd->transiciones[i][s];
            if (dest != -1) {
                fprintf(out, "  D%d -> D%d [label=\"%c\"];\n", i, dest, afd->simbolos[s]);
            }
        }
    }

    fprintf(out, "}\n");
    fclose(out);
    printf("Archivo DOT del AFD generado: %s\n", filename);
}

void liberarAFD(AFD* afd) {
    if (!afd) return;
    for (int i = 0; i < afd->numEstados; i++) {
        liberarConjunto(afd->conjuntos[i]);
        free(afd->transiciones[i]);
    }
    free(afd->conjuntos);
    free(afd->transiciones);
    free(afd->finales);
    free(afd->simbolos);
    free(afd);
}

/* ====================================================================
   PARTE 6 – PARSER LL(1) (segun gramatica del enunciado)
   ==================================================================== */

static const char* cursor;

static Node* E();
static Node* T();
static Node* F();
static Node* P();
static Node* aplicarEstrellas(Node* base);

static Node* aplicarEstrellas(Node* base) {
    while (*cursor == '*') {
        cursor++;
        base = createOperator('*', base, NULL);
    }
    return base;
}

static Node* P() {
    if (*cursor == '(') {
        cursor++;
        Node* inside = E();
        if (*cursor == ')') cursor++;
        return inside;
    }
    if (islower(*cursor) || isdigit(*cursor) || *cursor == 'E') {
        Node* leaf = createLeaf(*cursor);
        cursor++;
        return leaf;
    }
    return NULL;
}

static Node* F() {
    Node* base = P();
    if (!base) return NULL;
    return aplicarEstrellas(base);
}

static Node* Tdash(Node* left) {
    /* Concatenacion explicita con '.' */
    if (*cursor == '.') {
        cursor++;
        Node* right = F();
        if (!right) return left;
        Node* concat = createOperator('.', left, right);
        return Tdash(concat);
    }
    /* Concatenacion implicita: si el siguiente caracter es un factor (letra, digito, '(' o 'E') */
    if (islower(*cursor) || isdigit(*cursor) || *cursor == '(' || *cursor == 'E') {
        Node* right = F();   /* parsea el factor */
        if (!right) return left;
        Node* concat = createOperator('.', left, right);
        return Tdash(concat);
    }
    return left;
}

static Node* T() {
    Node* left = F();
    if (!left) return NULL;
    return Tdash(left);
}

static Node* Edash(Node* left) {
    if (*cursor == '|') {
        cursor++;
        Node* right = T();
        if (!right) return left;
        Node* unionNode = createOperator('|', left, right);
        return Edash(unionNode);
    }
    return left;
}

static Node* E() {
    Node* left = T();
    if (!left) return NULL;
    return Edash(left);
}

Node* parseER(const char* input) {
    cursor = input;
    Node* root = E();
    if (*cursor != '\0') {
        freeTree(root);
        return NULL;
    }
    return root;
}

/* ====================================================================
   PARTE 7 – FUNCION ITERATIVA DE ACEPTACION PARA AFD
   ==================================================================== */

int aceptaAFD(AFD* afd, const char* cadena) {
    if (!afd) return 0;
    int estado = afd->inicio;
    for (const char* p = cadena; *p; p++) {
        char c = *p;
        /* Buscar el simbolo en el alfabeto del AFD */
        int idx = -1;
        for (int i = 0; i < afd->numSimbolos; i++) {
            if (afd->simbolos[i] == c) {
                idx = i;
                break;
            }
        }
        if (idx == -1) return 0;  /* simbolo no pertenece al alfabeto */
        int sig = afd->transiciones[estado][idx];
        if (sig == -1) return 0;
        estado = sig;
    }
    return afd->finales[estado];
}

/* ====================================================================
   PARTE 8 – FUNCION minigrep (busca subcadena que coincida con la ER)
   ==================================================================== */

/* Funcion auxiliar: reconoce desde una posicion dada, retorna nueva posicion o -1 */
static int reconoceDesde(AFD* afd, const char* cadena, int pos) {
    if (!afd) return -1;
    int estado = afd->inicio;
    int longitud = (int)strlen(cadena);
    for (int i = pos; i < longitud; i++) {
        char c = cadena[i];
        int idx = -1;
        for (int j = 0; j < afd->numSimbolos; j++) {
            if (afd->simbolos[j] == c) {
                idx = j;
                break;
            }
        }
        if (idx == -1) break;  /* si el simbolo no esta en el alfabeto, no puede continuar */
        int sig = afd->transiciones[estado][idx];
        if (sig == -1) break;
        estado = sig;
        if (afd->finales[estado]) {
            /* Retornamos la posicion siguiente al ultimo caracter consumido */
            return i + 1;
        }
    }
    /* Tambien verificar si la cadena vacia es aceptada (desde pos) */
    if (afd->finales[estado]) return pos;
    return -1;
}

int minigrep(const char* er, const char* linea) {
    /* 1. Parsear la ER a AST */
    Node* ast = parseER(er);
    if (!ast) {
        fprintf(stderr, "Error al parsear la ER en minigrep\n");
        return 0;
    }

    /* 2. Construir AFN con Thompson */
    AFN* afn = thompson(ast);
    freeTree(ast);
    if (!afn) return 0;

    /* 3. Convertir AFN a AFD */
    AFD* afd = afnToAFD(afn);
    liberarAFN(afn);
    if (!afd) return 0;

    /* 4. Probar desde cada posicion de la linea */
    int len = (int)strlen(linea);
    for (int i = 0; i <= len; i++) {
        int fin = reconoceDesde(afd, linea, i);
        if (fin != -1 && fin > i) {
            liberarAFD(afd);
            return 1;
        }
    }

    liberarAFD(afd);
    return 0;
}

/* ====================================================================
   MAIN – DEMOSTRACION COMPLETA
   ==================================================================== */

int main() {
    char input[256];
    printf("Ingrese la expresion regular (ej: a.b|a.b* o ab|ab*): ");
    if (!fgets(input, sizeof(input), stdin)) return 1;
    input[strcspn(input, "\n")] = '\0';

    /* 1. Construir AST usando el parser LL(1) */
    Node* ast = parseER(input);
    if (!ast) {
        fprintf(stderr, "Error al parsear la expresion.\n");
        return 1;
    }

    /* 2. Generar DOT del arbol */
    exportDotTree(ast, "arbol.dot");

    /* 3. Aplicar Thompson */
    AFN* afn = thompson(ast);
    freeTree(ast);
    if (!afn) {
        fprintf(stderr, "Error al construir el AFN.\n");
        return 1;
    }

    /* 4. Generar DOT del AFN */
    exportDotAFN(afn, "afn.dot");

    /* 5. Convertir a AFD */
    AFD* afd = afnToAFD(afn);
    liberarAFN(afn);
    if (!afd) {
        fprintf(stderr, "Error al convertir a AFD.\n");
        return 1;
    }

    /* 6. Generar DOT del AFD */
    exportDotAFD(afd, "afd.dot");

    printf("\nAFN construido con %d estados.\n", nextEstadoId);
    printf("AFD construido con %d estados.\n", afd->numEstados);

    /* ----- Punto 7: Probar aceptacion de cadenas ----- */
    printf("\n=== PUNTO 7: ACEPTACION DE CADENAS ===\n");
    char cadena[256];
    printf("Ingrese una cadena para probar el AFD (o ENTER para saltar): ");
    if (fgets(cadena, sizeof(cadena), stdin)) {
        cadena[strcspn(cadena, "\n")] = '\0';
        if (strlen(cadena) > 0) {
            int res = aceptaAFD(afd, cadena);
            printf("Cadena \"%s\" %s aceptada.\n", cadena, res ? "SI" : "NO");
        }
    }

    /* ----- Punto 8: minigrep ----- */
    printf("\n=== PUNTO 8: MINIGREP ===\n");
    char linea[512];
    printf("Ingrese una linea de texto para buscar coincidencia: ");
    if (fgets(linea, sizeof(linea), stdin)) {
        linea[strcspn(linea, "\n")] = '\0';
        if (strlen(linea) > 0) {
            int encontrado = minigrep(input, linea);
            printf("Coincidencia? %s\n", encontrado ? "SI" : "NO");
        }
    }

    /* Liberar AFD */
    liberarAFD(afd);

    return 0;
}