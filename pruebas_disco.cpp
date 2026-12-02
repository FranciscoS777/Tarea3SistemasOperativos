#include <cstdio>
#include <cstdlib>
#include <string>
#include "disco.h"

static int fallos = 0;

static void verificar(bool condicion, const char *nombre) {
    if (!condicion) {
        printf("FALLO: %s\n", nombre);
        fallos++;
    }
}

static Parametros crear(long discoMB, long bloqueKB, Mecanismo m) {
    Parametros p;
    p.discoMB = discoMB;
    p.bloqueKB = bloqueKB;
    p.mecanismo = m;
    p.minKB = 1;
    p.maxKB = 100;
    return p;
}

static void pruebaContigua() {
    Disco d(crear(1, 1, CONTIGUA));
    verificar(d.totalBloques == 1024, "contigua: 1 MB con bloques de 1 KB son 1024 bloques");
    Archivo a, b, c;
    long n = 0;
    verificar(d.crearArchivo(10, 0, a, n) == ASIGNADO && n == 10, "contigua: primer archivo de 10 bloques");
    verificar(a.inicio == 0 && a.datos.size() == 10, "contigua: primer archivo parte en 0");
    verificar(d.crearArchivo(20, 2, b, n) == ASIGNADO && b.inicio == 10, "contigua: segundo archivo a continuacion");
    verificar(d.crearArchivo(5, 4, c, n) == ASIGNADO && c.inicio == 30, "contigua: tercer archivo a continuacion");
    d.eliminarArchivo(1);
    verificar(d.libres == 1024 - 15, "contigua: eliminar libera 20 bloques");
    verificar(d.mayorHueco() == 1024 - 35, "contigua: el mayor hueco es el del final del disco");
    verificar(d.cantidadHuecos() == 2, "contigua: dos huecos tras eliminar el del medio");
    Archivo e;
    verificar(d.crearArchivo(15, 6, e, n) == ASIGNADO && e.inicio == 10, "contigua: primer ajuste reutiliza el hueco del medio");
    string motivo;
    verificar(d.verificarIntegridad(motivo), "contigua: integridad correcta");
    ResultadoAcceso r = d.acceder(e, 3 * 1024 + 5);
    verificar(r.bloqueLogico == 3 && r.bloqueFisico == 13 && r.accesos == 1, "contigua: acceso directo cuesta 1");
}

static void pruebaFragmentacion() {
    Disco d(crear(1, 1, CONTIGUA));
    Archivo a;
    long n = 0;
    for (int i = 0; i < 16; i++) d.crearArchivo(64, i, a, n);
    verificar(d.libres == 0, "fragmentacion: disco lleno");
    for (int i = 0; i < 16; i += 2) d.eliminarArchivo(i / 2);
    string motivo;
    verificar(d.verificarIntegridad(motivo), "fragmentacion: integridad tras eliminar");
    long libres = d.libres;
    long hueco = d.mayorHueco();
    verificar(libres > hueco, "fragmentacion: hay mas libres que el hueco mayor");
    verificar(d.fragmentacionExterna() > 0.0, "fragmentacion: porcentaje positivo");
    Archivo grande;
    EstadoAsignacion r = d.crearArchivo(libres, 99, grande, n);
    verificar(r == FRAGMENTADO, "fragmentacion: archivo que cabe en total pero no seguido falla por fragmentacion");
    r = d.crearArchivo(libres + 1, 99, grande, n);
    verificar(r == SIN_ESPACIO, "fragmentacion: archivo mayor que el espacio libre falla por espacio");
    verificar(d.verificarIntegridad(motivo), "fragmentacion: los fallos no alteran el disco");
}

static void pruebaEnlazada() {
    Disco d(crear(1, 1, ENLAZADA));
    Archivo a;
    long n = 0;
    verificar(d.crearArchivo(10, 0, a, n) == ASIGNADO, "enlazada: crea archivo");
    verificar(n == 11, "enlazada: 10 KB con 1020 bytes utiles por bloque necesitan 11 bloques");
    Archivo b;
    d.crearArchivo(4, 2, b, n);
    d.eliminarArchivo(0);
    Archivo c;
    d.crearArchivo(20, 4, c, n);
    verificar(c.datos.size() == 21, "enlazada: 20 KB necesitan 21 bloques");
    bool dispersos = false;
    for (size_t i = 1; i < c.datos.size(); i++) {
        if (c.datos[i] != c.datos[i - 1] + 1) dispersos = true;
    }
    verificar(dispersos, "enlazada: usa bloques libres no consecutivos");
    ResultadoAcceso r = d.acceder(c, 5 * 1020 + 1);
    verificar(r.bloqueLogico == 5 && r.accesos == 6 && r.bloqueFisico == c.datos[5], "enlazada: el bloque logico 5 cuesta 6 accesos");
    string motivo;
    verificar(d.verificarIntegridad(motivo), "enlazada: integridad correcta");
    ResumenUso u = d.resumen();
    verificar(u.bytesMetadatos == (long)(b.datos.size() + c.datos.size()) * TAM_PUNTERO, "enlazada: bytes de punteros");
}

static void pruebaIndexada() {
    Disco d(crear(8, 1, INDEXADA));
    Archivo a;
    long n = 0;
    verificar(d.crearArchivo(10, 0, a, n) == ASIGNADO, "indexada: crea archivo");
    verificar(a.indices.size() == 1 && a.datos.size() == 10 && n == 11, "indexada: 10 KB usan 1 indice y 10 datos");
    Archivo b;
    d.crearArchivo(400, 2, b, n);
    verificar(b.datos.size() == 400 && b.indices.size() == 2, "indexada: 400 bloques necesitan 2 indices de 255 punteros");
    ResultadoAcceso r1 = d.acceder(b, 10 * 1024);
    verificar(r1.accesos == 2 && r1.accesosIndice == 1, "indexada: bloque cercano cuesta 2 accesos");
    ResultadoAcceso r2 = d.acceder(b, 300 * 1024);
    verificar(r2.accesos == 3 && r2.accesosIndice == 2 && r2.bloqueFisico == b.datos[300], "indexada: bloque lejano cuesta 3 accesos");
    string motivo;
    verificar(d.verificarIntegridad(motivo), "indexada: integridad correcta");
    d.eliminarArchivo(1);
    verificar(d.libres == d.totalBloques - 11, "indexada: eliminar libera datos e indices");
}

static void pruebaIntegridad() {
    Disco d(crear(1, 1, ENLAZADA));
    Archivo a;
    long n = 0;
    d.crearArchivo(10, 0, a, n);
    string motivo;
    verificar(d.verificarIntegridad(motivo), "integridad: estado inicial correcto");
    d.dueno[a.datos[2]] = -1;
    verificar(!d.verificarIntegridad(motivo), "integridad: detecta bloque liberado por error");
    d.dueno[a.datos[2]] = a.id;
    d.libres++;
    verificar(!d.verificarIntegridad(motivo), "integridad: detecta contador de libres alterado");
}

static void pruebaFormato() {
    vector<int> v;
    v.push_back(1); v.push_back(2); v.push_back(3); v.push_back(7); v.push_back(9); v.push_back(10);
    verificar(formatearBloques(v, 10) == "1-3,7,9-10", "formato: agrupa tramos");
    verificar(formatearBloques(v, 1) == "1-3,...(+2 tramos)", "formato: recorta tramos largos");
}

int main() {
    pruebaContigua();
    pruebaFragmentacion();
    pruebaEnlazada();
    pruebaIndexada();
    pruebaIntegridad();
    pruebaFormato();
    if (fallos == 0) {
        printf("OK: contigua, enlazada, indexada, fragmentacion e integridad.\n");
        return 0;
    }
    printf("%d pruebas fallaron\n", fallos);
    return 1;
}
