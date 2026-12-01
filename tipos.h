#ifndef TIPOS_H
#define TIPOS_H

enum Mecanismo { CONTIGUA, ENLAZADA, INDEXADA };

const int TAM_PUNTERO = 4;
const long MAX_BLOQUES = 4000000;
const long MAX_DISCO_MB = 1048576;
const long MAX_BLOQUE_KB = 1024;

struct Parametros {
    long discoMB;
    long bloqueKB;
    Mecanismo mecanismo;
    long minKB;
    long maxKB;
};

inline const char *nombreMecanismo(Mecanismo m) {
    if (m == CONTIGUA) return "contigua";
    if (m == ENLAZADA) return "enlazada";
    return "indexada";
}

#endif
