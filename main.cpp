#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <random>
#include <string>
#include <vector>
#include <time.h>

#include "disco.h"
#include "entrada.h"
#include "tipos.h"

using namespace std;

const double PERIODO_CREAR = 2.0;
const double INICIO_EVENTOS = 30.0;
const double PERIODO_EVENTOS = 5.0;

static volatile sig_atomic_t detener = 0;

static void manejarSenal(int senal) {
    (void)senal;
    detener = 1;
}

struct Estadisticas {
    long creados = 0;
    long eliminados = 0;
    long accesos = 0;
    long sumaAccesos = 0;
    long muestras = 0;
    double fragMaxima = 0.0;
    double fragSuma = 0.0;
};

typedef chrono::steady_clock Reloj;

static double leerNumeroEntorno(const char *nombre, double porDefecto, double minimo, double maximo) {
    const char *texto = getenv(nombre);
    if (texto == nullptr || texto[0] == '\0') return porDefecto;
    char *fin = nullptr;
    double valor = strtod(texto, &fin);
    if (*fin != '\0' || valor < minimo || valor > maximo) {
        fprintf(stderr, "Aviso: %s invalido, se usa %g\n", nombre, porDefecto);
        return porDefecto;
    }
    return valor;
}

static double tiempoSimulado(const Reloj::time_point &inicio, double velocidad) {
    chrono::duration<double> transcurrido = Reloj::now() - inicio;
    return transcurrido.count() * velocidad;
}

static void esperarHasta(double objetivo, const Reloj::time_point &inicio, double velocidad) {
    while (!detener) {
        double restante = objetivo - tiempoSimulado(inicio, velocidad);
        if (restante <= 0.0) return;
        double real = restante / velocidad;
        if (real > 0.1) real = 0.1;
        struct timespec pausa;
        pausa.tv_sec = 0;
        pausa.tv_nsec = (long)(real * 1e9);
        nanosleep(&pausa, nullptr);
    }
}

static void muestrearFragmentacion(const Disco &disco, Estadisticas &est) {
    double f = disco.fragmentacionExterna();
    est.muestras++;
    est.fragSuma += f;
    if (f > est.fragMaxima) est.fragMaxima = f;
}

static string formatearRecorrido(const vector<int> &ruta) {
    vector<string> partes;
    size_t n = ruta.size();
    if (n <= 8) {
        for (size_t i = 0; i < n; i++) partes.push_back(to_string(ruta[i]));
    } else {
        for (size_t i = 0; i < 4; i++) partes.push_back(to_string(ruta[i]));
        partes.push_back("...");
        for (size_t i = n - 3; i < n; i++) partes.push_back(to_string(ruta[i]));
    }
    string salida;
    for (size_t i = 0; i < partes.size(); i++) {
        if (i > 0) salida += " -> ";
        salida += partes[i];
    }
    return salida;
}

static void imprimirConfiguracion(const Disco &disco, double velocidad) {
    const Parametros &p = disco.parametros;
    printf("\nConfiguracion de la simulacion\n");
    printf("Disco: %ld MB | Bloque: %ld KB | Bloques totales: %ld\n", p.discoMB, p.bloqueKB, disco.totalBloques);
    printf("Mecanismo: %s\n", nombreMecanismo(p.mecanismo));
    printf("Tamano de archivos: entre %ld y %ld KB\n", p.minKB, p.maxKB);
    long restoKB = (p.discoMB * 1024) % p.bloqueKB;
    if (restoKB != 0) printf("Aviso: se descartan %ld KB que no completan un bloque\n", restoKB);
    if (p.mecanismo == ENLAZADA) {
        printf("Puntero: %d bytes por bloque, quedan %ld bytes utiles\n", TAM_PUNTERO, disco.bloqueBytes - TAM_PUNTERO);
    }
    if (p.mecanismo == INDEXADA) {
        printf("Bloque indice: %ld punteros de datos + 1 puntero al siguiente indice\n", disco.bloqueBytes / TAM_PUNTERO - 1);
    }
    if (p.mecanismo != CONTIGUA) {
        printf("Nota: en este mecanismo la fragmentacion externa se registra, pero no impide asignar archivos\n");
    }
    if (velocidad != 1.0) printf("Velocidad de simulacion: x%g (solo para pruebas)\n", velocidad);
    printf("Eventos: crear archivo cada %.0f s; desde los %.0f s, eliminar y acceder cada %.0f s\n",
           PERIODO_CREAR, INICIO_EVENTOS, PERIODO_EVENTOS);
    printf("Presione Ctrl+C para terminar y ver las estadisticas.\n\n");
    fflush(stdout);
}

static void imprimirTabla(const Disco &disco, size_t maxFilas) {
    printf("  Archivos en el disco (%zu):\n", disco.archivos.size());
    if (disco.archivos.empty()) {
        printf("    (ninguno)\n");
        return;
    }
    printf("    %-8s %-8s %-8s %s\n", "ID", "KB", "BLOQUES", "UBICACION");
    size_t inicio = 0;
    if (disco.archivos.size() > maxFilas) {
        inicio = disco.archivos.size() - maxFilas;
        printf("    ... (se omiten %zu archivos mas antiguos)\n", inicio);
    }
    for (size_t i = inicio; i < disco.archivos.size(); i++) {
        const Archivo &a = disco.archivos[i];
        string ubicacion;
        if (disco.parametros.mecanismo == INDEXADA) {
            ubicacion = "indice[" + formatearBloques(a.indices, 4) + "] datos[" + formatearBloques(a.datos, 4) + "]";
        } else if (disco.parametros.mecanismo == CONTIGUA) {
            ubicacion = "[" + formatearBloques(a.datos, 4) + "]";
        } else {
            ubicacion = "cadena[" + formatearBloques(a.datos, 4) + "]";
        }
        printf("    %-8d %-8ld %-8zu %s\n", a.id, a.tamanoKB, a.datos.size() + a.indices.size(), ubicacion.c_str());
    }
}

static void imprimirEstado(const Disco &disco) {
    ResumenUso u = disco.resumen();
    double uso = 100.0 * (double)u.usados / (double)disco.totalBloques;
    printf("  Estado: %.1f%% usado (%ld/%ld bloques) | archivos: %zu | fragmentacion externa: %.1f%% (%ld huecos, hueco mayor %ld, libres %ld)\n",
           uso, u.usados, disco.totalBloques, disco.archivos.size(), disco.fragmentacionExterna(),
           disco.cantidadHuecos(), disco.mayorHueco(), disco.libres);
    printf("  Mapa: [%s]\n", disco.mapa(64).c_str());
}

static bool verificar(const Disco &disco, string &motivo) {
    if (disco.verificarIntegridad(motivo)) return true;
    fprintf(stderr, "ERROR DE INTEGRIDAD: %s\n", motivo.c_str());
    return false;
}

static void imprimirCreacion(const Disco &disco, const Archivo &a, double t) {
    printf("[t=%4.0fs] CREAR    archivo %d | %ld KB | %zu bloques | ", t, a.id, a.tamanoKB, a.datos.size() + a.indices.size());
    if (disco.parametros.mecanismo == CONTIGUA) {
        printf("contiguo en [%s]\n", formatearBloques(a.datos, 6).c_str());
    } else if (disco.parametros.mecanismo == ENLAZADA) {
        printf("cadena de bloques [%s]\n", formatearBloques(a.datos, 6).c_str());
    } else {
        printf("indice [%s] -> datos [%s]\n", formatearBloques(a.indices, 4).c_str(), formatearBloques(a.datos, 6).c_str());
    }
}

static void eliminarAleatorio(Disco &disco, Estadisticas &est, mt19937 &generador, double t) {
    if (disco.archivos.empty()) {
        printf("[t=%4.0fs] ELIMINAR no hay archivos para eliminar\n", t);
        return;
    }
    uniform_int_distribution<size_t> eleccion(0, disco.archivos.size() - 1);
    Archivo a = disco.eliminarArchivo(eleccion(generador));
    est.eliminados++;
    printf("[t=%4.0fs] ELIMINAR archivo %d | %ld KB | libera %zu bloques [%s]\n", t, a.id, a.tamanoKB,
           a.datos.size() + a.indices.size(), formatearBloques(a.datos, 6).c_str());
}

static void accederAleatorio(const Disco &disco, Estadisticas &est, mt19937 &generador, double t) {
    if (disco.archivos.empty()) {
        printf("[t=%4.0fs] ACCESO   no hay archivos para acceder\n", t);
        return;
    }
    uniform_int_distribution<size_t> eleccion(0, disco.archivos.size() - 1);
    const Archivo &a = disco.archivos[eleccion(generador)];
    uniform_int_distribution<long> posicion(0, a.bytes - 1);
    ResultadoAcceso r = disco.acceder(a, posicion(generador));
    est.accesos++;
    est.sumaAccesos += r.accesos;
    printf("[t=%4.0fs] ACCESO   archivo %d (%ld KB) | posicion logica: byte %ld, bloque logico %ld | bloque fisico: %d | accesos: %d\n",
           t, a.id, a.tamanoKB, r.offset, r.bloqueLogico, r.bloqueFisico, r.accesos);
    if (disco.parametros.mecanismo == INDEXADA) {
        printf("            lecturas: %d de indice + 1 de datos | recorrido: %s\n", r.accesosIndice, formatearRecorrido(r.recorrido).c_str());
    } else {
        printf("            recorrido: %s\n", formatearRecorrido(r.recorrido).c_str());
    }
}

static void imprimirEstadisticas(const Disco &disco, const Estadisticas &est, double t, const string &motivo) {
    ResumenUso u = disco.resumen();
    printf("\nESTADISTICAS FINALES\n");
    printf("Motivo del termino: %s\n", motivo.c_str());
    printf("Mecanismo: %s | Disco: %ld MB | Bloque: %ld KB | Tiempo simulado: %.0f s\n",
           nombreMecanismo(disco.parametros.mecanismo), disco.parametros.discoMB, disco.parametros.bloqueKB, t);
    printf("Utilizacion del disco: %.2f%% (%ld de %ld bloques ocupados, %ld libres)\n",
           100.0 * (double)u.usados / (double)disco.totalBloques, u.usados, disco.totalBloques, u.libres);
    printf("  Bloques de datos: %ld | Bloques indice: %ld\n", u.bloquesDatos, u.bloquesIndice);
    if (disco.parametros.mecanismo == ENLAZADA) {
        printf("  Espacio usado por punteros: %ld bytes\n", u.bytesMetadatos);
    } else if (disco.parametros.mecanismo == INDEXADA) {
        printf("  Espacio usado por bloques indice: %ld bytes\n", u.bytesMetadatos);
    }
    printf("  Fragmentacion interna (espacio sin usar en el ultimo bloque): %ld bytes\n", u.bytesInternos);
    printf("Archivos creados: %ld | eliminados: %ld | presentes al final: %zu\n", est.creados, est.eliminados, disco.archivos.size());
    printf("Fragmentacion externa final: %.2f%% (%ld huecos, hueco mayor %ld bloques, %ld bloques libres)\n",
           disco.fragmentacionExterna(), disco.cantidadHuecos(), disco.mayorHueco(), disco.libres);
    if (est.muestras > 0) {
        printf("Fragmentacion externa durante la simulacion: maxima %.2f%%, promedio %.2f%% (%ld mediciones)\n",
               est.fragMaxima, est.fragSuma / (double)est.muestras, est.muestras);
    }
    if (est.accesos > 0) {
        printf("Accesos simulados: %ld | promedio de accesos para localizar un bloque: %.2f\n",
               est.accesos, (double)est.sumaAccesos / (double)est.accesos);
    } else {
        printf("Accesos simulados: 0 | promedio de accesos: no hay datos (la simulacion termino antes de los %.0f s)\n", INICIO_EVENTOS);
    }
    printf("\nEstado final del disco:\n");
    imprimirTabla(disco, 40);
    printf("  Mapa: [%s]\n", disco.mapa(64).c_str());
    fflush(stdout);
}

static int simular(const Parametros &p) {
    double velocidad = leerNumeroEntorno("SIM_VELOCIDAD", 1.0, 1.0, 1000.0);
    double semilla = leerNumeroEntorno("SIM_SEMILLA", -1.0, 0.0, 4294967295.0);
    mt19937 generador;
    if (semilla < 0.0) {
        random_device origen;
        generador.seed(origen());
    } else {
        generador.seed((unsigned)semilla);
    }

    Disco disco(p);
    Estadisticas est;
    imprimirConfiguracion(disco, velocidad);

    struct sigaction accion = {};
    accion.sa_handler = manejarSenal;
    sigemptyset(&accion.sa_mask);
    accion.sa_flags = 0;
    sigaction(SIGINT, &accion, nullptr);
    sigaction(SIGTERM, &accion, nullptr);

    uniform_int_distribution<long> tamano(p.minKB, p.maxKB);
    Reloj::time_point inicio = Reloj::now();
    double proximoCrear = PERIODO_CREAR;
    double proximoEvento = INICIO_EVENTOS;
    double ultimo = 0.0;
    string motivo;
    int codigo = 0;
    bool terminar = false;

    while (!terminar && !detener) {
        bool tocaCrear = proximoCrear <= proximoEvento;
        double objetivo = tocaCrear ? proximoCrear : proximoEvento;
        esperarHasta(objetivo, inicio, velocidad);
        if (detener) break;
        ultimo = objetivo;

        string error;
        if (tocaCrear) {
            Archivo nuevo;
            long necesarios = 0;
            EstadoAsignacion r = disco.crearArchivo(tamano(generador), objetivo, nuevo, necesarios);
            if (r == ASIGNADO) {
                est.creados++;
                imprimirCreacion(disco, nuevo, objetivo);
                muestrearFragmentacion(disco, est);
            } else {
                char texto[300];
                if (r == SIN_ESPACIO) {
                    snprintf(texto, sizeof(texto), "no hay espacio suficiente para el archivo %d: necesita %ld bloques y solo hay %ld libres",
                             disco.siguienteId, necesarios, disco.libres);
                } else {
                    snprintf(texto, sizeof(texto), "la fragmentacion externa impide asignar el archivo %d: necesita %ld bloques contiguos, hay %ld libres pero el hueco mayor es de %ld",
                             disco.siguienteId, necesarios, disco.libres, disco.mayorHueco());
                }
                motivo = texto;
                printf("[t=%4.0fs] CREAR    fallo: %s\n", objetivo, texto);
                terminar = true;
            }
            proximoCrear += PERIODO_CREAR;
            if (proximoCrear < tiempoSimulado(inicio, velocidad)) proximoCrear = tiempoSimulado(inicio, velocidad) + PERIODO_CREAR;
        } else {
            eliminarAleatorio(disco, est, generador, objetivo);
            accederAleatorio(disco, est, generador, objetivo);
            muestrearFragmentacion(disco, est);
            imprimirEstado(disco);
            imprimirTabla(disco, 10);
            proximoEvento += PERIODO_EVENTOS;
            if (proximoEvento < tiempoSimulado(inicio, velocidad)) proximoEvento = tiempoSimulado(inicio, velocidad) + PERIODO_EVENTOS;
        }
        fflush(stdout);

        if (!verificar(disco, error)) {
            motivo = "error de integridad detectado: " + error;
            codigo = 2;
            terminar = true;
        }
    }

    if (detener && !terminar) {
        motivo = "simulacion interrumpida por el usuario";
        codigo = 130;
        ultimo = tiempoSimulado(inicio, velocidad);
        printf("\n");
    }
    imprimirEstadisticas(disco, est, ultimo, motivo);
    return codigo;
}

int main(int argc, char *argv[]) {
    Parametros p;
    if (!obtenerParametros(argc, argv, p)) return 1;
    try {
        return simular(p);
    } catch (const exception &e) {
        fprintf(stderr, "Error inesperado: %s\n", e.what());
        return 3;
    }
}
