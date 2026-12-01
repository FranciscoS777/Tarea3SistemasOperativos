#include "disco.h"

#include <cstdio>

static long divisionArriba(long a, long b) {
    return (a + b - 1) / b;
}

Disco::Disco(const Parametros &p) {
    parametros = p;
    bloqueBytes = p.bloqueKB * 1024;
    totalBloques = (p.discoMB * 1024) / p.bloqueKB;
    libres = totalBloques;
    siguienteId = 1;
    dueno.assign(totalBloques, -1);
    rol.assign(totalBloques, '.');
}

long Disco::bloquesNecesarios(long bytes, long &indices) const {
    indices = 0;
    if (parametros.mecanismo == ENLAZADA) {
        long util = bloqueBytes - TAM_PUNTERO;
        return divisionArriba(bytes, util);
    }
    long datos = divisionArriba(bytes, bloqueBytes);
    if (parametros.mecanismo == INDEXADA) {
        long porIndice = bloqueBytes / TAM_PUNTERO - 1;
        indices = divisionArriba(datos, porIndice);
    }
    return datos;
}

long Disco::buscarHueco(long n) const {
    long corrida = 0;
    for (long i = 0; i < totalBloques; i++) {
        if (dueno[i] == -1) {
            corrida++;
            if (corrida == n) return i - n + 1;
        } else {
            corrida = 0;
        }
    }
    return -1;
}

vector<int> Disco::tomarLibres(long n) const {
    vector<int> tomados;
    tomados.reserve(n);
    for (long i = 0; i < totalBloques && (long)tomados.size() < n; i++) {
        if (dueno[i] == -1) tomados.push_back((int)i);
    }
    return tomados;
}

EstadoAsignacion Disco::crearArchivo(long tamanoKB, double instante, Archivo &creado, long &necesarios) {
    Archivo a;
    a.id = siguienteId;
    a.tamanoKB = tamanoKB;
    a.bytes = tamanoKB * 1024;
    a.inicio = -1;
    a.creadoEn = instante;

    long nIndices = 0;
    a.bloquesDatos = bloquesNecesarios(a.bytes, nIndices);
    necesarios = a.bloquesDatos + nIndices;

    if (necesarios > libres) return SIN_ESPACIO;

    if (parametros.mecanismo == CONTIGUA) {
        long inicio = buscarHueco(necesarios);
        if (inicio < 0) return FRAGMENTADO;
        a.inicio = (int)inicio;
        for (long i = 0; i < necesarios; i++) a.datos.push_back((int)(inicio + i));
    } else {
        vector<int> tomados = tomarLibres(necesarios);
        if ((long)tomados.size() != necesarios) return SIN_ESPACIO;
        for (long i = 0; i < nIndices; i++) a.indices.push_back(tomados[i]);
        for (long i = nIndices; i < necesarios; i++) a.datos.push_back(tomados[i]);
    }

    for (size_t i = 0; i < a.indices.size(); i++) {
        dueno[a.indices[i]] = a.id;
        rol[a.indices[i]] = 'I';
    }
    for (size_t i = 0; i < a.datos.size(); i++) {
        dueno[a.datos[i]] = a.id;
        rol[a.datos[i]] = 'D';
    }
    libres -= necesarios;
    siguienteId++;
    archivos.push_back(a);
    creado = a;
    return ASIGNADO;
}

Archivo Disco::eliminarArchivo(size_t posicion) {
    Archivo a = archivos[posicion];
    for (size_t i = 0; i < a.indices.size(); i++) {
        dueno[a.indices[i]] = -1;
        rol[a.indices[i]] = '.';
    }
    for (size_t i = 0; i < a.datos.size(); i++) {
        dueno[a.datos[i]] = -1;
        rol[a.datos[i]] = '.';
    }
    libres += (long)(a.indices.size() + a.datos.size());
    archivos.erase(archivos.begin() + posicion);
    return a;
}

ResultadoAcceso Disco::acceder(const Archivo &a, long offset) const {
    ResultadoAcceso r;
    if (offset < 0) offset = 0;
    if (offset >= a.bytes) offset = a.bytes - 1;
    r.offset = offset;
    r.accesosIndice = 0;

    if (parametros.mecanismo == CONTIGUA) {
        r.bloqueLogico = offset / bloqueBytes;
        r.bloqueFisico = a.inicio + (int)r.bloqueLogico;
        r.accesos = 1;
        r.recorrido.push_back(r.bloqueFisico);
    } else if (parametros.mecanismo == ENLAZADA) {
        long util = bloqueBytes - TAM_PUNTERO;
        r.bloqueLogico = offset / util;
        r.bloqueFisico = a.datos[r.bloqueLogico];
        r.accesos = (int)r.bloqueLogico + 1;
        for (long i = 0; i <= r.bloqueLogico; i++) r.recorrido.push_back(a.datos[i]);
    } else {
        long porIndice = bloqueBytes / TAM_PUNTERO - 1;
        r.bloqueLogico = offset / bloqueBytes;
        r.bloqueFisico = a.datos[r.bloqueLogico];
        long cual = r.bloqueLogico / porIndice;
        r.accesosIndice = (int)cual + 1;
        r.accesos = r.accesosIndice + 1;
        for (long i = 0; i <= cual; i++) r.recorrido.push_back(a.indices[i]);
        r.recorrido.push_back(r.bloqueFisico);
    }
    return r;
}

long Disco::mayorHueco() const {
    long mayor = 0;
    long corrida = 0;
    for (long i = 0; i < totalBloques; i++) {
        if (dueno[i] == -1) {
            corrida++;
            if (corrida > mayor) mayor = corrida;
        } else {
            corrida = 0;
        }
    }
    return mayor;
}

long Disco::cantidadHuecos() const {
    long huecos = 0;
    bool enHueco = false;
    for (long i = 0; i < totalBloques; i++) {
        if (dueno[i] == -1) {
            if (!enHueco) huecos++;
            enHueco = true;
        } else {
            enHueco = false;
        }
    }
    return huecos;
}

double Disco::fragmentacionExterna() const {
    if (libres == 0) return 0.0;
    return 100.0 * (1.0 - (double)mayorHueco() / (double)libres);
}

ResumenUso Disco::resumen() const {
    ResumenUso r;
    r.libres = libres;
    r.usados = totalBloques - libres;
    r.bloquesDatos = 0;
    r.bloquesIndice = 0;
    r.bytesMetadatos = 0;
    r.bytesInternos = 0;
    for (size_t i = 0; i < archivos.size(); i++) {
        const Archivo &a = archivos[i];
        long n = (long)a.datos.size();
        long m = (long)a.indices.size();
        r.bloquesDatos += n;
        r.bloquesIndice += m;
        if (parametros.mecanismo == ENLAZADA) {
            r.bytesMetadatos += n * TAM_PUNTERO;
            r.bytesInternos += n * (bloqueBytes - TAM_PUNTERO) - a.bytes;
        } else {
            r.bytesMetadatos += m * bloqueBytes;
            r.bytesInternos += n * bloqueBytes - a.bytes;
        }
    }
    return r;
}

bool Disco::verificarIntegridad(string &motivo) const {
    char texto[200];
    long contados = 0;
    for (long i = 0; i < totalBloques; i++) {
        if (dueno[i] == -1) {
            if (rol[i] != '.') {
                snprintf(texto, sizeof(texto), "bloque %ld libre con rol '%c'", i, rol[i]);
                motivo = texto;
                return false;
            }
            contados++;
        } else if (rol[i] != 'D' && rol[i] != 'I') {
            snprintf(texto, sizeof(texto), "bloque %ld ocupado sin rol valido", i);
            motivo = texto;
            return false;
        }
    }
    if (contados != libres) {
        snprintf(texto, sizeof(texto), "contador de libres %ld distinto del real %ld", libres, contados);
        motivo = texto;
        return false;
    }

    long referenciados = 0;
    for (size_t k = 0; k < archivos.size(); k++) {
        const Archivo &a = archivos[k];
        for (size_t j = 0; j < k; j++) {
            if (archivos[j].id == a.id) {
                snprintf(texto, sizeof(texto), "id de archivo repetido %d", a.id);
                motivo = texto;
                return false;
            }
        }
        long indicesEsperados = 0;
        long datosEsperados = bloquesNecesarios(a.bytes, indicesEsperados);
        if ((long)a.datos.size() != datosEsperados || (long)a.indices.size() != indicesEsperados) {
            snprintf(texto, sizeof(texto), "archivo %d con cantidad de bloques incorrecta", a.id);
            motivo = texto;
            return false;
        }
        for (size_t i = 0; i < a.datos.size(); i++) {
            int b = a.datos[i];
            if (b < 0 || b >= totalBloques || dueno[b] != a.id || rol[b] != 'D') {
                snprintf(texto, sizeof(texto), "archivo %d: bloque de datos %d inconsistente", a.id, b);
                motivo = texto;
                return false;
            }
            if (parametros.mecanismo == CONTIGUA && b != a.inicio + (int)i) {
                snprintf(texto, sizeof(texto), "archivo %d no es contiguo en el bloque %d", a.id, b);
                motivo = texto;
                return false;
            }
        }
        for (size_t i = 0; i < a.indices.size(); i++) {
            int b = a.indices[i];
            if (b < 0 || b >= totalBloques || dueno[b] != a.id || rol[b] != 'I') {
                snprintf(texto, sizeof(texto), "archivo %d: bloque indice %d inconsistente", a.id, b);
                motivo = texto;
                return false;
            }
        }
        referenciados += (long)(a.datos.size() + a.indices.size());
    }
    if (referenciados != totalBloques - libres) {
        snprintf(texto, sizeof(texto), "bloques referenciados %ld distinto de los ocupados %ld", referenciados, totalBloques - libres);
        motivo = texto;
        return false;
    }
    return true;
}

string Disco::mapa(int ancho) const {
    long porCelda = divisionArriba(totalBloques, ancho);
    string linea;
    for (long inicio = 0; inicio < totalBloques; inicio += porCelda) {
        long fin = inicio + porCelda;
        if (fin > totalBloques) fin = totalBloques;
        long ocupados = 0;
        bool hayIndice = false;
        for (long i = inicio; i < fin; i++) {
            if (dueno[i] != -1) ocupados++;
            if (rol[i] == 'I') hayIndice = true;
        }
        if (ocupados == 0) linea += '.';
        else if (porCelda == 1 && hayIndice) linea += 'I';
        else if (ocupados == fin - inicio) linea += '#';
        else linea += '+';
    }
    return linea;
}

string formatearBloques(const vector<int> &bloques, size_t maxTramos) {
    if (bloques.empty()) return "-";
    string salida;
    size_t tramos = 0;
    size_t i = 0;
    while (i < bloques.size()) {
        size_t j = i;
        while (j + 1 < bloques.size() && bloques[j + 1] == bloques[j] + 1) j++;
        if (tramos == maxTramos) {
            size_t restantes = 0;
            size_t k = i;
            while (k < bloques.size()) {
                size_t l = k;
                while (l + 1 < bloques.size() && bloques[l + 1] == bloques[l] + 1) l++;
                restantes++;
                k = l + 1;
            }
            salida += ",...(+" + to_string(restantes) + " tramos)";
            return salida;
        }
        if (tramos > 0) salida += ",";
        if (j == i) salida += to_string(bloques[i]);
        else salida += to_string(bloques[i]) + "-" + to_string(bloques[j]);
        tramos++;
        i = j + 1;
    }
    return salida;
}
