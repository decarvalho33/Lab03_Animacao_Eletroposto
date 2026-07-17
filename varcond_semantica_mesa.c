#include <stdio.h>
#include <pthread.h>
#include <unistd.h>

pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t cond = PTHREAD_COND_INITIALIZER;

int evento_pronto = 0;

void* esperar_evento(void* arg) {
    pthread_mutex_lock(&mutex);
    
    while (evento_pronto == 0) {
        printf("Thread A: Esperando o evento...\n");
        pthread_cond_wait(&cond, &mutex); 
    }
    
    printf("Thread A: Evento ocorreu! Prosseguindo...\n");
    pthread_mutex_unlock(&mutex);
    return NULL;
}

void* disparar_evento(void* arg) {
    sleep(2);
    
    pthread_mutex_lock(&mutex);
    evento_pronto = 1;
    printf("Thread B: Sinalizando o evento.\n");
    pthread_cond_signal(&cond);
    pthread_mutex_unlock(&mutex);
    
    return NULL;
}

int main() {
    pthread_t t1, t2;
    pthread_create(&t1, NULL, esperar_evento, NULL);
    pthread_create(&t2, NULL, disparar_evento, NULL);
    pthread_join(t1, NULL);
    pthread_join(t2, NULL);
    return 0;
}
