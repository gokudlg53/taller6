cat <<EOF > taller6.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <omp.h>

// Estructuras de datos
typedef struct {
    char id[10];
    char tiempo_llegada[10];
    float peso;
    float volumen;
    float valor_original;
    float valor_efectivo;
    float uso_relativo;
    float ratio_prioridad;
} Paquete;

typedef struct {
    char id[10];
    float volumen_max;
    float peso_max;
} Container;

// Función para calcular uso relativo
float calcular_uso_relativo(float peso, float vol, float cap_peso, float cap_vol) {
    return (peso / cap_peso) + (vol / cap_vol);
}

// Función para aplicar penalización por volumen
float calcular_valor_efectivo(float valor_orig, float vol_paquete, float vol_container) {
    float uso_vol = vol_paquete / vol_container;
    if (uso_vol < 0.10) return valor_orig;
    if (uso_vol <= 0.20) return valor_orig * 0.95;
    return valor_orig * 0.90;
}

// Variables globales compartidas para la sincronización de la mejor solución
float mejor_valor = 0.0;
float mejor_peso_usado = 0.0;
float mejor_vol_usado = 0.0;
int mejor_seleccion[10] = {0};
int seleccion_actual[10] = {0};

// Algoritmo Branch & Bound con poda y paralelismo
void branch_and_bound(int nivel, float peso_actual, float vol_actual, float valor_actual, 
                      Paquete* paquetes, int n, Container c) {
    
    // Cota superior / Poda por exceso de capacidad
    if (peso_actual > c.peso_max || vol_actual > c.volumen_max) return;

    // Sección crítica para resguardar la actualización global
    #pragma omp critical 
    {
        if (valor_actual > mejor_valor) {
            mejor_valor = valor_actual;
            mejor_peso_usado = peso_actual;
            mejor_vol_usado = vol_actual;
            for (int i = 0; i < n; i++) {
                mejor_seleccion[i] = seleccion_actual[i];
            }
        }
    }

    if (nivel >= n) return;

    // Exploración paralela de subárboles con OpenMP
    #pragma omp task shared(mejor_valor, seleccion_actual)
    {
        seleccion_actual[nivel] = 1; 
        branch_and_bound(nivel + 1, 
                         peso_actual + paquetes[nivel].peso, 
                         vol_actual + paquetes[nivel].volumen, 
                         valor_actual + paquetes[nivel].valor_efectivo, 
                         paquetes, n, c);
    }
    
    #pragma omp task shared(mejor_valor, seleccion_actual)
    {
        seleccion_actual[nivel] = 0; 
        branch_and_bound(nivel + 1, peso_actual, vol_actual, valor_actual, paquetes, n, c);
    }
}

// Función auxiliar para ordenar los paquetes por ratio de prioridad
void ordenar_paquetes(Paquete* paquetes, int n) {
    for (int i = 0; i < n - 1; i++) {
        for (int j = 0; j < n - i - 1; j++) {
            if (paquetes[j].ratio_prioridad < paquetes[j + 1].ratio_prioridad) {
                Paquete temp = paquetes[j];
                paquetes[j] = paquetes[j + 1];
                paquetes[j + 1] = temp;
            }
        }
    }
}

int main() {
    // Datos de entrada de la Tabla 1 del taller
    Paquete todos_los_paquetes[10] = {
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

    // Containers disponibles de la Tabla 2
    Container containers[3] = {
        {"C1", 30, 600},
        {"C2", 45, 850},
        {"C3", 60, 1000}
    };

    printf("=== PLANIFICACIÓN DE CARGA DE CONTENEDORES ===\n\n");

    // Ventana temporal 1: 08:00 - 08:59 (Paquetes P1 a P5)
    printf("Ventana temporal: 08:00 - 08:59\n");
    int n_v1 = 5;
    Paquete ventana1[5];
    memcpy(ventana1, &todos_los_paquetes[0], sizeof(Paquete) * n_v1);

    for (int i = 0; i < 3; i++) {
        mejor_valor = 0.0;
        mejor_peso_usado = 0.0;
        mejor_vol_usado = 0.0;
        memset(mejor_seleccion, 0, sizeof(mejor_seleccion));
        memset(seleccion_actual, 0, sizeof(seleccion_actual));

        for (int j = 0; j < n_v1; j++) {
            ventana1[j].valor_efectivo = calcular_valor_efectivo(ventana1[j].valor_original, ventana1[j].volumen, containers[i].volumen_max);
            ventana1[j].uso_relativo = calcular_uso_relativo(ventana1[j].weight, ventana1[j].volumen, containers[i].peso_max, containers[i].volumen_max);
            ventana1[j].ratio_prioridad = ventana1[j].valor_efectivo / ventana1[j].uso_relativo;
        }

        ordenar_paquetes(ventana1, n_v1);

        printf("----------------------------------------\n");
        printf("Container evaluado: %s (%g m3)\n", containers[i].id, containers[i].volumen_max);

        #pragma omp parallel
        {
            #pragma omp single
            {
                printf("Thread %d explora subarbol inicial\n", omp_get_thread_num());
                branch_and_bound(0, 0, 0, 0, ventana1, n_v1, containers[i]);
            }
        }

        printf("Mejor valor efectivo: %.2f\n", mejor_valor);
        printf("Peso usado: %g / %g kg\n", mejor_peso_usado, containers[i].peso_max);
        printf("Volumen usado: %g / %g m3\n", mejor_vol_usado, containers[i].volumen_max);
        printf("Paquetes seleccionados: ");
        for (int j = 0; j < n_v1; j++) {
            if (mejor_seleccion[j]) {
                printf("%s ", ventana1[j].id);
            }
        }
        printf("\n");
    }

    return 0;
}
EOF
