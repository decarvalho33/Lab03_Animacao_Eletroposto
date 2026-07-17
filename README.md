# ⚡ Eletroposto Multithread — Simulação com Animação ASCII

Simulação concorrente de um **eletroposto** (estação de carregamento de veículos elétricos) escrita em C com **POSIX Threads**, desenvolvida para a disciplina **MC504 — Sistemas Operacionais (UNICAMP)**. O programa exibe, em tempo real no terminal, uma interface ASCII animada mostrando vagas, consumo de energia da rede, fila de espera e o progresso de carga de cada veículo.

> Este README documenta o arquivo **`animacao_avancada.c`**.

## 📋 Visão geral

O eletroposto possui dois recursos finitos e compartilhados:

| Recurso | Padrão | Descrição |
|---|---|---|
| **Vagas físicas** | 3 | Número de terminais de carregamento disponíveis |
| **Potência da rede** | 100 kW | Capacidade elétrica total distribuída entre os carros |

Cada **carro é uma thread** que tenta adquirir *simultaneamente* uma vaga **e** a potência de que precisa. Se os recursos não estiverem disponíveis, o carro entra na fila de espera — mas tem uma **paciência limitada**: se o tempo de espera estourar, ele desiste e vai embora (timeout).

Uma thread adicional é dedicada exclusivamente à **renderização da interface** (~10 FPS), separando a lógica de sincronização da lógica de exibição.

## 🧵 Conceitos de sistemas operacionais aplicados

| Conceito | Onde aparece no código |
|---|---|
| **Threads (pthreads)** | Cada carro executa `rotina_carro()`; a tela executa `renderizar_tela()` |
| **Exclusão mútua (mutex)** | `posto.trava` protege o estado compartilhado (vagas, potência, estados dos carros) |
| **Variável de condição** | `posto.cond` — carros dormem enquanto não há recursos, evitando espera ocupada (*busy waiting*) |
| **Espera com timeout** | `pthread_cond_timedwait()` implementa a "paciência" do carro e evita bloqueio indefinido (*starvation* eterna) |
| **Broadcast** | `pthread_cond_broadcast()` ao liberar recursos acorda **todos** os carros na fila, pois qualquer um pode caber na potência liberada |
| **Alocação atômica de múltiplos recursos** | Vaga e potência são adquiridas juntas, dentro da mesma seção crítica — evita *deadlock* por aquisição parcial |

### Por que `broadcast` e não `signal`?

Os carros têm demandas de potência diferentes (7 kW, 22 kW, 50 kW). Ao liberar recursos, um `pthread_cond_signal()` poderia acordar justamente um carro que **não cabe** na potência disponível, enquanto outro que caberia continuaria dormindo. O `broadcast` acorda todos e cada um reavalia sua própria condição no laço `while` — padrão clássico de reverificação de predicado.

### Granularidade do lock na animação

Durante a carga, a barra de progresso é atualizada em 50 passos. O mutex é adquirido **apenas** pelo instante necessário para escrever `progresso`, e liberado antes do `usleep()`. Dormir segurando o lock congelaria a interface e a fila inteira.

## 🚗 Perfis dos veículos

A simulação cria 6 carros com perfis fixos, escolhidos para forçar disputa por recursos:

| Carro | Potência | Tempo de carga | Paciência |
|:---:|:---:|:---:|:---:|
| 1 | 50 kW | 4 s | 2 s |
| 2 | 22 kW | 3 s | 5 s |
| 3 | 22 kW | 3 s | 10 s |
| 4 | 50 kW | 4 s | 3 s |
| 5 | 7 kW | 2 s | 10 s |
| 6 | 7 kW | 2 s | 10 s |

Note que a soma das demandas (158 kW) excede a capacidade da rede (100 kW), e há mais carros do que vagas — o conflito é intencional. Carros com pouca paciência (1 e 4) tendem a desistir quando o posto está cheio.

## 🔨 Compilação

Requisitos: GCC (ou Clang) em ambiente POSIX (Linux/macOS) com suporte a pthreads.

```bash
gcc -o animacao_avancada animacao_avancada.c -pthread -Wall -Wextra
```

## ▶️ Execução

```bash
./animacao_avancada [-m multiplicador_tempo] [-v vagas] [-p potencia]
```

| Flag | Descrição | Padrão | Exemplo |
|---|---|:---:|---|
| `-m` | Multiplicador de tempo (>1.0 desacelera, <1.0 acelera a simulação) | `1.0` | `-m 2.0` |
| `-v` | Número de vagas físicas do posto | `3` | `-v 2` |
| `-p` | Potência total da rede, em kW | `100` | `-p 60` |

Exemplos:

```bash
./animacao_avancada              # configuração padrão
./animacao_avancada -m 2.0      # em câmera lenta, bom para apresentações
./animacao_avancada -v 1 -p 50  # cenário de alta contenção: mais desistências
```

## 🖥️ Saída esperada

```
========================================================
 ⚡ ELETROPOSTO ASCII EM TEMPO REAL ⚡
========================================================
 [ VAGAS FISICAS ] : 1 de 3 livres
 [ CARGA NA REDE ] : [##############      ] 72kW em uso (Total: 100kW)
========================================================

--- VEICULOS AGUARDANDO NA FILA ---
 ⏳ [Carro 4] precisa de 50kW (Paciência max: 3s)

--- STATUS DOS TERMINAIS E HISTORICO ---
[Carro 1] (50kW) - [ PLUGADO ] [########       ]  53%
[Carro 2] (22kW) - [ PLUGADO ] [###            ]  20%
[Carro 5] ( 7kW) - A caminho da estacao...
...
```

Legenda dos estados (com cores ANSI no terminal):

- **A caminho** — a thread ainda não foi criada/chegou ao posto
- ⏳ **Fila** — aguardando vaga e/ou potência (`pthread_cond_timedwait`)
- 🟢 **PLUGADO** — carregando, com barra de progresso
- 🔵 **OK** — carga concluída, recursos devolvidos
- 🔴 **TIMEOUT** — desistiu após esgotar a paciência

## 🏗️ Estrutura do código

```
animacao_avancada.c
├── EstadoCarro (enum)      — máquina de estados: NAO_CHEGOU → ESPERANDO → CARREGANDO → CONCLUIDO
│                             (ou ESPERANDO → DESISTIU, em caso de timeout)
├── Eletroposto (struct)    — recursos compartilhados + mutex + variável de condição
├── Carro (struct)          — id, demanda, tempo de carga, paciência, estado, progresso
├── imprimir_barra()        — desenha barras de progresso ASCII reutilizáveis
├── renderizar_tela()       — thread de interface: lê o estado sob o mutex e redesenha a tela
├── rotina_carro()          — thread do carro: espera → aloca → carrega → libera → broadcast
└── main()                  — parsing de argumentos (getopt), criação e join das threads
```

## ⚠️ Limitações conhecidas

- **`simulacao_rodando`** é lida/escrita sem sincronização (não é `atomic` nem `volatile`). Na prática funciona como flag de encerramento, mas formalmente é um *data race* benigno.
- A tela usa códigos de escape ANSI (`\033[2J`, cores) — requer um terminal compatível (qualquer terminal moderno de Linux/macOS).
- Os perfis dos carros são fixos em código (`perfis[][]`); alterá-los exige recompilar.
- Não há política de justiça (*fairness*) na fila: após um `broadcast`, a ordem de aquisição depende do escalonador, não da ordem de chegada.

## 📚 Demais arquivos do projeto

Além do programa principal, o repositório inclui exemplos didáticos que constroem, passo a passo, os conceitos usados na simulação:

| Arquivo | Propósito |
|---|---|
| `race_condition.c` | Demonstração didática de condição de corrida |
| `secao_critica_mutex.c` | Correção da corrida com mutex |
| `varcond_semantica_mesa.c` | Semântica de variáveis de condição (Mesa) |
| `deadlock.c` | Demonstração de deadlock |

---

*Projeto desenvolvido para MC504 — Sistemas Operacionais, Instituto de Computação, UNICAMP.*
