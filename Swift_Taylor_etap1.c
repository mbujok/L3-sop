#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define MIN_DURATION 100
#define MAX_DURATION 500

typedef struct
{
    double x;
    int n;
    double sum;
    unsigned int seed;
    pthread_t tid;
} series_t;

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

void* worker(void* arg)
{
    series_t* series = arg;
    for (int k = 0; k < series->n; k++)
    {
        unsigned int duration = (unsigned int)(rand_r(&series->seed) % (MAX_DURATION - MIN_DURATION + 1) + MIN_DURATION);
        printf("[Worker 1] Calculating term %d\n", k);
        ms_sleep(duration);
        double value = calculate_term(series->x, k);
        series->sum += value;
        printf("[Worker 1] Term %d = %.6f\n", k, value);
    }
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
    (void)w; /* W pierwszym etapie argument jest sprawdzany, ale nieuzywany. */

    series_t series = {0};
    series.x = x;
    series.n = (int)n;
    series.seed = 1;

    pthread_check(pthread_create(&series.tid, NULL, worker, &series), "pthread_create");
    pthread_check(pthread_join(series.tid, NULL), "pthread_join");
    printf("Taylor series result: %.6f\n", series.sum);
    return EXIT_SUCCESS;
}
