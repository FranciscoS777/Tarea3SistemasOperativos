#ifndef DISCO_H
#define DISCO_H

#include <cstddef>
#include <string>
#include <vector>
using namespace std;
#include "tipos.h"

struct Archivo {
    int id;
    long tamanoKB;
    long bytes;
    long bloquesDatos;
    int inicio;
    double creadoEn;
    vector<int> datos;
    vector<int> indices;
};

enum EstadoAsignacion { ASIGNADO, SIN_ESPACIO, FRAGMENTADO };

struct ResultadoAcceso {
    long offset;
    long bloqueLogico;
    int bloqueFisico;
    int accesos;
    int accesosIndice;
    vector<int> recorrido;
};

struct ResumenUso {
    long usados;
    long libres;
    long bloquesDatos;
    long bloquesIndice;
    long bytesMetadatos;
    long bytesInternos;
};

struct Disco {
    Parametros parametros;
    long totalBloques;
    long bloqueBytes;
    long libres;
    int siguienteId;
    vector<int> dueno;
    vector<char> rol;
    vector<Archivo> archivos;

    explicit Disco(const Parametros &p);

    long bloquesNecesarios(long bytes, long &indices) const;
    EstadoAsignacion crearArchivo(long tamanoKB, double instante, Archivo &creado, long &necesarios);
    Archivo eliminarArchivo(size_t posicion);
    ResultadoAcceso acceder(const Archivo &a, long offset) const;

    long mayorHueco() const;
    long cantidadHuecos() const;
    double fragmentacionExterna() const;
    ResumenUso resumen() const;
    bool verificarIntegridad(string &motivo) const;
    string mapa(int ancho) const;

private:
    long buscarHueco(long n) const;
    vector<int> tomarLibres(long n) const;
};

string formatearBloques(const vector<int> &bloques, size_t maxTramos);

#endif
