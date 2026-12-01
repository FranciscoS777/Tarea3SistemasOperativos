#include "entrada.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <string>

using namespace std;

static string recortar(const string &texto) {
    size_t inicio = 0;
    size_t fin = texto.size();
    while (inicio < fin && isspace((unsigned char)texto[inicio])) inicio++;
    while (fin > inicio && isspace((unsigned char)texto[fin - 1])) fin--;
    return texto.substr(inicio, fin - inicio);
}

static bool convertirEntero(const string &texto, long &valor) {
    if (texto.empty() || texto.size() > 18) return false;
    for (size_t i = 0; i < texto.size(); i++) {
        if (!isdigit((unsigned char)texto[i])) return false;
    }
    valor = strtol(texto.c_str(), nullptr, 10);
    return true;
}

static bool convertirMecanismo(const string &texto, Mecanismo &m) {
    string t;
    for (size_t i = 0; i < texto.size(); i++) t += (char)tolower((unsigned char)texto[i]);
    if (t == "contigua" || t == "1") {
        m = CONTIGUA;
        return true;
    }
    if (t == "enlazada" || t == "2") {
        m = ENLAZADA;
        return true;
    }
    if (t == "indexada" || t == "3") {
        m = INDEXADA;
        return true;
    }
    return false;
}

static string errorDisco(long mb) {
    if (mb < 1 || mb > MAX_DISCO_MB) {
        return "el disco debe medir entre 1 y " + to_string(MAX_DISCO_MB) + " MB";
    }
    return "";
}

static string errorBloque(long discoMB, long bloqueKB) {
    if (bloqueKB < 1 || bloqueKB > MAX_BLOQUE_KB) {
        return "el bloque debe medir entre 1 y " + to_string(MAX_BLOQUE_KB) + " KB";
    }
    long discoKB = discoMB * 1024;
    if (bloqueKB > discoKB) {
        return "el bloque no puede ser mayor que el disco";
    }
    long bloques = discoKB / bloqueKB;
    if (bloques < 4) {
        return "el disco debe tener al menos 4 bloques";
    }
    if (bloques > MAX_BLOQUES) {
        return "el disco tendria " + to_string(bloques) + " bloques y el maximo permitido es " +
               to_string(MAX_BLOQUES) + "; use un bloque mas grande o un disco mas chico";
    }
    return "";
}

static string errorMinimo(long discoMB, long minKB) {
    if (minKB < 1) {
        return "el tamano minimo debe ser al menos 1 KB";
    }
    if (minKB > discoMB * 1024) {
        return "el tamano minimo no puede superar el tamano del disco";
    }
    return "";
}

static string errorMaximo(long discoMB, long minKB, long maxKB) {
    if (maxKB < minKB) {
        return "el tamano maximo no puede ser menor que el minimo (" + to_string(minKB) + " KB)";
    }
    if (maxKB > discoMB * 1024) {
        return "el tamano maximo no puede superar el tamano del disco";
    }
    return "";
}

static bool leerLinea(const string &mensaje, string &linea) {
    cout << mensaje << flush;
    if (!getline(cin, linea)) {
        cerr << "\nSe termino la entrada antes de completar los parametros.\n";
        return false;
    }
    linea = recortar(linea);
    return true;
}

static bool pedirNumero(const string &mensaje, long &valor, function<string(long)> validar) {
    string linea;
    while (true) {
        if (!leerLinea(mensaje, linea)) return false;
        string error;
        long leido = 0;
        if (!convertirEntero(linea, leido)) {
            error = "ingrese un numero entero positivo, solo con digitos";
        } else {
            error = validar(leido);
        }
        if (error.empty()) {
            valor = leido;
            return true;
        }
        cout << "  Error: " << error << ". Intente de nuevo.\n";
    }
}

static bool pedirMecanismo(Mecanismo &m) {
    string linea;
    while (true) {
        if (!leerLinea("Mecanismo de asignacion (contigua, enlazada o indexada): ", linea)) return false;
        if (convertirMecanismo(linea, m)) return true;
        cout << "  Error: escriba contigua, enlazada o indexada (o 1, 2, 3). Intente de nuevo.\n";
    }
}

static bool desdeArgumentos(char *argv[], Parametros &p) {
    long valor = 0;
    string error;

    if (!convertirEntero(argv[1], valor)) error = "ingrese un numero entero positivo";
    else error = errorDisco(valor);
    if (!error.empty()) {
        cerr << "Error en el tamano del disco: " << error << "\n";
        return false;
    }
    p.discoMB = valor;

    if (!convertirEntero(argv[2], valor)) error = "ingrese un numero entero positivo";
    else error = errorBloque(p.discoMB, valor);
    if (!error.empty()) {
        cerr << "Error en el tamano del bloque: " << error << "\n";
        return false;
    }
    p.bloqueKB = valor;

    if (!convertirMecanismo(argv[3], p.mecanismo)) {
        cerr << "Error en el mecanismo: use contigua, enlazada o indexada\n";
        return false;
    }

    if (!convertirEntero(argv[4], valor)) error = "ingrese un numero entero positivo";
    else error = errorMinimo(p.discoMB, valor);
    if (!error.empty()) {
        cerr << "Error en el tamano minimo de archivo: " << error << "\n";
        return false;
    }
    p.minKB = valor;

    if (!convertirEntero(argv[5], valor)) error = "ingrese un numero entero positivo";
    else error = errorMaximo(p.discoMB, p.minKB, valor);
    if (!error.empty()) {
        cerr << "Error en el tamano maximo de archivo: " << error << "\n";
        return false;
    }
    p.maxKB = valor;
    return true;
}

bool obtenerParametros(int argc, char *argv[], Parametros &p) {
    if (argc == 6) return desdeArgumentos(argv, p);
    if (argc != 1) {
        cerr << "Uso: " << argv[0] << " [discoMB bloqueKB mecanismo minKB maxKB]\n";
        cerr << "Sin argumentos los parametros se piden por teclado.\n";
        return false;
    }

    cout << "Simulador de asignacion de archivos\n";
    if (!pedirNumero("Tamano del disco en MB: ", p.discoMB, errorDisco)) return false;

    long discoMB = p.discoMB;
    if (!pedirNumero("Tamano de cada bloque en KB: ", p.bloqueKB,
                     [discoMB](long v) { return errorBloque(discoMB, v); })) return false;

    if (!pedirMecanismo(p.mecanismo)) return false;

    if (!pedirNumero("Tamano minimo de los archivos en KB: ", p.minKB,
                     [discoMB](long v) { return errorMinimo(discoMB, v); })) return false;

    long minKB = p.minKB;
    if (!pedirNumero("Tamano maximo de los archivos en KB: ", p.maxKB,
                     [discoMB, minKB](long v) { return errorMaximo(discoMB, minKB, v); })) return false;
    return true;
}
