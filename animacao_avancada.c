#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
#include <time.h>
#include <errno.h>

// 1. Estados Possíveis do Carro
typedef enum { NAO_CHEGOU, ESPERANDO, CARREGANDO, CONCLUIDO, DESISTIU } EstadoCarro;

// 2. Estruturas de Dados
typedef struct {
    int vagas_disponiveis;
    int potencia_disponivel;
    int vagas_totais;
    int potencia_total;
    pthread_mutex_t trava;
    pthread_cond_t cond;
} Eletroposto;

typedef struct {
    int id;
    int potencia_necessaria;
    int tempo_carga;
    int paciencia;
    EstadoCarro estado;
    float progresso; // NOVO: Controle de 0.0 a 1.0 para a barra
} Carro;

// Variáveis Globais
Eletroposto posto = {
    .vagas_disponiveis = 3,
    .potencia_disponivel = 100,
    .vagas_totais = 3,
    .potencia_total = 100,
    .trava = PTHREAD_MUTEX_INITIALIZER,
    .cond = PTHREAD_COND_INITIALIZER
};

#define NUM_CARROS 6
Carro carros[NUM_CARROS];
int simulacao_rodando = 1;

// Fator para desacelerar/acelerar a simulação
float fator_tempo = 1.0; 

// Função auxiliar para desenhar barras (reutilizável)
void imprimir_barra(float porcentagem, int tamanho_maximo) {
    int preenchidos = (int)(porcentagem * tamanho_maximo);
    printf("[");
    for (int i = 0; i < tamanho_maximo; i++) {
        if (i < preenchidos) printf("#");
        else printf(" ");
    }
    printf("]");
}

// 3. Thread de Interface Gráfica (ASCII)
void* renderizar_tela(void* arg) {
    (void)arg;

    while (simulacao_rodando) {
        pthread_mutex_lock(&posto.trava);
        
        // Limpa a tela e move o cursor para o topo
        printf("\033[2J\033[H");
        
        printf("========================================================\n");
        printf(" ⚡ ELETROPOSTO ASCII EM TEMPO REAL ⚡\n");
        printf("========================================================\n");
        
        // --- SEÇÃO: RECURSOS DO POSTO ---
        printf(" [ VAGAS FISICAS ] : %d de %d livres\n", posto.vagas_disponiveis, posto.vagas_totais);
        
        int uso_potencia = posto.potencia_total - posto.potencia_disponivel;
        float prop_potencia = (posto.potencia_total > 0) ? (float)uso_potencia / posto.potencia_total : 0;
        
        printf(" [ CARGA NA REDE ] : ");
        imprimir_barra(prop_potencia, 20);
        printf(" %dkW em uso (Total: %dkW)\n", uso_potencia, posto.potencia_total);
        printf("========================================================\n\n");
        
        // --- SEÇÃO: FILA DE ESPERA ---
        printf("--- VEICULOS AGUARDANDO NA FILA ---\n");
        int tem_fila = 0;
        for (int i = 0; i < NUM_CARROS; i++) {
            if (carros[i].estado == ESPERANDO) {
                printf(" ⏳ [Carro %d] precisa de %2dkW (Paciência max: %ds)\n", 
                       carros[i].id, carros[i].potencia_necessaria, carros[i].paciencia);
                tem_fila = 1;
            }
        }
        if (!tem_fila) printf(" (Nenhum carro na fila neste momento)\n");
        printf("\n");

        // --- SEÇÃO: STATUS GERAL ---
        printf("--- STATUS DOS TERMINAIS E HISTORICO ---\n");
        for (int i = 0; i < NUM_CARROS; i++) {
            if (carros[i].estado == ESPERANDO) continue; // Já mostrados na fila
            
            printf("[Carro %d] (%2dkW) - ", carros[i].id, carros[i].potencia_necessaria);
            
            switch (carros[i].estado) {
                case NAO_CHEGOU:
                    printf("A caminho da estacao...\n"); break;
                case CARREGANDO:
                    printf("\033[32m[ PLUGADO ] ");
                    imprimir_barra(carros[i].progresso, 15);
                    printf(" %3.0f%%\033[0m\n", carros[i].progresso * 100);
                    break;
                case CONCLUIDO:
                    printf("\033[34m[ OK ] Bateria 100%%. Deixou o posto.\033[0m\n"); break;
                case DESISTIU:
                    printf("\033[31m[ TIMEOUT ] Desistiu por impaciencia!\033[0m\n"); break;
                default: break;
            }
        }
        
        printf("\n========================================================\n");
        pthread_mutex_unlock(&posto.trava);
        
        usleep(100000); // 10 FPS (100ms) para animação fluida
    }
    return NULL;
}

// 4. A Rotina da Thread (O Carro)
void* rotina_carro(void* arg) {
    Carro* carro = (Carro*)arg;
    
    pthread_mutex_lock(&posto.trava);
    carro->estado = ESPERANDO;

    struct timespec tempo_limite;
    clock_gettime(CLOCK_REALTIME, &tempo_limite);
    tempo_limite.tv_sec += (int)(carro->paciencia * fator_tempo);

    while (posto.vagas_disponiveis == 0 || posto.potencia_disponivel < carro->potencia_necessaria) {
        int rc = pthread_cond_timedwait(&posto.cond, &posto.trava, &tempo_limite);
        
        if (posto.vagas_disponiveis > 0 && posto.potencia_disponivel >= carro->potencia_necessaria) {
            break; 
        }

        if (rc == ETIMEDOUT) {
            carro->estado = DESISTIU;
            pthread_mutex_unlock(&posto.trava);
            return NULL;
        }
    }

    // Alocando recursos
    posto.vagas_disponiveis -= 1;
    posto.potencia_disponivel -= carro->potencia_necessaria;
    carro->estado = CARREGANDO;
    carro->progresso = 0.0;
    pthread_mutex_unlock(&posto.trava);

    // --- NOVO: Carregamento Fatiado ---
    // Dividimos o tempo total de carga em vários pequenos "passos" para animar a barra
    int passos_animacao = 50; 
    int tempo_por_passo_us = (int)((carro->tempo_carga * fator_tempo * 1000000) / passos_animacao);

    for (int p = 0; p <= passos_animacao; p++) {
        // Bloqueamos rapidamente apenas para atualizar a variável visual de forma segura
        pthread_mutex_lock(&posto.trava);
        carro->progresso = (float)p / passos_animacao;
        pthread_mutex_unlock(&posto.trava);
        
        usleep(tempo_por_passo_us);
    }

    // Liberando recursos
    pthread_mutex_lock(&posto.trava);
    posto.vagas_disponiveis += 1;
    posto.potencia_disponivel += carro->potencia_necessaria;
    carro->estado = CONCLUIDO;
    
    pthread_cond_broadcast(&posto.cond);
    pthread_mutex_unlock(&posto.trava);

    return NULL;
}

int main(int argc, char *argv[]) {
    int opt;
    while ((opt = getopt(argc, argv, "m:v:p:")) != -1) {
        switch (opt) {
            case 'm': fator_tempo = atof(optarg); break;
            case 'v': posto.vagas_totais = posto.vagas_disponiveis = atoi(optarg); break;
            case 'p': posto.potencia_total = posto.potencia_disponivel = atoi(optarg); break;
            default:
                fprintf(stderr, "Uso: %s [-m multiplicador_tempo] [-v vagas] [-p potencia]\n", argv[0]);
                exit(EXIT_FAILURE);
        }
    }

    pthread_t threads[NUM_CARROS];
    pthread_t thread_tela;
    
    // Perfil: {Potencia, Tempo Carga, Paciencia}
    int perfis[NUM_CARROS][3] = {
        {50, 4, 2}, 
        {22, 3, 5}, 
        {22, 3, 10}, 
        {50, 4, 3}, 
        {7,  2, 10},
        {7,  2, 10} 
    };

    for (int i = 0; i < NUM_CARROS; i++) {
        carros[i].id = i + 1;
        carros[i].potencia_necessaria = perfis[i][0];
        carros[i].tempo_carga = perfis[i][1];
        carros[i].paciencia = perfis[i][2];
        carros[i].estado = NAO_CHEGOU;
        carros[i].progresso = 0.0; // Zerando o progresso inicial
    }

    pthread_create(&thread_tela, NULL, renderizar_tela, NULL);
    usleep(200000); 

    for (int i = 0; i < NUM_CARROS; i++) {
        pthread_create(&threads[i], NULL, rotina_carro, &carros[i]);
        usleep((int)(300000 * fator_tempo)); 
    }

    for (int i = 0; i < NUM_CARROS; i++) {
        pthread_join(threads[i], NULL);
    }

    simulacao_rodando = 0;
    pthread_join(thread_tela, NULL);
    
    printf("\n>>> Fim da Simulacao. Todos os carros foram processados.\n\n");
    return 0;
}
