#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define MIN_DURATION 100
#define MAX_DURATION 500
#define CAT_COUNT 3

typedef struct
{
    double x;
    int n;
    int next_term;
    double sum;
    int stop;
    pthread_mutex_t next_term_mutex; /* Chroni jednoczesnie stop i przydzial paczek. */
    pthread_mutex_t sum_mutex;       /* Chroni sume zakonczonych paczek. */
    pthread_mutex_t cat_mutexes[CAT_COUNT];
    int cat_batch_counts[CAT_COUNT];
    sigset_t mask;
} series_t;

typedef struct
{
    int id;
    pthread_t tid;
    unsigned int seed;
    series_t* series;
} worker_t;

static const char* const cat_names[CAT_COUNT] =
{
    "Meredith Grey", "Olivia Benson", "Benjamin Button"
};

void pthread_check(int error, const char* operation)
{
    if (error != 0)
    {
        errno = error;
        perror(operation);
        exit(EXIT_FAILURE);
    }
}

void usage(const char* program)
{
    fprintf(stderr, "Usage: %s x n w (x: -10..10, n: 1..10000, w: 1..16)\n", program);
    exit(EXIT_FAILURE);
}

void ms_sleep(unsigned int milliseconds)
{
    struct timespec duration = {milliseconds / 1000, (milliseconds % 1000) * 1000000L};
    while (nanosleep(&duration, &duration) == -1)
    {
        if (errno != EINTR)
        {
            perror("nanosleep");
            exit(EXIT_FAILURE);
        }
    }
}

double calculate_term(double x, int k)
{
    double result = 1.0;
    for (int i = 1; i <= k; i++)
    {
        result *= x / i;
    }
    return result;
}

void* signal_worker(void* arg)
{
    series_t* series = arg;
    int signal_number;

    while (1)
    {
        pthread_check(sigwait(&series->mask, &signal_number), "sigwait");
        if (signal_number == SIGUSR1)
        {
            pthread_check(pthread_mutex_lock(&series->sum_mutex), "pthread_mutex_lock");
            double current_sum = series->sum;
            pthread_check(pthread_mutex_unlock(&series->sum_mutex), "pthread_mutex_unlock");

            pthread_check(pthread_mutex_lock(&series->next_term_mutex), "pthread_mutex_lock");
            int next_term = series->next_term;
            pthread_check(pthread_mutex_unlock(&series->next_term_mutex), "pthread_mutex_unlock");

            printf("Progress: sum = %.6f, next unassigned term = %d\n", current_sum, next_term);
        }
        else if (signal_number == SIGINT)
        {
            pthread_check(pthread_mutex_lock(&series->next_term_mutex), "pthread_mutex_lock");
            series->stop = 1;
            pthread_check(pthread_mutex_unlock(&series->next_term_mutex), "pthread_mutex_unlock");
            return NULL;
        }
    }
}

void* worker(void* arg)
{
    worker_t* self = arg;
    series_t* series = self->series;

    while (1)
    {
        int batch_size = (int)(rand_r(&self->seed) % 3) + 1;

        pthread_check(pthread_mutex_lock(&series->next_term_mutex), "pthread_mutex_lock");
        if (series->stop || series->next_term >= series->n)
        {
            pthread_check(pthread_mutex_unlock(&series->next_term_mutex), "pthread_mutex_unlock");
            break;
        }

        int first = series->next_term;
        int last = first + batch_size - 1;
        if (last >= series->n)
        {
            last = series->n - 1;
        }
        series->next_term = last + 1;
        pthread_check(pthread_mutex_unlock(&series->next_term_mutex), "pthread_mutex_unlock");

        printf("[Worker %d] Claimed terms %d..%d\n", self->id, first, last);

        int cat = -1;
        if (rand_r(&self->seed) % 2 == 1)
        {
            int chosen = (int)(rand_r(&self->seed) % CAT_COUNT);
            int error = pthread_mutex_trylock(&series->cat_mutexes[chosen]);
            if (error == 0)
            {
                cat = chosen;
                series->cat_batch_counts[cat]++; /* Trzymamy muteks wybranego kota. */
            }
            else if (error == EBUSY)
            {
                printf("[Worker %d] %s is busy :(\n", self->id, cat_names[chosen]);
            }
            else
            {
                pthread_check(error, "pthread_mutex_trylock");
            }
        }

        if (cat >= 0)
        {
            printf("[Worker %d] Terms %d..%d with %s\n", self->id, first, last, cat_names[cat]);
        }
        else
        {
            printf("[Worker %d] Terms %d..%d alone\n", self->id, first, last);
        }

        double batch_sum = 0.0;
        for (int k = first; k <= last; k++)
        {
            unsigned int duration = (unsigned int)(rand_r(&self->seed) % (MAX_DURATION - MIN_DURATION + 1) + MIN_DURATION);
            ms_sleep(cat >= 0 ? duration / 2 : duration);
            double value = calculate_term(series->x, k);
            batch_sum += value;
            printf("[Worker %d] Term %d = %.6f\n", self->id, k, value);
        }

        if (cat >= 0)
        {
            pthread_check(pthread_mutex_unlock(&series->cat_mutexes[cat]), "pthread_mutex_unlock");
        }

        pthread_check(pthread_mutex_lock(&series->sum_mutex), "pthread_mutex_lock");
        series->sum += batch_sum;
        pthread_check(pthread_mutex_unlock(&series->sum_mutex), "pthread_mutex_unlock");
        printf("[Worker %d] Added batch sum %.6f\n", self->id, batch_sum);
    }

    printf("[Worker %d] Going home!\n", self->id);
    return NULL;
}

int main(int argc, char* argv[])
{
    if (argc != 4)
    {
        usage(argv[0]);
    }

    char* end;
    errno = 0;
    double x = strtod(argv[1], &end);
    if (errno != 0 || *end != '\0' || x < -10.0 || x > 10.0)
    {
        usage(argv[0]);
    }

    errno = 0;
    long n = strtol(argv[2], &end, 10);
    if (errno != 0 || *end != '\0' || n < 1 || n > 10000)
    {
        usage(argv[0]);
    }

    errno = 0;
    long w = strtol(argv[3], &end, 10);
    if (errno != 0 || *end != '\0' || w < 1 || w > 16)
    {
        usage(argv[0]);
    }

    series_t series = {0};
    series.x = x;
    series.n = (int)n;

    if (sigemptyset(&series.mask) == -1 || sigaddset(&series.mask, SIGINT) == -1 || sigaddset(&series.mask, SIGUSR1) == -1)
    {
        perror("signal mask setup");
        exit(EXIT_FAILURE);
    }
    pthread_check(pthread_sigmask(SIG_BLOCK, &series.mask, NULL), "pthread_sigmask");

    pthread_check(pthread_mutex_init(&series.next_term_mutex, NULL), "pthread_mutex_init");
    pthread_check(pthread_mutex_init(&series.sum_mutex, NULL), "pthread_mutex_init");
    for (int i = 0; i < CAT_COUNT; i++)
    {
        pthread_check(pthread_mutex_init(&series.cat_mutexes[i], NULL), "pthread_mutex_init");
    }

    worker_t* workers = calloc((size_t)w, sizeof(*workers));
    if (workers == NULL)
    {
        perror("calloc");
        exit(EXIT_FAILURE);
    }

    pthread_t signal_tid;
    pthread_check(pthread_create(&signal_tid, NULL, signal_worker, &series), "pthread_create");
    for (int i = 0; i < w; i++)
    {
        workers[i].id = i + 1;
        workers[i].seed = (unsigned int)(i + 1);
        workers[i].series = &series;
        pthread_check(pthread_create(&workers[i].tid, NULL, worker, &workers[i]), "pthread_create");
    }

    /* Nawet gdy workery skonczone, czekamy tu na SIGINT. */
    pthread_check(pthread_join(signal_tid, NULL), "pthread_join");
    for (int i = 0; i < w; i++)
    {
        pthread_check(pthread_join(workers[i].tid, NULL), "pthread_join");
    }

    printf("Taylor series result: %.6f\n", series.sum);
    for (int i = 0; i < CAT_COUNT; i++)
    {
        printf("%s helped with %d batches\n", cat_names[i], series.cat_batch_counts[i]);
        pthread_check(pthread_mutex_destroy(&series.cat_mutexes[i]), "pthread_mutex_destroy");
    }
    pthread_check(pthread_mutex_destroy(&series.sum_mutex), "pthread_mutex_destroy");
    pthread_check(pthread_mutex_destroy(&series.next_term_mutex), "pthread_mutex_destroy");
    free(workers);
    return EXIT_SUCCESS;
}
