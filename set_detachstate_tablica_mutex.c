#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct
{
    int counter;
    pthread_mutex_t mutex;
    int waiting;
    int served;
    int finished_cashiers;
    int payments[3];
    pthread_mutex_t payment_mutex[3];
} cashiers_t;

typedef struct
{
    int id;
    pthread_t tid;
    cashiers_t* shared;
    int time;
    unsigned int seed;
} cashier_t;

void* worker(void* arg)
{
    cashier_t* cashier = (cashier_t*)arg;
    printf("Kasjer %d rozpoczal prace\n", cashier->id);
    pthread_mutex_lock(&cashier->shared->mutex);
    cashier->shared->counter++;
    pthread_mutex_unlock(&cashier->shared->mutex);
    while (1)
    {
        pthread_mutex_lock(&cashier->shared->mutex);
        if (cashier->shared->waiting == 0)
        {
            pthread_mutex_unlock(&cashier->shared->mutex);
            break;
        }
        cashier->shared->waiting--;
        pthread_mutex_unlock(&cashier->shared->mutex);
        cashier->time = rand_r(&cashier->seed) % 3 + 1;
        printf("Kasjer %d obsluguje klienta przez %d s\n", cashier->id, cashier->time);
        sleep(cashier->time);
        int payment = rand_r(&cashier->seed) % 3;
        pthread_mutex_lock(&cashier->shared->payment_mutex[payment]);
        cashier->shared->payments[payment]++;
        pthread_mutex_unlock(&cashier->shared->payment_mutex[payment]);
        printf("Kasjer %d obsluzyl klienta\n", cashier->id);
        pthread_mutex_lock(&cashier->shared->mutex);
        cashier->shared->served++;
        pthread_mutex_unlock(&cashier->shared->mutex);
    }
    printf("Kasjer %d zakonczyl prace\n", cashier->id);
    pthread_mutex_lock(&cashier->shared->mutex);
    cashier->shared->finished_cashiers++;
    pthread_mutex_unlock(&cashier->shared->mutex);
    return NULL;
}

void usage(char* pname)
{
    fprintf(stderr, "USAGE: %s [number of cashiers (>0)] [number of clients(>0)]\n", pname);
    exit(EXIT_FAILURE);
}

int main(int argc, char** argv)
{
    if (argc != 3)
        usage(argv[0]);
    int num_of_cashiers = atoi(argv[1]);
    int num_of_clients = atoi(argv[2]);
    if (num_of_cashiers <= 0 || num_of_clients <= 0)
        usage(argv[0]);
    cashiers_t shared_info;
    shared_info.counter = 0;
    shared_info.waiting = num_of_clients;
    shared_info.served = 0;
    shared_info.finished_cashiers = 0;
    if (pthread_mutex_init(&shared_info.mutex, NULL) != 0)
    {
        fprintf(stderr, "pthread_mutex_init error\n");
        return EXIT_FAILURE;
    }
    cashier_t* cashiers = malloc(sizeof(cashier_t) * num_of_cashiers);
    if (cashiers == NULL)
    {
        fprintf(stderr, "malloc error\n");
        return EXIT_FAILURE;
    }
    for (int i = 0; i < num_of_cashiers; i++)
    {
        cashiers[i].id = i + 1;
        cashiers[i].shared = &shared_info;
        cashiers[i].seed = i + 1;
    }
    pthread_attr_t attr;
    if (pthread_attr_init(&attr) != 0)
    {
        fprintf(stderr, "pthread_attr_init error\n");
        return EXIT_FAILURE;
    }
    if (pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED) != 0)
    {
        fprintf(stderr, "pthread_attr_setdetachstate error\n");
        return EXIT_FAILURE;
    }
    for (int i = 0; i < 3; i++)
    {
        shared_info.payments[i] = 0;
        if (pthread_mutex_init(&shared_info.payment_mutex[i], NULL) != 0)
        {
            fprintf(stderr, "pthread_mutex_init error\n");
            return EXIT_FAILURE;
        }
    }
    for (int i = 0; i < num_of_cashiers; i++)
    {
        if (pthread_create(&cashiers[i].tid, &attr, worker, &cashiers[i]) != 0)
        {
            fprintf(stderr, "pthread_create error\n");
            return EXIT_FAILURE;
        }
    }
    if (pthread_attr_destroy(&attr) != 0)
    {
        fprintf(stderr, "pthread_attr_destroy error\n");
        return EXIT_FAILURE;
    }
    int ready = 0;
    int served = 0;
    while (ready < num_of_cashiers)
    {
        sleep(1);
        pthread_mutex_lock(&shared_info.mutex);  // <=> pthread_mutex_lock(&cashiers[0].shared->mutex);
        ready = shared_info.finished_cashiers;   // <=> ready = cashiers[0].shared->counter;
        served = shared_info.served;
        pthread_mutex_unlock(&shared_info.mutex);  // <=> pthread_mutex_unlock(&cashiers[0].shared->mutex);
        printf("Obsluzeni klienci: %d/%d\n", served, num_of_clients);
    }
    printf("Wszyscy kasjerzy zakonczyli prace\n");
    printf("Gotowka: %d\n", shared_info.payments[0]);
    printf("Karta: %d\n", shared_info.payments[1]);
    printf("BLIK: %d\n", shared_info.payments[2]);
    printf("Supermarket zamkniety\n");
    free(cashiers);
    if (pthread_mutex_destroy(&shared_info.mutex) != 0)
    {
        fprintf(stderr, "pthread_mutex_destroy error\n");
        return EXIT_FAILURE;
    }
    for (int i = 0; i < 3; i++)
    {
        if (pthread_mutex_destroy(&shared_info.payment_mutex[i]) != 0)
        {
            fprintf(stderr, "pthread_mutex_destroy error\n");
            return EXIT_FAILURE;
        }
    }
    return EXIT_SUCCESS;
}
