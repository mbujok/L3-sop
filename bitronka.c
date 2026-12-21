#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define ERR(source) (perror(source), fprintf(stderr, "%s:%d\n", __FILE__, __LINE__), exit(EXIT_FAILURE))

#define SWAP(x, y)         \
    do                     \
    {                      \
        typeof(x) __x = x; \
        typeof(y) __y = y; \
        x = __y;           \
        y = __x;           \
    } while (0)

void usage(int argc, char* argv[])
{
    printf("%s N M\n", argv[0]);
    printf("\t8 <= N <= 256 - number of products\n");
    printf("\t1 <= M <= 16 - number of workers\n");
    exit(EXIT_FAILURE);
}

void shuffle(int* shop, int n)
{
    for (int i = n - 1; i > 0; i--)
    {
        int j = rand() % (i + 1);
        SWAP(shop[i], shop[j]);
    }
}

void print_shop(int* shop, int n)
{
    for (int i = 0; i < n; i++)
        printf("%3d ", shop[i]);
    printf("\n");
}

void ms_sleep(unsigned int milli)
{
    time_t sec = (int)(milli / 1000);
    milli = milli - (sec * 1000);
    struct timespec ts = {0};
    ts.tv_sec = sec;
    ts.tv_nsec = milli * 1000000L;
    if (nanosleep(&ts, &ts))
        ERR("nanosleep");
}

typedef struct
{
    int* products;
    pthread_mutex_t* mutexes;
    int N;
    int stop;
    sigset_t mask;
    pthread_mutex_t signal_mutex;
    pthread_t* worker_tids;
    int M;
    int* canceled;
} shop_t;

typedef struct
{
    int id;
    pthread_t tid;
    shop_t* shop;
    unsigned int seed;
} worker_t;

void lock_shop(shop_t* shop)
{
    for (int i = 0; i < shop->N; i++)
        pthread_mutex_lock(&shop->mutexes[i]);
}

void unlock_shop(shop_t* shop)
{
    for (int i = shop->N - 1; i >= 0; i--)
        pthread_mutex_unlock(&shop->mutexes[i]);
}

void* signal_worker(void* arg)
{
    shop_t* shop = (shop_t*)arg;
    int sig;
    while (1)
    {
        if (sigwait(&shop->mask, &sig) != 0)
        {
            fprintf(stderr, "sigwait error\n");
            exit(EXIT_FAILURE);
        }
        switch (sig)
        {
            case SIGINT:
                pthread_mutex_lock(&shop->signal_mutex);
                shop->stop = 1;
                pthread_mutex_unlock(&shop->signal_mutex);
                alarm(0);
                return NULL;
            case SIGALRM:
                lock_shop(shop);
                print_shop(shop->products, shop->N);
                alarm(1);
                unlock_shop(shop);
                break;
            case SIGUSR1:
                lock_shop(shop);
                shuffle(shop->products, shop->N);
                unlock_shop(shop);
                break;
            case SIGUSR2:
            {
                int remaining = 0;
                for (int i = 0; i < shop->M; i++)
                {
                    if (shop->canceled[i] == 0)
                        remaining++;
                }
                if (remaining == 0)
                    break;
                int index;
                do
                {
                    index = rand() % shop->M;
                } while (shop->canceled[index] == 1);
                if (pthread_cancel(shop->worker_tids[index]) != 0)
                {
                    fprintf(stderr, "pthread_cancel error\n");
                    exit(EXIT_FAILURE);
                }
                shop->canceled[index] = 1;
                printf("Canceled worker %d\n", index + 1);
                if (remaining == 1)
                {
                    alarm(0);
                    return NULL;
                }
                break;
            }
            default:
                break;
        }
    }
    return NULL;
}

void* worker(void* arg)
{
    worker_t* worker = (worker_t*)arg;
    printf("Worker %d: Reporting for the night shift!\n", worker->id);
    while (1)
    {
        pthread_mutex_lock(&worker->shop->signal_mutex);
        int stop = worker->shop->stop;
        pthread_mutex_unlock(&worker->shop->signal_mutex);

        if (stop == 1)
            break;

        int indx1 = rand_r(&worker->seed) % worker->shop->N;
        int indx2;
        do
        {
            indx2 = rand_r(&worker->seed) % worker->shop->N;
        } while (indx1 == indx2);

        ms_sleep(100);
        int first = indx1 < indx2 ? indx1 : indx2;
        int second = indx1 < indx2 ? indx2 : indx1;

        pthread_mutex_lock(&worker->shop->mutexes[first]);
        pthread_mutex_lock(&worker->shop->mutexes[second]);
        if (worker->shop->products[first] > worker->shop->products[second])
        {
            // SWAP(worker->shop->products[first],worker->shop->products[second]);
            int temp = worker->shop->products[first];
            worker->shop->products[first] = worker->shop->products[second];
            worker->shop->products[second] = temp;
            ms_sleep(50);
        }
        pthread_mutex_unlock(&worker->shop->mutexes[second]);
        pthread_mutex_unlock(&worker->shop->mutexes[first]);
    }
    return NULL;
}

int main(int argc, char* argv[])
{
    if (argc != 3)
        usage(argc, argv);
    int N = atoi(argv[1]);
    int M = atoi(argv[2]);
    if (N < 8 || N > 256 || M < 1 || M > 16)
        usage(argc, argv);

    worker_t* workers = malloc(sizeof(worker_t) * M);
    if (workers == NULL)
        ERR("malloc");

    shop_t shop;
    shop.N = N;
    shop.stop = 0;
    shop.products = malloc(sizeof(int) * shop.N);
    if (shop.products == NULL)
        ERR("malloc");
    for (int i = 0; i < M; i++)
    {
        workers[i].id = i + 1;
        workers[i].seed = i + 1;
        workers[i].shop = &shop;
    }
    shop.worker_tids = malloc(sizeof(pthread_t) * M);
    shop.canceled = calloc(M, sizeof(int));
    if (shop.worker_tids == NULL || shop.canceled == NULL)
        ERR("malloc");
    shop.M = M;
    shop.mutexes = malloc(sizeof(pthread_mutex_t) * shop.N);
    if (shop.mutexes == NULL)
        ERR("malloc");
    for (int i = 0; i < N; i++)
    {
        shop.products[i] = i + 1;
        if (pthread_mutex_init(&shop.mutexes[i], NULL) != 0)
        {
            fprintf(stderr, "pthread_mutex_init error\n");
            return EXIT_FAILURE;
        }
    }

    shuffle(shop.products, N);

    sigemptyset(&shop.mask);
    sigaddset(&shop.mask, SIGINT);
    sigaddset(&shop.mask, SIGALRM);
    sigaddset(&shop.mask, SIGUSR1);
    if (pthread_sigmask(SIG_BLOCK, &shop.mask, NULL) != 0)
    {
        fprintf(stderr, "pthread_sigmask error\n");
        exit(EXIT_FAILURE);
    }
    if (pthread_mutex_init(&shop.signal_mutex, NULL) != 0)
    {
        fprintf(stderr, "pthread_mutex_init error\n");
        return EXIT_FAILURE;
    }
    pthread_t signal_tid;
    if (pthread_create(&signal_tid, NULL, signal_worker, &shop) != 0)
    {
        fprintf(stderr, "pthread_create error\n");
        exit(EXIT_FAILURE);
    }

    for (int i = 0; i < M; i++)
    {
        if (pthread_create(&workers[i].tid, NULL, worker, &workers[i]) != 0)
        {
            fprintf(stderr, "pthread_create error\n");
            return EXIT_FAILURE;
        }
        shop.worker_tids[i] = workers[i].tid;
    }
    if (pthread_join(signal_tid, NULL) != 0)
    {
        fprintf(stderr, "pthread_join error\n");
        exit(EXIT_FAILURE);
    }
    for (int i = 0; i < M; i++)
    {
        if (pthread_join(workers[i].tid, NULL) != 0)
        {
            fprintf(stderr, "pthread_join error\n");
            return EXIT_FAILURE;
        }
    }
    free(workers);
    free(shop.worker_tids);
    free(shop.canceled);
    free(shop.products);
    if (pthread_mutex_destroy(&shop.signal_mutex) != 0)
    {
        fprintf(stderr, "pthread_mutex_destroy error\n");
        return EXIT_FAILURE;
    }
    for (int i = 0; i < N; i++)
    {
        if (pthread_mutex_destroy(&shop.mutexes[i]) != 0)
        {
            fprintf(stderr, "pthread_mutex_destroy error\n");
            return EXIT_FAILURE;
        }
    }
    free(shop.mutexes);

    return EXIT_SUCCESS;
}
