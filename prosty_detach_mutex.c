#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct
{
    int counter;
    pthread_mutex_t mutex;
} couriers_t;

typedef struct
{
    int id;
    pthread_t tid;
    couriers_t* shared;
} courier_t;

void* worker(void* arg)
{
    courier_t* courier = (courier_t*)arg;
    printf("Kurier %d rozpoczal prace\n", courier->id);
    pthread_mutex_lock(&courier->shared->mutex);
    courier->shared->counter++;
    pthread_mutex_unlock(&courier->shared->mutex);
    return NULL;
}

void usage(char* pname)
{
    fprintf(stderr, "USAGE: %s [number of couriers (>0)]\n", pname);
    exit(EXIT_FAILURE);
}

int main(int argc, char** argv)
{
    if (argc != 2)
        usage(argv[0]);
    int num_of_couriers = atoi(argv[1]);
    if (num_of_couriers <= 0)
        usage(argv[0]);
    couriers_t shared_data;
    shared_data.counter = 0;
    if (pthread_mutex_init(&shared_data.mutex, NULL) != 0)
    {
        fprintf(stderr, "pthread_mutex_init error\n");
        return EXIT_FAILURE;
    }
    courier_t* couriers = malloc(sizeof(courier_t) * num_of_couriers);
    if (couriers == NULL)
    {
        fprintf(stderr, "malloc error");
        return EXIT_FAILURE;
    }
    for (int i = 0; i < num_of_couriers; i++)
    {
        couriers[i].id = i + 1;
        couriers[i].shared = &shared_data;
    }
    for (int i = 0; i < num_of_couriers; i++)
    {
        if (pthread_create(&couriers[i].tid, NULL, worker, &couriers[i]) != 0)
        {
            fprintf(stderr, "pthread_create error");
            return EXIT_FAILURE;
        }
        if (pthread_detach(couriers[i].tid) != 0)
        {
            fprintf(stderr, "pthread_detach error");
            return EXIT_FAILURE;
        }
    }
    int ready = 0;
    while (ready < num_of_couriers)
    {
        sleep(1);
        pthread_mutex_lock(&shared_data.mutex);
        ready = shared_data.counter;
        pthread_mutex_unlock(&shared_data.mutex);
    }
    printf("Wszyscy kurierzy gotowi\n");
    free(couriers);
    if (pthread_mutex_destroy(&shared_data.mutex) != 0)
    {
        fprintf(stderr, "pthread_mutex_destroy error\n");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
