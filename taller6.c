#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <omp.h>

#define MAX_PAQUETES 10

typedef struct {
    char id[5];
    char hora[6];
    int peso;
    int volumen;
    float valorOriginal;

    float valorEfectivo;
    float usoRelativo;
    float ratioPrioridad;

} Paquete;

typedef struct {
    char nombre[5];
    int capacidadVolumen;
    int capacidadPeso;
} Container;

float mejorValor = 0.0;

int mejorSeleccion[MAX_PAQUETES];


//--------------------------------------------------
// FUNCIONES
//--------------------------------------------------

float calcularValorEfectivo(Paquete p, Container c) {

    float usoVolumen =
        (float)p.volumen / c.capacidadVolumen;

    if (usoVolumen < 0.10)
        return p.valorOriginal;

    else if (usoVolumen <= 0.20)
        return p.valorOriginal * 0.95;

    else
        return p.valorOriginal * 0.90;
}


float calcularUsoRelativo(Paquete p, Container c) {

    return ((float)p.peso / c.capacidadPeso) +
           ((float)p.volumen / c.capacidadVolumen);
}


float calcularRatio(Paquete p) {

    return p.valorEfectivo / p.usoRelativo;
}


//--------------------------------------------------
// ORDENAMIENTO
//--------------------------------------------------

void ordenarPaquetes(Paquete paquetes[], int n) {

    int i, j;
    Paquete temp;

    for (i = 0; i < n - 1; i++) {

        for (j = 0; j < n - i - 1; j++) {

            if (paquetes[j].ratioPrioridad <
                paquetes[j + 1].ratioPrioridad) {

                temp = paquetes[j];
                paquetes[j] = paquetes[j + 1];
                paquetes[j + 1] = temp;
            }
        }
    }
}


//--------------------------------------------------
// BRANCH AND BOUND
//--------------------------------------------------

void branchBound(
    int idx,
    int n,
    Paquete paquetes[],
    Container c,
    int pesoActual,
    int volumenActual,
    float valorActual,
    int seleccion[]
) {

    if (pesoActual > c.capacidadPeso ||
        volumenActual > c.capacidadVolumen) {

        return;
    }

    // Caso base
    if (idx == n) {

        #pragma omp critical
        {
            if (valorActual > mejorValor) {

                mejorValor = valorActual;

                for (int i = 0; i < n; i++) {
                    mejorSeleccion[i] = seleccion[i];
                }
            }
        }

        return;
    }

    // Cota superior simple
    float estimacion = valorActual;

    for (int i = idx; i < n; i++) {
        estimacion += paquetes[i].valorEfectivo;
    }

    if (estimacion <= mejorValor)
        return;

    // INCLUIR paquete
    seleccion[idx] = 1;

    branchBound(
        idx + 1,
        n,
        paquetes,
        c,
        pesoActual + paquetes[idx].peso,
        volumenActual + paquetes[idx].volumen,
        valorActual + paquetes[idx].valorEfectivo,
        seleccion
    );

    // NO incluir paquete
    seleccion[idx] = 0;

    branchBound(
        idx + 1,
        n,
        paquetes,
        c,
        pesoActual,
        volumenActual,
        valorActual,
        seleccion
    );
}


//--------------------------------------------------
// MOSTRAR RESULTADOS
//--------------------------------------------------

void mostrarResultados(
    Paquete paquetes[],
    int n,
    Container c
) {

    int pesoTotal = 0;
    int volumenTotal = 0;

    printf("\n=============================\n");
    printf("Container evaluado: %s\n", c.nombre);
    printf("=============================\n");

    printf("Mejor valor efectivo: %.2f\n",
           mejorValor);

    printf("Paquetes seleccionados:\n");

    for (int i = 0; i < n; i++) {

        if (mejorSeleccion[i] == 1) {

            printf("%s ", paquetes[i].id);

            pesoTotal += paquetes[i].peso;
            volumenTotal += paquetes[i].volumen;
        }
    }

    printf("\n");

    printf("Peso usado: %d / %d kg\n",
           pesoTotal,
           c.capacidadPeso);

    printf("Volumen usado: %d / %d m3\n",
           volumenTotal,
           c.capacidadVolumen);
}


//--------------------------------------------------
// MAIN
//--------------------------------------------------

int main() {

    Paquete paquetes[MAX_PAQUETES] = {

        {"P1", "08:00", 120, 8, 80},
        {"P2", "08:10", 300, 20, 120},
        {"P3", "08:20", 250, 12, 150},
        {"P4", "08:30", 100, 5, 60},
        {"P5", "08:40", 180, 15, 100},
        {"P6", "09:00", 400, 25, 170},
        {"P7", "09:15", 90, 3, 55},
        {"P8", "09:30", 220, 10, 130},
        {"P9", "09:45", 150, 7, 90},
        {"P10", "10:00", 350, 18, 160}
    };

    Container containers[3] = {

        {"C1", 30, 600},
        {"C2", 45, 850},
        {"C3", 60, 1000}
    };

    int n = MAX_PAQUETES;

    printf("\n====================================\n");
    printf("PLANIFICACION DE CARGA - OPENMP\n");
    printf("====================================\n");


    // Evaluar cada container
    for (int c = 0; c < 3; c++) {

        mejorValor = 0;

        for (int i = 0; i < n; i++) {

            mejorSeleccion[i] = 0;
        }

        // Calcular métricas
        for (int i = 0; i < n; i++) {

            paquetes[i].valorEfectivo =
                calcularValorEfectivo(
                    paquetes[i],
                    containers[c]
                );

            paquetes[i].usoRelativo =
                calcularUsoRelativo(
                    paquetes[i],
                    containers[c]
                );

            paquetes[i].ratioPrioridad =
                calcularRatio(paquetes[i]);
        }

        // Ordenar paquetes
        ordenarPaquetes(paquetes, n);

        printf("\n\n");
        printf("====================================\n");
        printf("Container %s\n",
               containers[c].nombre);
        printf("====================================\n");


        // Paralelización OpenMP
        #pragma omp parallel for

        for (int i = 0; i < n; i++) {

            int seleccion[MAX_PAQUETES] = {0};

            int tid = omp_get_thread_num();

            printf("Thread %d explora subarbol %d\n",
                   tid, i);

            seleccion[i] = 1;

            branchBound(
                i + 1,
                n,
                paquetes,
                containers[c],
                paquetes[i].peso,
                paquetes[i].volumen,
                paquetes[i].valorEfectivo,
                seleccion
            );
        }

        mostrarResultados(
            paquetes,
            n,
            containers[c]
        );
    }

    return 0;
}