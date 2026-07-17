#include <stdio.h>
#include <pthread.h>

int contador = 0;
pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;

void* incrementar_seguro(void* arg) {
    for (int i = 0; i < 1000000; i++) {
        pthread_mutex_lock(&trava);
        contador++;
        pthread_mutex_unlock(&trava);
    }
    return NULL;
}

int main() {
    pthread_t t1, t2;

    pthread_create(&t1, NULL, incrementar_seguro, NULL);
    pthread_create(&t2, NULL, incrementar_seguro, NULL);

    pthread_join(t1, NULL);
    pthread_join(t2, NULL);

    printf("Valor final do contador com mutex: %d\n", contador);
    return 0;
}
