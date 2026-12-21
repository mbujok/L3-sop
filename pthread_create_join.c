#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct
{
    pthread_t id;
    int time_of_prep;
    int number;
    unsigned int seed;
} order_t;

void* worker(void* arg)
{
    order_t* order = (order_t*)arg;
    order->time_of_prep = rand_r(&order->seed) % 5 + 1;
    printf("Zamowienie %d: przygotowanie potrwa %d s\n", order->number, order->time_of_prep);
    sleep(order->time_of_prep);
    printf("Zamowienie %d: kawa gotowa\n", order->number);
    return NULL;
}

void usage(char* pname)
{
    fprintf(stderr, "USAGE: %s number of orders (>0)\n", pname);
    exit(EXIT_FAILURE);
}

int main(int argc, char** argv)
{
    if (argc != 2)
        usage(argv[0]);
    int num_of_orders = atoi(argv[1]);
    if (num_of_orders <= 0)
        usage(argv[0]);
    order_t* orders = malloc(sizeof(order_t) * num_of_orders);
    if (orders == NULL)
    {
        fprintf(stderr, "malloc error\n");
        return EXIT_FAILURE;
    }
    for (int i = 0; i < num_of_orders; i++)
    {
        orders[i].seed = i + 1;
        orders[i].number = i + 1;
    }
    for (int i = 0; i < num_of_orders; i++)
    {
        if (pthread_create(&orders[i].id, NULL, worker, &orders[i]) != 0)
        {
            fprintf(stderr, "pthread_create error\n");
            return EXIT_FAILURE;
        }
    }
    for (int i = 0; i < num_of_orders; i++)
    {
        if (pthread_join(orders[i].id, NULL) != 0)
        {
            fprintf(stderr, "pthread_join error\n");
            return EXIT_FAILURE;
        }
    }
    free(orders);
    printf("Wszystkie zamowienia gotowe\n");
    return EXIT_SUCCESS;
}
