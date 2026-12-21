#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct
{
    int id;
} order_t;

typedef struct
{
    order_t* orders;
    int count;
    int stop;
    pthread_mutex_t mutex;
    sigset_t mask;
} restaurant_t;

void* signal_worker(void* arg)
{
    restaurant_t* restaurant = (restaurant_t*)arg;
    int sig;
    while (1)
    {
        if (sigwait(&restaurant->mask, &sig) != 0)
        {
            fprintf(stderr, "sigwait error\n");
            exit(EXIT_FAILURE);
        }
        switch (sig)
        {
            case SIGINT:
                pthread_mutex_lock(&restaurant->mutex);
                if (restaurant->count > 0)
                {
                    int index = rand() % restaurant->count;
                    int id = restaurant->orders[index].id;
                    for (int i = index; i < restaurant->count - 1; i++)
                        restaurant->orders[i] = restaurant->orders[i + 1];
                    restaurant->count--;
                    printf("Anulowano zamowienie %d\n", id);
                }
                else
                    printf("Brak zamowien do anulowania\n");
                pthread_mutex_unlock(&restaurant->mutex);
                break;
            case SIGQUIT:
                pthread_mutex_lock(&restaurant->mutex);
                restaurant->stop = 1;
                pthread_mutex_unlock(&restaurant->mutex);
                return NULL;
            default:
                break;
        }
    }
    return NULL;
}

void usage(char* pname)
{
    fprintf(stderr, "USAGE: %s [number of orders (>0)]\n", pname);
    exit(EXIT_FAILURE);
}

int main(int argc, char** argv)
{
    if (argc != 2)
        usage(argv[0]);
    int num_of_orders = atoi(argv[1]);
    if (num_of_orders <= 0)
        usage(argv[0]);
    restaurant_t restaurant;
    restaurant.count = num_of_orders;
    restaurant.stop = 0;
    restaurant.orders = malloc(sizeof(order_t) * num_of_orders);
    if (restaurant.orders == NULL)
    {
        fprintf(stderr, "malloc error\n");
        return EXIT_FAILURE;
    }
    for (int i = 0; i < num_of_orders; i++)
        restaurant.orders[i].id = i + 1;
    if (pthread_mutex_init(&restaurant.mutex, NULL) != 0)
    {
        fprintf(stderr, "pthread_mutex_init error\n");
        free(restaurant.orders);
        return EXIT_FAILURE;
    }
    sigemptyset(&restaurant.mask);
    sigaddset(&restaurant.mask, SIGINT);
    sigaddset(&restaurant.mask, SIGQUIT);
    if (pthread_sigmask(SIG_BLOCK, &restaurant.mask, NULL) != 0)
    {
        fprintf(stderr, "pthread_sigmask error\n");
        exit(EXIT_FAILURE);
    }
    pthread_t signal_tid;
    if (pthread_create(&signal_tid, NULL, signal_worker, &restaurant) != 0)
    {
        fprintf(stderr, "pthread_create error\n");
        exit(EXIT_FAILURE);
    }
    int empty_printed = 0;
    while (1)
    {
        pthread_mutex_lock(&restaurant.mutex);
        if (restaurant.stop == 1)
        {
            pthread_mutex_unlock(&restaurant.mutex);
            break;
        }
        if (restaurant.count == 0)
        {
            if (!empty_printed)
            {
                printf("Brak zamowien\n");
                empty_printed = 1;
            }
        }
        else
        {
            empty_printed = 0;
            printf("Zamowienia: ");
            for (int i = 0; i < restaurant.count; i++)
                printf("%d ", restaurant.orders[i].id);
            printf("\n");
        }
        pthread_mutex_unlock(&restaurant.mutex);
        sleep(1);
    }
    if (pthread_join(signal_tid, NULL) != 0)
    {
        fprintf(stderr, "pthread_join error\n");
        exit(EXIT_FAILURE);
    }
    if (pthread_mutex_destroy(&restaurant.mutex) != 0)
    {
        fprintf(stderr, "pthread_mutex_destroy error\n");
        free(restaurant.orders);
        return EXIT_FAILURE;
    }
    free(restaurant.orders);
    return EXIT_SUCCESS;
}
