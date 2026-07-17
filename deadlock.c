#include <stdio.h>
#include <pthread.h>
#include <unistd.h>

pthread_mutex_t mutex_1 = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_2 = PTHREAD_MUTEX_INITIALIZER;

void* rotina_1(void* arg) {
    pthread_mutex_lock(&mutex_1);
    printf("Rotina 1 travou Mutex 1. Tentando Mutex 2...\n");
    sleep(1);
    
    pthread_mutex_lock(&mutex_2);
    printf("Rotina 1 travou Mutex 2.\n");
    
    pthread_mutex_unlock(&mutex_2);
    pthread_mutex_unlock(&mutex_1);
    return NULL;
}

void* rotina_2(void* arg) {
    pthread_mutex_lock(&mutex_2);
    printf("Rotina 2 travou Mutex 2. Tentando Mutex 1...\n");
    sleep(1);
    
    pthread_mutex_lock(&mutex_1);
    printf("Rotina 2 travou Mutex 1.\n");
    
    pthread_mutex_unlock(&mutex_1);
    pthread_mutex_unlock(&mutex_2);
    return NULL;
}

int main() {
    pthread_t t1, t2;
    printf("Iniciando simulacao de deadlock. O programa nunca vai terminar.\n");
    
    pthread_create(&t1, NULL, rotina_1, NULL);
    pthread_create(&t2, NULL, rotina_2, NULL);
    
    pthread_join(t1, NULL);
    pthread_join(t2, NULL);
    return 0;
}
