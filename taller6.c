#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <omp.h>

#define MAX_PACKAGES 20
#define MAX_SELECTED 20

typedef struct {
    char id[10];
    char tiempo[10];
    int peso;
    int volumen;
    float valorOriginal;
    float valorEfectivo;
    float usoRelativo;
    float ratioPrioridad;
} Paquete;

typedef struct {
    char nombre[10];
    int capacidadVolumen;
    int capacidadPeso;
} Container;

typedef struct {
    int seleccionados[MAX_SELECTED];
    int cantidad;
    int pesoTotal;
    int volumenTotal;
    float valorTotal;
} Solucion;

Paquete paquetes[] = {
    {"P1","08:00",120,8,80},
    {"P2","08:10",300,20,120},
    {"P3","08:20",250,12,150},
    {"P4","08:30",100,5,60},
    {"P5","08:40",180,15,100},
    {"P6","09:00",400,25,170},
    {"P7","09:15",90,3,55},
    {"P8","09:30",220,10,130},
    {"P9","09:45",150,7,90},
    {"P10","10:00",350,18,160}
};

Container containers[] = {
    {"C1",30,600},
    {"C2",45,850},
    {"C3",60,1000}
};

int totalPaquetes = 10;
int totalContainers = 3;

float calcularValorEfectivo(Paquete *p, Container c) {
    float usoVolumen = (float)p->volumen / c.capacidadVolumen;

    if (usoVolumen < 0.10)
        return p->valorOriginal;
    else if (usoVolumen <= 0.20)
        return p->valorOriginal * 0.95;
    else
        return p->valorOriginal * 0.90;
}

float calcularUsoRelativo(Paquete *p, Container c) {
    return ((float)p->peso / c.capacidadPeso) +
           ((float)p->volumen / c.capacidadVolumen);
}

float calcularRatio(Paquete *p) {
    return p->valorEfectivo / p->usoRelativo;
}

void prepararPaquetes(Paquete lista[], int n, Container c) {
    for (int i = 0; i < n; i++) {
        lista[i].valorEfectivo = calcularValorEfectivo(&lista[i], c);
        lista[i].usoRelativo = calcularUsoRelativo(&lista[i], c);
        lista[i].ratioPrioridad = calcularRatio(&lista[i]);
    }
}

void ordenarPorRatio(Paquete lista[], int n) {
    for (int i = 0; i < n - 1; i++) {
        for (int j = i + 1; j < n; j++) {
            if (lista[j].ratioPrioridad > lista[i].ratioPrioridad) {
                Paquete temp = lista[i];
                lista[i] = lista[j];
                lista[j] = temp;
            }
        }
    }
}

float calcularCotaSuperior(Paquete lista[], int n, int index,
                           int pesoActual, int volumenActual,
                           float valorActual, Container c) {

    float cota = valorActual;
    int pesoDisponible = c.capacidadPeso - pesoActual;
    int volumenDisponible = c.capacidadVolumen - volumenActual;

    for (int i = index; i < n; i++) {

        if (lista[i].peso <= pesoDisponible &&
            lista[i].volumen <= volumenDisponible) {

            pesoDisponible -= lista[i].peso;
            volumenDisponible -= lista[i].volumen;
            cota += lista[i].valorEfectivo;
        }
    }

    return cota;
}

void branchAndBound(
    Paquete lista[],
    int n,
    int index,
    int pesoActual,
    int volumenActual,
    float valorActual,
    int seleccionados[],
    int cantidadSeleccionados,
    Container c,
    Solucion *mejorSolucion
) {

    if (pesoActual > c.capacidadPeso ||
        volumenActual > c.capacidadVolumen)
        return;

    if (valorActual > mejorSolucion->valorTotal) {

        #pragma omp critical
        {
            if (valorActual > mejorSolucion->valorTotal) {

                mejorSolucion->valorTotal = valorActual;
                mejorSolucion->pesoTotal = pesoActual;
                mejorSolucion->volumenTotal = volumenActual;
                mejorSolucion->cantidad = cantidadSeleccionados;

                for (int i = 0; i < cantidadSeleccionados; i++) {
                    mejorSolucion->seleccionados[i] = seleccionados[i];
                }
            }
        }
    }

    if (index >= n)
        return;

    float cota = calcularCotaSuperior(
        lista,
        n,
        index,
        pesoActual,
        volumenActual,
        valorActual,
        c
    );

    if (cota <= mejorSolucion->valorTotal)
        return;

    seleccionados[cantidadSeleccionados] = index;

    branchAndBound(
        lista,
        n,
        index + 1,
        pesoActual + lista[index].peso,
        volumenActual + lista[index].volumen,
        valorActual + lista[index].valorEfectivo,
        seleccionados,
        cantidadSeleccionados + 1,
        c,
        mejorSolucion
    );

    branchAndBound(
        lista,
        n,
        index + 1,
        pesoActual,
        volumenActual,
        valorActual,
        seleccionados,
        cantidadSeleccionados,
        c,
        mejorSolucion
    );
}

void ejecutarParalelo(Paquete lista[], int n, Container c) {

    Solucion mejorSolucion;
    mejorSolucion.valorTotal = 0;
    mejorSolucion.cantidad = 0;

    printf("\n====================================\n");
    printf("Container evaluado: %s (%d m3)\n",
           c.nombre,
           c.capacidadVolumen);

    #pragma omp parallel for
    for (int i = 0; i < n; i++) {

        int threadID = omp_get_thread_num();

        printf("Thread %d explora subarbol %d\n",
               threadID,
               i);

        int seleccionados[MAX_SELECTED];

        branchAndBound(
            lista,
            n,
            i,
            0,
            0,
            0,
            seleccionados,
            0,
            c,
            &mejorSolucion
        );
    }

    printf("\n===== MEJOR SOLUCION =====\n");
    printf("Mejor valor efectivo: %.2f\n",
           mejorSolucion.valorTotal);

    printf("Peso usado: %d / %d kg\n",
           mejorSolucion.pesoTotal,
           c.capacidadPeso);

    printf("Volumen usado: %d / %d m3\n",
           mejorSolucion.volumenTotal,
           c.capacidadVolumen);

    printf("Paquetes seleccionados: ");

    for (int i = 0; i < mejorSolucion.cantidad; i++) {
        int idx = mejorSolucion.seleccionados[i];
        printf("%s ", lista[idx].id);
    }

    printf("\n");
}

int perteneceVentana(char *hora, int inicio, int fin) {

    int hh, mm;
    sscanf(hora, "%d:%d", &hh, &mm);

    int minutos = hh * 60 + mm;

    return (minutos >= inicio && minutos <= fin);
}

void procesarVentana(int inicio, int fin, char *nombreVentana) {

    Paquete disponibles[MAX_PACKAGES];
    int cantidad = 0;

    for (int i = 0; i < totalPaquetes; i++) {

        if (perteneceVentana(paquetes[i].tiempo, inicio, fin)) {
            disponibles[cantidad++] = paquetes[i];
        }
    }

    printf("\n====================================\n");
    printf("Ventana temporal: %s\n", nombreVentana);
    printf("Paquetes disponibles: %d\n", cantidad);

    for (int c = 0; c < totalContainers; c++) {

        Paquete copia[MAX_PACKAGES];

        for (int i = 0; i < cantidad; i++) {
            copia[i] = disponibles[i];
        }

        prepararPaquetes(copia, cantidad, containers[c]);
        ordenarPorRatio(copia, cantidad);

        ejecutarParalelo(copia, cantidad, containers[c]);
    }
}

int main() {

    omp_set_num_threads(4);

    printf("====================================\n");
    printf("PLANIFICACION DE CONTAINERS\n");
    printf("Branch & Bound + OpenMP\n");
    printf("====================================\n");

    processar:

    procesarVentana(480, 539, "08:00 - 08:59");
    procesarVentana(540, 599, "09:00 - 09:59");
    procesarVentana(600, 659, "10:00 - 10:59");

    return 0;
}
